#include "hs_virtio_balloon_test_common.h"

static hs_common_virtio_balloon_t g_dev;
static hs_vt_env_t g_env;
static hs_balloon_test_mock_t g_mock;
static hs_common_virtio_balloon_backend_t g_backend;

static uint32_t rd_cfg(uint32_t off)
{
    uint8_t b[4] = { 0, 0, 0, 0 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, off, b, 4,
            false) == HS_COMMON_VIRTIO_OK);
    return hs_common_virtio_decode_u32(b, false);
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            1u << 3, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 3, 4) != NULL);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    HS_VIRTIO_TEST_CHECK(rd_cfg(8) == 0);

    /* begin/stop/done 条件与 banned 复用禁令 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 1) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 2) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(rd_cfg(8) == 2);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 2) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 3) ==
            HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_done(&g_dev) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(rd_cfg(8) == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.banned_valid_bits != 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 2) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 4) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_stop(&g_dev) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(rd_cfg(8) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 4) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    /* 填满 banned（8 个） */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 5) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_done(&g_dev) ==
            HS_COMMON_VIRTIO_OK);
    for(uint32_t id = 6; id <= 10; id++)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, id) ==
                HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_done(&g_dev) ==
                HS_COMMON_VIRTIO_OK);
    }
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 11) ==
            HS_COMMON_VIRTIO_ERR_FULL);
    gen = hs_common_virtio_device_config_generation_get(&g_dev.base);

    /* driver 输出 STOP 清 banned，随后允许复用旧 ID */
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10000, 0);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q3_DESC, 0, 0x10000, 4, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 3, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.banned_valid_bits == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state == HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 3) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 3, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 2) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_done(&g_dev) ==
            HS_COMMON_VIRTIO_OK);
    /* driver 输出 DONE(1) 不清 banned */
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10100, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q3_DESC, 0, 0x10100, 4, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 3, 1, 0, 2);
    hs_vt_notify(&g_dev.base, 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.banned_valid_bits != 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 2) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    /* 再次 STOP 清 banned 后可复用 */
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10200, 0);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q3_DESC, 0, 0x10200, 4, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 3, 2, 0, 3);
    hs_vt_notify(&g_dev.base, 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.banned_valid_bits == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 2) ==
            HS_COMMON_VIRTIO_OK);
    (void)gen;
    hs_common_virtio_balloon_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
