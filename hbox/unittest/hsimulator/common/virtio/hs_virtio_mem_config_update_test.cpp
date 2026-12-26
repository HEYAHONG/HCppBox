#include "hs_virtio_mem_test_common.h"

static hs_common_virtio_mem_t g_dev;
static hs_vt_env_t g_env;
static hs_mem_test_mock_t g_mock;
static hs_common_virtio_mem_backend_t g_backend;

static bool setup_ready(void)
{
    if(hs_mem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_mem_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_vt_q_setup_split(&g_dev.base, 0, 32) == NULL) return false;
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_ready());
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_set_requested_size(&g_dev, 0x1800) ==
            HS_COMMON_VIRTIO_ERR_RANGE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_set_requested_size(&g_dev, 0x5000) ==
            HS_COMMON_VIRTIO_ERR_RANGE);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_set_requested_size(&g_dev, 0x3000) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 48) == 0x3000);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 32) == 0x3000);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) != 0);
    (void)hs_common_virtio_device_interrupt_ack(&g_dev.base, 2);
    gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    /* 减小 requested 不缩小 usable，无变化不通知 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_set_requested_size(&g_dev, 0x3000) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_set_requested_size(&g_dev, 0x1000) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 32) == 0x3000);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    /* 挂起期间缓存，不改可见字段 */
    g_dev.base.flags.suspended = 1;
    uint32_t gen2 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_set_requested_size(&g_dev, 0x4000) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.pending_requested_valid == 1);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 48) == 0x1000);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen2);
    g_dev.base.flags.suspended = 0;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 48) == 0x4000);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 32) == 0x4000);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.pending_requested_valid == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen2 + 1);
    hs_common_virtio_mem_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
