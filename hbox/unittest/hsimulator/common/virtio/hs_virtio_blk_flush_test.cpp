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
    hs_blk_build_hdr(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_FLUSH, 0, 123);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.type == HS_COMMON_VIRTIO_BLK_T_FLUSH);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.stable == 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, 1) == 0);
    /* 可写长度错误 */
    hs_blk_build_hdr(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_FLUSH, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8400, 16, 0x10400, 2);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 2) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    /* 现代 type5 未知识别 -> UNSUPP */
    uint32_t calls = g_mock.submit_calls;
    hs_blk_build_hdr(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_BLK_T_FLUSH_OUT, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8800, 16, 0x10800, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10800, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == calls);
    hs_common_virtio_blk_deinit(&g_dev);
    /* FLUSH 未提供 -> UNSUPP */
    hs_common_virtio_blk_backend_config_t cfg;
    hs_blk_default_config(&cfg); cfg.supports_flush = 0; cfg.supports_config_wce = 0;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    hs_blk_build_hdr(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_BLK_T_FLUSH, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8c00, 16, 0x10c00, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10c00, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    /* 提供但未协商 FLUSH -> UNSUPP */
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest = hs_vt_features({});
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_blk_queues(&g_dev, 1));
    hs_blk_build_hdr(&g_env.mem, 0x9000, HS_COMMON_VIRTIO_BLK_T_FLUSH, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x9000, 16, 0x11000, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x11000, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    hs_common_virtio_blk_deinit(&g_dev);
    /* legacy type5 = FLUSH */
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1, NULL) == HS_COMMON_VIRTIO_OK);
    hs_vt_legacy_guest_features(&g_dev.base, (1u << HS_COMMON_VIRTIO_BLK_F_FLUSH));
    hs_blk_build_hdr(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_FLUSH_OUT, 0, 0);
    /* direct ops queue_notify needs ready queue; use legacy queue setup via direct API */
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&g_dev.base, 0);
    q->size = 8; q->legacy_align = 4; q->flags.legacy = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_legacy_activate_locked(q, 1, 4096) ==
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    /* 按 legacy 队列布局发布 */
    uint64_t da = q->desc_addr, av = q->driver_addr, us = q->device_addr;
    hs_vt_split_desc(&g_env.mem, da, 0, 0x8000, 16, HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, da, 1, 0x10000, 1, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_publish(&g_env.mem, av, us, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.type == HS_COMMON_VIRTIO_BLK_T_FLUSH);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, us) == 1);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
