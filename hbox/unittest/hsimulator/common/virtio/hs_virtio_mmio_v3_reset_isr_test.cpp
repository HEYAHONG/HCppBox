#include "hs_virtio_test_common.h"

typedef struct
{
    uint32_t status_seen;
    uint32_t order;
} reset_ctx_t;

static reset_ctx_t g_reset_ctx;

static void custom_reset(void *usr, const hs_common_virtio_device_t *dev, bool legacy)
{
    (void)usr;
    (void)legacy;
    g_reset_ctx.status_seen = hs_common_virtio_device_status_get_locked(dev);
    g_reset_ctx.order++;
}

static bool run(void)
{
    memset(&g_reset_ctx, 0, sizeof(g_reset_ctx));
    hs_virtio_test_mem_t mem;
    hs_virtio_test_lock_t lock;
    hs_virtio_test_irq_t irq;
    hs_virtio_test_mem_init(&mem);
    hs_virtio_test_lock_init(&lock);
    hs_virtio_test_irq_init(&irq, &lock);
    hs_virtio_test_device_t dev;
    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_3, 1, 8);
    dev.ops.reset = custom_reset;
    dev.ops.config_size_max = 4;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &dev.mmio;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&dev.base) == 0x0fu);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_changed(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(irq.rises == 1 && irq.level == 1 && irq.irq_in_lock == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&dev.base) == 2);
    uint32_t calls = irq.calls;
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    HS_VIRTIO_TEST_CHECK(irq.falls == 1 && irq.level == 0 && irq.calls == calls + 1);
    HS_VIRTIO_TEST_CHECK(m->flags.reset_pending == 1);
    HS_VIRTIO_TEST_CHECK(g_reset_ctx.order == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0x0fu);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x060, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x100, 4, 0);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&dev.base);
    calls = irq.calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_loop(m) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_reset_ctx.order == 1 && g_reset_ctx.status_seen == 0x0fu);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(irq.calls == calls && irq.level == 0 && irq.rises == 1 && irq.falls == 1);
    hs_common_virtio_mmio_deinit(m);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
