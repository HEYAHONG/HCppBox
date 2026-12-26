#include "hs_virtio_test_common.h"

static uint32_t g_last_len = 0;
static uint32_t g_last_offset = 0;

static bool custom_cfg_read(hs_common_virtio_device_t *dev, uint32_t offset, uint8_t *buf, size_t len, bool legacy_native)
{
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)dev->usr;
    (void)legacy_native;
    g_last_len = (uint32_t)len;
    g_last_offset = offset;
    if(offset + len <= sizeof(m->config_space))
    {
        memcpy(buf, m->config_space + offset, len);
    }
    return true;
}

static bool custom_cfg_write(hs_common_virtio_device_t *dev, uint32_t offset, const uint8_t *buf, size_t len, bool legacy_native)
{
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)dev->usr;
    (void)legacy_native;
    g_last_len = (uint32_t)len;
    g_last_offset = offset;
    if(offset + len <= sizeof(m->config_space))
    {
        memcpy(m->config_space + offset, buf, len);
    }
    return true;
}

static bool run(void)
{
    for(uint32_t v = 1; v <= 2; v++)
    {
        hs_virtio_test_fixture_t fx;
        uint32_t version = v == 1 ? HS_COMMON_VIRTIO_MMIO_VERSION_1 : HS_COMMON_VIRTIO_MMIO_VERSION_2;
        hs_virtio_test_mem_init(&fx.mem);
        hs_virtio_test_lock_init(&fx.lock);
        hs_virtio_test_irq_init(&fx.irq, &fx.lock);
        hs_virtio_test_device_setup(&fx.dev, &fx.mem, &fx.lock, &fx.irq, version, 1, 8);
        fx.dev.ops.config_size_max = 4;
        fx.dev.ops.config_read = custom_cfg_read;
        fx.dev.ops.config_write = custom_cfg_write;
        fx.dev.config_space[0] = 0xaa; fx.dev.config_space[1] = 0xbb;
        fx.dev.config_space[2] = 0xcc; fx.dev.config_space[3] = 0xdd;
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&fx.dev) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&fx.dev) == HS_COMMON_VIRTIO_OK);
        hs_common_virtio_mmio_t *m = &fx.dev.mmio;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x100, 1) == 0xaa);
        HS_VIRTIO_TEST_CHECK(g_last_len == 1 && g_last_offset == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x101, 1) == 0xbb);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x102, 1) == 0xcc);
        HS_VIRTIO_TEST_CHECK(g_last_len == 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x103, 1) == 0xdd);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x101, 2) == 0);
        HS_VIRTIO_TEST_CHECK(g_last_len == 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x100, 2) == 0xbbaa);
        HS_VIRTIO_TEST_CHECK(g_last_len == 2);
        hs_common_virtio_mmio_bus_write(m, 0x101, 1, 0x77);
        HS_VIRTIO_TEST_CHECK(g_last_len == 1 && fx.dev.config_space[1] == 0x77);
        HS_VIRTIO_TEST_CHECK(fx.dev.config_space[2] == 0xcc);
        hs_common_virtio_mmio_bus_write(m, 0x102, 1, 0x88);
        HS_VIRTIO_TEST_CHECK(fx.dev.config_space[2] == 0x88 && fx.dev.config_space[0] == 0xaa);
        hs_common_virtio_mmio_deinit(m);
        hs_virtio_test_fixture_finish(&fx);
    }
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
