#include "hs_virtio_test_common.h"

typedef struct
{
    uint32_t mode;
    uint32_t calls;
    hs_common_virtio_error_t err;
} gate_ctx_t;

static hs_common_virtio_error_t test_loop(void *usr, const hs_common_virtio_device_t *dev)
{
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)usr;
    gate_ctx_t *ctx = (gate_ctx_t *)m->user_ctx;
    ctx->calls++;
    if(ctx->mode == 1)
    {
        ctx->err = hs_common_virtio_device_config_changed_locked((hs_common_virtio_device_t *)dev, true);
    }
    return HS_COMMON_VIRTIO_OK;
}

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
    dev.ops.config_size_max = 4;
    dev.ops.device_features = hs_virtio_test_features(HS_COMMON_VIRTIO_F_SUSPEND, 0xffffffffu, 0xffffffffu, 0xffffffffu);
    dev.ops.loop = test_loop;
    gate_ctx_t ctx;
    memset(&ctx, 0, sizeof(ctx));
    dev.user_ctx = &ctx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_SUSPEND);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
    uint8_t b[4] = { 0 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&dev.base));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_config_update_allowed(&dev.base));
    uint32_t gen = hs_common_virtio_device_config_generation_get(&dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_changed(&dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_bump(&dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&dev.base, 0, b, 4, false) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&dev.base, 0, b, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_loop(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&dev.base));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_config_update_allowed(&dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_changed(&dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&dev.base, HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&dev.base));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_config_update_allowed(&dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_bump(&dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_loop(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_update_allowed(&dev.base));
    ctx.mode = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_loop(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(ctx.err == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&dev.base) == 2);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
