#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, false, 4));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&fx.dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &fx.dev.mmio;
    uint32_t gen = hs_common_virtio_device_config_generation_get(&fx.dev.base);
    hs_common_virtio_mmio_bus_write(m, 0x014, 4, 3);
    hs_common_virtio_mmio_bus_write(m, 0x024, 4, 2);
    hs_common_virtio_mmio_bus_write(m, 0x0ac, 4, 0);
    hs_common_virtio_device_lock(&fx.dev.base);
    hs_common_virtio_device_interrupt_raise_locked(&fx.dev.base, 0x1);
    hs_common_virtio_device_unlock_and_flush(&fx.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&fx.dev.base) == 1);
    HS_VIRTIO_TEST_CHECK(fx.q->flags.ready == 1 && fx.q->size == 4);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&fx.dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(fx.dev.reset_calls == 1 && fx.dev.last_reset_legacy == 0);
    HS_VIRTIO_TEST_CHECK(fx.dev.queue_reset_calls == 0);
    HS_VIRTIO_TEST_CHECK(fx.q->flags.ready == 0 && fx.q->size == 0 && fx.q->desc_addr == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_guest_features_get(&fx.dev.base)->word[0] == 0);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_features_ok(&fx.dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&fx.dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(m->device_features_sel == 0 && m->driver_features_sel == 0 && m->queue_sel == 0 &&
                         m->host_features_sel == 0 && m->guest_features_sel == 0 &&
                         m->shm_sel == HS_COMMON_VIRTIO_MMIO_SHM_SEL_NONE && m->guest_page_size == 0);
    hs_common_virtio_mmio_deinit(m);
    hs_virtio_test_fixture_finish(&fx);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
