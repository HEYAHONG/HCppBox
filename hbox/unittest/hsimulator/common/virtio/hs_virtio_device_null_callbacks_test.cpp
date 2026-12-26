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
    dev.ops.init = NULL;
    dev.ops.deinit = NULL;
    dev.ops.get_features = NULL;
    dev.ops.validate_features = NULL;
    dev.ops.features_commit = NULL;
    dev.ops.config_size_get = NULL;
    dev.ops.config_read = NULL;
    dev.ops.config_write = NULL;
    dev.ops.queue_size_max_get = NULL;
    dev.ops.queue_role_get = NULL;
    dev.ops.get_shm_region = NULL;
    dev.ops.queue_notify = NULL;
    dev.ops.queue_reset = NULL;
    dev.ops.suspend_ready = NULL;
    dev.ops.reset = NULL;
    dev.ops.loop = NULL;
    dev.ops.config_size_max = 4;
    hs_common_virtio_feature_set(&dev.ops.device_features, HS_COMMON_VIRTIO_F_SUSPEND);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(dev.base.flags.ops_init_called == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&dev.base, 0) == 8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&dev.base, 0) == 1);
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_SUSPEND);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
    uint8_t buf[4];
    memset(buf, 0xff, sizeof(buf));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 0, buf, 4, false) == HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED);
    HS_VIRTIO_TEST_CHECK(buf[0] == 0 && buf[3] == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&dev.base, 0, buf, 4, false) == HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_loop(&dev.base) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_queue_t *q = hs_virtio_test_queue_split(&dev, 0, 4, 0x1000, 0x2000, 0x3000);
    HS_VIRTIO_TEST_CHECK(q != NULL);
    hs_common_virtio_device_lock(&dev.base);
    hs_common_virtio_device_queue_notify_locked(&dev.base, 0);
    hs_common_virtio_device_unlock_and_flush(&dev.base);
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_reset_with_hook_locked(&dev.base, q) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(q->flags.ready == 0 && q->flags.resetting == 0 && q->size_max == 8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_loop(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, 0) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&dev.base) == 0);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
