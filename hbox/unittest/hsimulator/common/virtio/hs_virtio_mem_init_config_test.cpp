
#include "hs_virtio_mem_test_common.h"

static hs_common_virtio_mem_t g_dev;
static hs_vt_env_t g_env;
static hs_mem_test_mock_t g_mock;
static hs_common_virtio_mem_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_get_size() >= sizeof(hs_common_virtio_mem_t));
    HS_VIRTIO_TEST_CHECK(hs_mem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.base.device_id == 24);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x008) == 24);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 56);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 0) == 0x1000);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 16) == 0x100000);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 24) == 0x4000);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 32) == 0x2000);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 40) == 0);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 48) == 0x2000);
    uint8_t b[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, b, 4, true) ==
            HS_COMMON_VIRTIO_OK);
    uint8_t wb[8] = {1,2,3,4,5,6,7,8};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, wb, 8, false) !=
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_loop(&g_dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mem_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);

    hs_common_virtio_mem_backend_config_t cfg;
    hs_mem_default_config(&cfg);
    cfg.block_size = 3; /* 非 2 的幂 */
    HS_VIRTIO_TEST_CHECK(hs_mem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_mem_default_config(&cfg); cfg.addr = 0x100800;
    HS_VIRTIO_TEST_CHECK(hs_mem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_mem_default_config(&cfg); cfg.requested_size = 0x3000;
    HS_VIRTIO_TEST_CHECK(hs_mem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_mem_default_config(&cfg); cfg.region_size = 0x1000ull * (HS_COMMON_VIRTIO_MEM_MAX_BLOCKS + 1);
    cfg.usable_region_size = 0x1000; cfg.requested_size = 0;
    HS_VIRTIO_TEST_CHECK(hs_mem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    return true;
}
int main(void) { return run() ? 0 : 1; }
