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
    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 2, 8);
    dev.ops.config_size_max = 4;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(dev.init_calls == 1);
    HS_VIRTIO_TEST_CHECK(dev.base.flags.initialized == 1 && dev.base.flags.ops_init_called == 1);
    HS_VIRTIO_TEST_CHECK(dev.base.device_id == HS_COMMON_VIRTIO_DEVICE_ID_NET);
    HS_VIRTIO_TEST_CHECK(dev.base.queue_count_max == 2);
    HS_VIRTIO_TEST_CHECK(dev.base.queues[0].size_max == 8 && dev.base.queues[0].role == 1);
    HS_VIRTIO_TEST_CHECK(dev.base.queues[2].size_max == 0);
    HS_VIRTIO_TEST_CHECK(dev.base.config_generation == 0 && dev.base.status == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_get_size() >= sizeof(hs_common_virtio_device_t));
    HS_VIRTIO_TEST_CHECK(dev.base.flags.transport_bound == 0);
    hs_common_virtio_device_deinit(&dev.base);
    HS_VIRTIO_TEST_CHECK(dev.deinit_calls == 1);
    HS_VIRTIO_TEST_CHECK(dev.base.flags.initialized == 0);
    hs_common_virtio_device_deinit(&dev.base);
    HS_VIRTIO_TEST_CHECK(dev.deinit_calls == 1);

    hs_common_virtio_guest_mem_t gm;
    hs_common_virtio_guest_mem_init(&gm);
    hs_common_virtio_guest_mem_set_callbacks(&gm,
            hs_virtio_test_mem_read_cb, hs_virtio_test_mem_write_cb, &mem);
    hs_common_virtio_lock_t half_lock;
    hs_common_virtio_lock_init(&half_lock);
    hs_common_virtio_lock_set_callbacks(&half_lock, hs_virtio_test_lock_cb, NULL, NULL);
    hs_common_virtio_device_config_t cfg;
    hs_common_virtio_device_config_init(&cfg);
    hs_common_virtio_device_config_set_ops(&cfg, &dev.ops, &dev);
    hs_common_virtio_device_config_set_io(&cfg, &gm, &half_lock, NULL, NULL);
    hs_common_virtio_device_config_set_transport_version(&cfg, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_device_t dummy;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_init(&dummy, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_common_virtio_lock_set_callbacks(&half_lock, NULL, hs_virtio_test_unlock_cb, NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_init(&dummy, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
