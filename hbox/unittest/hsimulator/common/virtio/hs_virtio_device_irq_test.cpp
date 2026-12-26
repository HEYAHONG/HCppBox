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
    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(irq.calls == 0 && irq.irq_in_lock == 0);
    hs_common_virtio_device_lock(&dev.base);
    hs_common_virtio_device_interrupt_raise_locked(&dev.base, 0x1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get_locked(&dev.base) == 1);
    hs_common_virtio_device_interrupt_raise_locked(&dev.base, 0x2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get_locked(&dev.base) == 3);
    hs_common_virtio_device_unlock_and_flush(&dev.base);
    HS_VIRTIO_TEST_CHECK(irq.calls == 1 && irq.rises == 1 && irq.level == 1 && irq.irq_in_lock == 0);
    HS_VIRTIO_TEST_CHECK(lock.lock_calls == lock.unlock_calls && lock.depth == 0);
    hs_common_virtio_device_interrupt_ack(&dev.base, 0xffffff04u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&dev.base) == 3);
    HS_VIRTIO_TEST_CHECK(irq.calls == 1);
    hs_common_virtio_device_interrupt_ack(&dev.base, 0x1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&dev.base) == 2);
    HS_VIRTIO_TEST_CHECK(irq.calls == 1);
    hs_common_virtio_device_interrupt_ack(&dev.base, 0x2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(irq.calls == 2 && irq.falls == 1 && irq.level == 0);
    hs_common_virtio_device_irq_flush(&dev.base);
    HS_VIRTIO_TEST_CHECK(irq.calls == 2);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
