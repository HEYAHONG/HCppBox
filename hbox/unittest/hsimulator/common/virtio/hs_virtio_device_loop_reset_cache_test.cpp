#include "hs_virtio_test_common.h"

typedef struct
{
    uint32_t private_bits;
    uint32_t reset_calls;
    uint32_t last_legacy;
    uint32_t saw_old_guest_bit;
} cache_ctx_t;

static void test_commit(void *usr, hs_common_virtio_device_t *dev, bool legacy)
{
    (void)legacy;
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)usr;
    cache_ctx_t *ctx = (cache_ctx_t *)m->user_ctx;
    ctx->private_bits = 0;
    if(hs_common_virtio_device_feature_negotiated_locked(dev, 1))
    {
        ctx->private_bits |= 1u;
    }
}

static void test_reset(void *usr, const hs_common_virtio_device_t *dev, bool legacy)
{
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)usr;
    cache_ctx_t *ctx = (cache_ctx_t *)m->user_ctx;
    ctx->reset_calls++;
    ctx->last_legacy = legacy ? 1u : 0u;
    ctx->saw_old_guest_bit = hs_common_virtio_feature_test(&dev->guest_features, 1) ? 1u : 0u;
    ctx->private_bits = 0;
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
    hs_common_virtio_feature_set(&dev.ops.device_features, 1);
    dev.ops.features_commit = test_commit;
    dev.ops.reset = test_reset;
    cache_ctx_t ctx;
    memset(&ctx, 0, sizeof(ctx));
    dev.user_ctx = &ctx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    hs_common_virtio_feature_set(&guest, 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&dev, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(ctx.private_bits == 1);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(ctx.reset_calls == 1 && ctx.last_legacy == 0 && ctx.saw_old_guest_bit == 1);
    HS_VIRTIO_TEST_CHECK(ctx.private_bits == 0);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_feature_negotiated(&dev.base, 1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(&dev.base.guest_features, 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&dev.base) == gen + 1);
    hs_common_virtio_device_deinit(&dev.base);

    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_1, 1, 8);
    hs_common_virtio_feature_set(&dev.ops.device_features, 1);
    dev.ops.features_commit = test_commit;
    dev.ops.reset = test_reset;
    memset(&ctx, 0, sizeof(ctx));
    dev.user_ctx = &ctx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_bus_write(&dev.mmio, 0x020, 4, 2);
    HS_VIRTIO_TEST_CHECK(ctx.private_bits == 1 && hs_common_virtio_device_feature_negotiated(&dev.base, 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(ctx.reset_calls == 1 && ctx.last_legacy == 1 && ctx.saw_old_guest_bit == 1);
    HS_VIRTIO_TEST_CHECK(ctx.private_bits == 0);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_feature_negotiated(&dev.base, 1));
    hs_common_virtio_mmio_bus_write(&dev.mmio, 0x020, 4, 2);
    HS_VIRTIO_TEST_CHECK(ctx.private_bits == 1 && hs_common_virtio_device_feature_negotiated(&dev.base, 1));
    hs_common_virtio_mmio_deinit(&dev.mmio);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
