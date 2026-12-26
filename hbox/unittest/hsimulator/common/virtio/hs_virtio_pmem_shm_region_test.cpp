#include "hs_virtio_pmem_test_common.h"

static hs_common_virtio_pmem_t g_dev;
static hs_vt_env_t g_env;
static hs_pmem_test_mock_t g_mock;
static hs_common_virtio_pmem_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_pmem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, true, 0x123456789ULL, 0x2000ULL) ==
            HS_COMMON_VIRTIO_OK);
    uint64_t base = 0, len = 0;
    HS_VIRTIO_TEST_CHECK(g_dev.ops.get_shm_region(&g_dev, &g_dev.base, 0, &base, &len));
    HS_VIRTIO_TEST_CHECK(base == 0x123456789ULL && len == 0x2000ULL);
    HS_VIRTIO_TEST_CHECK(!g_dev.ops.get_shm_region(&g_dev, &g_dev.base, 1, &base, &len));
    hs_vt_mmio_write(&g_dev.mmio, 0x0ac, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x0b0) == 0x2000u);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x0b4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x0b8) == 0x23456789u);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x0bc) == 0x1u);
    hs_vt_mmio_write(&g_dev.mmio, 0x0ac, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x0b0) == 0xffffffffu);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x0b8) == 0xffffffffu);
    hs_vt_mmio_write(&g_dev.mmio, 0x0ac, 0xffffffffu);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x0b0) == 0xffffffffu);
    hs_common_virtio_pmem_deinit(&g_dev);

    HS_VIRTIO_TEST_CHECK(hs_pmem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, false, 0x1000, 0x2000) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!g_dev.ops.get_shm_region(&g_dev, &g_dev.base, 0, &base, &len));
    hs_common_virtio_pmem_deinit(&g_dev);

    HS_VIRTIO_TEST_CHECK(hs_pmem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1, true, 0x1000, 0x2000) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!g_dev.ops.get_shm_region(&g_dev, &g_dev.base, 0, &base, &len));
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x0b0) == 0);
    hs_common_virtio_pmem_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
