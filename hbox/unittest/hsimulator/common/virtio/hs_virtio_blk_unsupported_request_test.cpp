#include "hs_virtio_blk_test_common.h"

static hs_common_virtio_blk_t g_dev;
static hs_vt_env_t g_env;
static hs_blk_test_mock_t g_mock;
static hs_common_virtio_blk_backend_t g_backend;

static bool setup_blk(const hs_common_virtio_blk_backend_config_t *cfg,
        uint32_t nqueues)
{
    if(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, cfg) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_blk_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    return hs_blk_queues(&g_dev, nqueues);
}
static bool setup_default(void) { return setup_blk(NULL, 2); }

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_default());
    uint32_t calls = g_mock.submit_calls;
    /* 未知 type：清零前置可写区 + 末字节 UNSUPP used=wlen */
    uint8_t fill[8]; memset(fill, 0xEE, sizeof(fill));
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10000, fill, 8);
    hs_blk_build_hdr(&g_env.mem, 0x8000, 99, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16, 0x10000, 8);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000 + 7] == HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == 0 &&
            g_env.mem.buf[0x10000 + 6] == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 8);
    /* legacy SCSI_CMD/CMD_OUT 不支持 */
    hs_blk_build_hdr(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_SCSI_CMD, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8400, 16, 0x10400, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    hs_blk_build_hdr(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_BLK_T_SCSI_CMD_OUT, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8800, 16, 0x10800, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10800, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    /* 可读<16 或可写<1 -> used0 不写 guest */
    hs_vt_split_desc(&g_env.mem, hs_vt_q_base(0, 0), 6, 0x8c00, 8,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 7);
    hs_vt_split_desc(&g_env.mem, hs_vt_q_base(0, 0), 7, 0x10c00, 1,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 3, 6, 4);
    uint8_t can[1] = { 0xCC };
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10c00, can, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 3) == 0);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10c00] == 0xCC);
    hs_blk_build_hdr(&g_env.mem, 0x9000, HS_COMMON_VIRTIO_BLK_T_IN, 0, 0);
    hs_blk_publish_next(&g_env.mem, 0, 0x9000, 16, 0x11000, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 4) == 0);
    /* 现代 high bit 不解释为 barrier -> 未知 UNSUPP */
    hs_blk_build_hdr(&g_env.mem, 0x9400, 0x80000001u, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x9400, 16 + 512, 0x11400, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x11400, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == calls);
    hs_common_virtio_blk_deinit(&g_dev);
    /* flags 未协商时忽略 */
    hs_common_virtio_blk_backend_config_t cfg;
    hs_blk_default_config(&cfg); cfg.supports_req_flags = 0; cfg.supports_req_flags_fua = 0;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    hs_blk_build_hdr(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_OUT, 0xffffffffu, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16 + 512, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, 1) == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    /* legacy barrier 高 bit 忽略 */
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1, NULL) == HS_COMMON_VIRTIO_OK);
    hs_vt_legacy_guest_features(&g_dev.base, 1u << HS_COMMON_VIRTIO_BLK_F_REQ_FLAGS);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&g_dev.base, 0);
    q->size = 8; q->legacy_align = 4; q->flags.legacy = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_legacy_activate_locked(q, 1, 4096) ==
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    uint64_t da = q->desc_addr, av = q->driver_addr, us = q->device_addr;
    hs_blk_build_hdr(&g_env.mem, 0x8000, 0x80000001u, 0, 0);
    hs_vt_split_desc(&g_env.mem, da, 0, 0x8000, 16 + 512, HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, da, 1, 0x10000, 1, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_publish(&g_env.mem, av, us, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, us) == 1);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
