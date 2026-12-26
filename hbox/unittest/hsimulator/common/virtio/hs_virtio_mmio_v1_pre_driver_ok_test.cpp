#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_mem_t mem;
    hs_virtio_test_lock_t lock;
    hs_virtio_test_irq_t irq;
    hs_virtio_test_mem_init(&mem);
    hs_virtio_test_lock_init(&lock);
    hs_virtio_test_irq_init(&irq, &lock);
    hs_virtio_test_device_t dev;
    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_1, 1, 8);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &dev.mmio;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x028, 4, 4096);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 4);
    hs_common_virtio_mmio_bus_write(m, 0x03c, 4, 4096);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 1);
    hs_virtio_test_split_desc(&mem, 0x1000, 0, 0x4000, 4, 0, 0);
    hs_virtio_test_mem_store_u16(&mem, 0x1042, 1);
    hs_virtio_test_mem_store_u16(&mem, 0x1044, 0);
    hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0);
    HS_VIRTIO_TEST_CHECK(dev.queue_notify_calls == 1);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&dev.base, 0);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain.id; c.len = 2; c.ndescs = chain.ndescs; c.seq = chain.seq;
    bool notified = false;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(q, &c, &notified) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(notified);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&dev.base) == 1);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_FEATURES_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_SUSPEND);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 1);
    hs_common_virtio_device_interrupt_ack(&dev.base, 1);
    hs_virtio_test_mem_store_u16(&mem, 0x1046, 9);
    hs_virtio_test_mem_store_u16(&mem, 0x1042, 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_ERR_DESC);
    HS_VIRTIO_TEST_CHECK(q->flags.broken == 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    uint32_t calls = dev.queue_notify_calls;
    hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0);
    HS_VIRTIO_TEST_CHECK(dev.queue_notify_calls == calls);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_can_process_locked(&dev.base));
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_DRIVER_OK);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_mmio_bus_read(m, 0x070, 4) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0);
    hs_virtio_test_split_desc(&mem, 0x1000, 0, 0x4000, 4, 0, 0);
    hs_virtio_test_mem_store_u16(&mem, 0x1042, 1);
    hs_common_virtio_mmio_bus_write(m, 0x028, 4, 4096);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 4);
    hs_common_virtio_mmio_bus_write(m, 0x03c, 4, 4096);
    hs_common_virtio_mmio_bus_write(m, 0x040, 4, 1);
    hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0);
    HS_VIRTIO_TEST_CHECK(dev.queue_notify_calls == calls + 1);
    hs_common_virtio_mmio_deinit(m);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
