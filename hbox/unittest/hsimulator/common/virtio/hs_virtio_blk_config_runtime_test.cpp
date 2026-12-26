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
    (void)hs_common_virtio_device_interrupt_ack(&g_dev.base, 2);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_blk_set_capacity(&g_dev, 0x200);
    HS_VIRTIO_TEST_CHECK(hs_blk_u64_cfg(&g_dev, 0) == 0x200);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) != 0);
    (void)hs_common_virtio_device_interrupt_ack(&g_dev.base, 2);
    /* write_zeroes_may_unmap */
    uint8_t b[1];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 56, b, 1, false) ==
            HS_COMMON_VIRTIO_OK && b[0] == 1);
    gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_blk_set_write_zeroes_may_unmap(&g_dev, false);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 56, b, 1, false) ==
            HS_COMMON_VIRTIO_OK && b[0] == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) != 0);
    (void)hs_common_virtio_device_interrupt_ack(&g_dev.base, 2);
    /* 挂起期间只缓存 pending，不改可见字段 */
    hs_common_virtio_device_lock(&g_dev.base);
    g_dev.base.flags.suspended = 1;
    hs_common_virtio_device_unlock(&g_dev.base);
    gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_blk_set_capacity(&g_dev, 0x300);
    hs_common_virtio_blk_set_write_zeroes_may_unmap(&g_dev, true);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_capacity_valid == 1 &&
            g_dev.pending_wz_valid == 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_u64_cfg(&g_dev, 0) == 0x200);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    hs_common_virtio_device_lock(&g_dev.base);
    g_dev.base.flags.suspended = 0;
    hs_common_virtio_device_unlock(&g_dev.base);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_blk_u64_cfg(&g_dev, 0) == 0x300);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 56, b, 1, false) ==
            HS_COMMON_VIRTIO_OK && b[0] == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_capacity_valid == 0 && g_dev.pending_wz_valid == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 2);
    /* 容量变化后请求边界 */
    g_dev.base.flags.suspended = 1;
    hs_common_virtio_blk_set_capacity(&g_dev, 0x100);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_capacity_valid == 1);
    hs_common_virtio_device_lock(&g_dev.base);
    g_dev.base.flags.suspended = 0;
    hs_common_virtio_device_unlock(&g_dev.base);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_blk_u64_cfg(&g_dev, 0) == 0x100);
    /* reset 清 pending 缓存 */
    g_dev.base.flags.suspended = 1;
    hs_common_virtio_blk_set_capacity(&g_dev, 0x400);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_capacity_valid == 1);
    g_dev.base.flags.suspended = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_capacity_valid == 0 && g_dev.pending_wz_valid == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
