#include "hs_virtio_test_common.h"

static uint32_t g_commit_count;
static uint32_t g_commit_legacy;

static void test_commit(void *usr, hs_common_virtio_device_t *dev, bool legacy)
{
    (void)usr; (void)dev;
    g_commit_count++;
    g_commit_legacy = legacy ? 1u : 0u;
}

static bool run(void)
{
    g_commit_count = 0;
    g_commit_legacy = 0;
    hs_virtio_test_mem_t mem;
    hs_virtio_test_lock_t lock;
    hs_virtio_test_irq_t irq;
    hs_virtio_test_mem_init(&mem);
    hs_virtio_test_lock_init(&lock);
    hs_virtio_test_irq_init(&irq, &lock);
    hs_virtio_test_device_t dev;
    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_1, 1, 8);
    dev.ops.config_size_max = 4;
    for(uint32_t i = 0; i < 4; i++) dev.config_space[i] = (uint8_t)(0x10 + i);
    hs_common_virtio_feature_set(&dev.ops.device_features, 1);
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_VERSION_1);
    dev.ops.features_commit = test_commit;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &dev.mmio;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x000, 4) == HS_COMMON_VIRTIO_MAGIC_VALUE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x004, 4) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x008, 4) == HS_COMMON_VIRTIO_DEVICE_ID_NET);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x00c, 4) == HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID);
    uint32_t host = hs_common_virtio_mmio_bus_read(m, 0x010, 4);
    HS_VIRTIO_TEST_CHECK((host & (1u << 1)) != 0);
    HS_VIRTIO_TEST_CHECK((host & (1u << HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC)) != 0);
    HS_VIRTIO_TEST_CHECK((host & (1u << HS_COMMON_VIRTIO_F_RING_EVENT_IDX)) != 0);
    HS_VIRTIO_TEST_CHECK((host & (1u << HS_COMMON_VIRTIO_F_ANY_LAYOUT)) != 0);
    HS_VIRTIO_TEST_CHECK((host & (1u << HS_COMMON_VIRTIO_F_BAD_FEATURE)) != 0);
    hs_common_virtio_mmio_bus_write(m, 0x014, 4, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x010, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x014, 4, 0);
    uint32_t val = (1u << 1) | (1u << 28) | (1u << 29) | (1u << 27) | (1u << 30) | (1u << 5) | (1u << 24);
    hs_common_virtio_mmio_bus_write(m, 0x020, 4, val);
    HS_VIRTIO_TEST_CHECK(g_commit_count == 1 && g_commit_legacy == 1);
    HS_VIRTIO_TEST_CHECK(dev.base.guest_features.word[0] == (val & host));
    HS_VIRTIO_TEST_CHECK(dev.base.guest_features.word[1] == 0 && dev.base.guest_features.word[2] == 0 &&
                         dev.base.guest_features.word[3] == 0);
    hs_common_virtio_mmio_bus_write(m, 0x024, 4, 1);
    hs_common_virtio_mmio_bus_write(m, 0x020, 4, 0);
    HS_VIRTIO_TEST_CHECK(g_commit_count == 1);
    HS_VIRTIO_TEST_CHECK(dev.base.guest_features.word[0] != 0);
    hs_common_virtio_mmio_bus_write(m, 0x028, 4, 4096);
    HS_VIRTIO_TEST_CHECK(m->guest_page_size == 4096);
    hs_common_virtio_mmio_bus_write(m, 0x028, 4, 5000);
    HS_VIRTIO_TEST_CHECK(m->guest_page_size == 4096);
    hs_common_virtio_mmio_bus_write(m, 0x030, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 4);
    hs_common_virtio_mmio_bus_write(m, 0x03c, 4, 4096);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 1);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev.base, 0);
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 1 && q->legacy_pfn == 1);
    HS_VIRTIO_TEST_CHECK(q->desc_addr == 0x1000 && q->driver_addr == 0x1040 && q->device_addr == 0x2000);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x040, 4) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x034, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_DRIVER);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_DRIVER_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0x07);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x100, 2) == 0x1110);
    HS_VIRTIO_TEST_CHECK(dev.last_config_legacy_native == 1);
    hs_common_virtio_mmio_bus_write(m, 0x102, 2, 0xbbaa);
    HS_VIRTIO_TEST_CHECK(dev.last_config_legacy_native == 1 && dev.config_space[2] == 0xaa && dev.config_space[3] == 0xbb);
    hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0);
    HS_VIRTIO_TEST_CHECK(dev.queue_notify_calls == 1 && dev.last_notify_index == 0);
    HS_VIRTIO_TEST_CHECK(dev.last_notify.vq_index == 0 && dev.last_notify.next_off == 0 && dev.last_notify.next_wrap == 0);
    hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0x12340000u);
    HS_VIRTIO_TEST_CHECK(dev.queue_notify_calls == 2 && dev.last_notify_index == 0);
    hs_common_virtio_mmio_deinit(m);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
