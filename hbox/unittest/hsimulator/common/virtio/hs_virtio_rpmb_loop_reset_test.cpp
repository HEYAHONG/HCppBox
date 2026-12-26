#include "hs_virtio_rpmb_test_common.h"

static hs_common_virtio_rpmb_t g_dev;
static hs_vt_env_t g_env;
static hs_rpmb_test_mock_t g_mock;
static hs_common_virtio_rpmb_backend_t g_backend;
static const uint8_t g_key[32] = { 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,
        17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32 };
static bool setup_v2(void)
{
    if(hs_rpmb_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) != HS_COMMON_VIRTIO_OK) return false;
    return hs_rpmb_ready(&g_dev, &g_env);
}
static bool setup_key(void)
{
    if(!setup_v2()) return false;
    hs_rpmb_program_key_simple(&g_dev, &g_env, &g_mock, g_key);
    return g_mock.key_present == 1;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_key());
    uint8_t nonce[16] = {1,2,3,4};
    g_mock.counter = 0x55;
    /* 两个请求：notify 只 ARM 不写 guest/used */
    hs_rpmb_frame_set(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_RPMB_REQ_GET_WRITE_COUNTER,
            0, 1, 0, NULL, nonce);
    hs_rpmb_frame_set(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_RPMB_REQ_GET_WRITE_COUNTER,
            0, 1, 0, NULL, nonce);
    hs_rpmb_publish_next(&g_env.mem, 0x8000, 512, 0x10000, 512);
    hs_rpmb_publish_next(&g_env.mem, 0x8400, 512, 0x10400, 512);
    uint32_t used_before = hs_vt_q_used_idx(&g_env.mem, 0);
    uint8_t snap0[512]; memcpy(snap0, g_env.mem.buf + 0x10000, 512);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.active == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == used_before);
    HS_VIRTIO_TEST_CHECK(memcmp(snap0, g_env.mem.buf + 0x10000, 512) == 0);
    /* 活跃 loop 串行处理多请求 FIFO */
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == used_before + 2);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10000 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_OK);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10400 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_OK);
    /* suspend_pending 只完成已 ARM 在途，不 pop 下一条 */
    hs_rpmb_frame_set(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_RPMB_REQ_GET_WRITE_COUNTER,
            0, 1, 0, NULL, nonce);
    hs_rpmb_frame_set(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_RPMB_REQ_GET_WRITE_COUNTER,
            0, 1, 0, NULL, nonce);
    hs_rpmb_publish_next(&g_env.mem, 0x8800, 512, 0x10800, 512);
    hs_rpmb_publish_next(&g_env.mem, 0x8c00, 512, 0x10c00, 512);
    uint32_t base_used = hs_vt_q_used_idx(&g_env.mem, 0);
    hs_vt_notify(&g_dev.base, 0);
    g_dev.base.flags.suspend_pending = 1;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == base_used + 1);
    g_dev.base.flags.suspend_pending = 0;
    g_dev.base.flags.suspended = 0;
    g_dev.base.status |= HS_COMMON_VIRTIO_STATUS_DRIVER_OK;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == base_used + 2);
    /* queue_reset 丢弃 ARMED 不写 used/guest */
    hs_rpmb_frame_set(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_RPMB_REQ_GET_WRITE_COUNTER,
            0, 1, 0, NULL, nonce);
    hs_rpmb_publish_next(&g_env.mem, 0x8000, 512, 0x10000, 512);
    uint32_t used_before_qreset = hs_vt_q_used_idx(&g_env.mem, 0);
    hs_vt_notify(&g_dev.base, 0);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == used_before_qreset);
    HS_VIRTIO_TEST_CHECK(g_mock.key_present == 1 && g_mock.counter == 0x55);
    /* 设备 reset 丢弃并保留持久状态，不调 deinit，不额外 bump */
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint32_t deinit_calls = g_mock.deinit_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == deinit_calls);
    HS_VIRTIO_TEST_CHECK(g_mock.key_present == 1 && g_mock.counter == 0x55);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(g_dev.active == 0);
    hs_common_virtio_rpmb_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
