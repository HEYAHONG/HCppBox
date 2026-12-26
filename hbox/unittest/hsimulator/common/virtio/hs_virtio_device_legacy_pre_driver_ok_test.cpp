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
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_can_process_locked(&dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&dev.base) == 0);
    hs_common_virtio_queue_t *q = hs_virtio_test_queue_split(&dev, 0, 4, 0x1000, 0x2000, 0x3000);
    HS_VIRTIO_TEST_CHECK(q != NULL && q->flags.ready == 1);
    hs_virtio_test_split_desc(&mem, 0x1000, 0, 0x4000, 4, 0, 0);
    hs_virtio_test_mem_store_u16(&mem, 0x2002, 1);
    hs_virtio_test_mem_store_u16(&mem, 0x2004, 0);
    hs_virtio_test_mem_store_u16(&mem, 0x2006, 0x0001);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain.id;
    c.len = 0;
    c.ndescs = chain.ndescs;
    c.seq = chain.seq;
    bool notified = false;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(q, &c, &notified) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(notified);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&dev.base) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&dev.base) == 0);
    hs_common_virtio_device_lock(&dev.base);
    hs_common_virtio_device_queue_error_locked(&dev.base, q);
    hs_common_virtio_device_unlock_and_flush(&dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_can_process_locked(&dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_ERR_STATE);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
