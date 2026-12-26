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
static void put_key_mac_frame(uint64_t addr, const uint8_t *data)
{
    hs_virtio_test_mem_store_bytes(&g_env.mem, addr, data, 32);
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_key());
    /* 独立首帧 RESULT_READ 非法 used0 */
    hs_rpmb_frame_set(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_RPMB_REQ_RESULT_READ,
            0, 1, 0, NULL, NULL);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8000, 512, 0x10000, 512);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.counter == 0);
    /* 缺可写结果帧不执行操作 */
    hs_rpmb_build_data_write(&g_env.mem, 0x8400, 1, 0x10, 0, 0x22, true);
    uint8_t st[32];
    hs_rpmb_mac_state_begin(g_mock.key, st);
    hs_rpmb_mac_state_update(st, g_env.mem.buf + 0x8400 + 228, 284);
    put_key_mac_frame(0x8400 + 196, st);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8400, 2 * 512, 0x10400, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.counter == 0 && g_mock.data_write_calls == 0);
    /* 尾随 RESULT_READ block_count 错 -> GENERAL_FAILURE 不执行 */
    hs_rpmb_build_data_write(&g_env.mem, 0x8800, 1, 0x10, 0, 0x22, true);
    hs_rpmb_frame_set(&g_env.mem, 0x8a00, HS_COMMON_VIRTIO_RPMB_REQ_RESULT_READ,
            0, 2, 0, NULL, NULL);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8800, 2 * 512, 0x10800, 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10800 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE);
    HS_VIRTIO_TEST_CHECK(g_mock.counter == 0 && g_mock.data_write_calls == 0);
    /* 多余可写帧只写第一帧 used512 */
    hs_rpmb_build_data_write(&g_env.mem, 0x8c00, 2, 0x10, 0, 0x22, true);
    hs_rpmb_mac_state_begin(g_mock.key, st);
    hs_rpmb_mac_state_update(st, g_env.mem.buf + 0x8c00 + 228, 284);
    hs_rpmb_mac_state_update(st, g_env.mem.buf + 0x8e00 + 228, 284);
    memset(g_env.mem.buf + 0x8e00 + 196, 0, 32);
    memset(g_env.mem.buf + 0x8c00 + 196, 0, 32);
    put_key_mac_frame(0x8e00 + 196, st);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8c00, 3 * 512, 0x10c00, 2 * 512);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 3) == 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10c00 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_OK);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x11000] == 0);
    /* 跨描述符：两帧写拆两段读取 */
    hs_rpmb_build_data_write(&g_env.mem, 0x14000, 2, 0x50, 1, 0x77, true);
    hs_rpmb_mac_state_begin(g_mock.key, st);
    hs_rpmb_mac_state_update(st, g_env.mem.buf + 0x14000 + 228, 284);
    hs_rpmb_mac_state_update(st, g_env.mem.buf + 0x14200 + 228, 284);
    const uint8_t zero_key_mac[32] = {0};
    put_key_mac_frame(0x14000 + 196, zero_key_mac);
    put_key_mac_frame(0x14200 + 196, st);
    uint64_t desc = hs_vt_q_base(0, 0);
    uint32_t slot = hs_rpmb_test_slot_seq % 16u;
    uint32_t d = slot * 2u;
    hs_rpmb_test_slot_seq++;
    hs_rpmb_test_avail_idx++;
    hs_vt_split_desc(&g_env.mem, desc, d, 0x14000, 1024, HS_COMMON_VIRTIO_DESC_F_NEXT, d + 1);
    hs_vt_split_desc(&g_env.mem, desc, d + 1, 0x14400, 512, HS_COMMON_VIRTIO_DESC_F_NEXT, d + 2);
    hs_vt_split_desc(&g_env.mem, desc, d + 2, 0x15000, 512, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, slot, (uint16_t)d, hs_rpmb_test_avail_idx);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x15000 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.counter == 2);
    hs_common_virtio_rpmb_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
