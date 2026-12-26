#include "hs_virtio_test_common.h"

static uint32_t g_notify_saw_lock;
static uint32_t g_notify_calls;
static uint32_t g_loop_saw_lock;
static uint32_t g_loop_calls;

static hs_common_virtio_error_t custom_notify(void *usr, uint32_t index,
        const hs_common_virtio_notify_data_t *notify)
{
    (void)index; (void)notify;
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)usr;
    g_notify_calls++;
    if(m->lock != NULL && m->lock->depth == 1)
    {
        g_notify_saw_lock++;
    }
    hs_common_virtio_device_interrupt_raise_locked(&m->base, 0x1);
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t custom_loop(void *usr, const hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)usr;
    g_loop_calls++;
    if(m->lock != NULL && m->lock->depth == 1)
    {
        g_loop_saw_lock++;
    }
    return HS_COMMON_VIRTIO_OK;
}

static bool run(void)
{
    g_notify_saw_lock = g_notify_calls = g_loop_saw_lock = g_loop_calls = 0;
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
    fx.dev.ops.queue_notify = custom_notify;
    fx.dev.ops.loop = custom_loop;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&fx.dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &fx.dev.mmio;
    hs_virtio_test_lock_t *l = &fx.lock;
    uint32_t lc = l->lock_calls;
    uint32_t uc = l->unlock_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x000, 4) == HS_COMMON_VIRTIO_MAGIC_VALUE);
    HS_VIRTIO_TEST_CHECK(l->lock_calls == lc + 1 && l->unlock_calls == uc + 1);
    HS_VIRTIO_TEST_CHECK(l->max_depth == 1 && l->nested_lock_errors == 0 && l->unlock_errors == 0);
    HS_VIRTIO_TEST_CHECK(fx.irq.irq_in_lock == 0);

    lc = l->lock_calls;
    uc = l->unlock_calls;
    hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0);
    HS_VIRTIO_TEST_CHECK(g_notify_calls == 1 && g_notify_saw_lock == 1);
    HS_VIRTIO_TEST_CHECK(l->lock_calls == lc + 1 && l->unlock_calls == uc + 1 && l->depth == 0);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == 1 && fx.irq.rises == 1 && fx.irq.irq_in_lock == 0);
    HS_VIRTIO_TEST_CHECK(fx.irq.level == 1);
    lc = l->lock_calls;
    uc = l->unlock_calls;
    hs_common_virtio_mmio_bus_write(m, 0x064, 4, 1);
    HS_VIRTIO_TEST_CHECK(l->lock_calls == lc + 1 && l->unlock_calls == uc + 1);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == 2 && fx.irq.falls == 1 && fx.irq.irq_in_lock == 0 && fx.irq.level == 0);

    lc = l->lock_calls;
    uc = l->unlock_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_loop(m) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_loop_calls == 1 && g_loop_saw_lock == 1);
    HS_VIRTIO_TEST_CHECK(l->lock_calls == lc + 1 && l->unlock_calls == uc + 1 && l->depth == 0);
    HS_VIRTIO_TEST_CHECK(l->nested_lock_errors == 0 && l->max_depth == 1);

    hs_common_virtio_device_lock(&fx.dev.base);
    lc = l->lock_calls;
    uc = l->unlock_calls;
    hs_common_virtio_device_interrupt_raise_locked(&fx.dev.base, 0x1);
    hs_common_virtio_device_unlock(&fx.dev.base);
    lc = l->lock_calls;
    uc = l->unlock_calls;
    hs_common_virtio_device_irq_flush(&fx.dev.base);
    HS_VIRTIO_TEST_CHECK(l->lock_calls == lc + 1 && l->unlock_calls == uc + 1);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == 3 && fx.irq.rises == 2 && fx.irq.irq_in_lock == 0);
    lc = l->lock_calls;
    uc = l->unlock_calls;
    hs_common_virtio_device_irq_flush(&fx.dev.base);
    HS_VIRTIO_TEST_CHECK(l->lock_calls == lc + 1 && l->unlock_calls == uc + 1);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == 3);
    hs_common_virtio_mmio_bus_write(m, 0x064, 4, 1);
    HS_VIRTIO_TEST_CHECK(fx.irq.calls == 4 && fx.irq.falls == 2 && fx.irq.irq_in_lock == 0);
    HS_VIRTIO_TEST_CHECK(l->nested_lock_errors == 0 && l->unlock_errors == 0 && l->depth == 0);
    hs_common_virtio_mmio_deinit(m);
    hs_virtio_test_fixture_finish(&fx);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
