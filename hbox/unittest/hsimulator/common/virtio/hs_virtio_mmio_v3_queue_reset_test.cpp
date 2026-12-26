#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_3, &f, &f, false, 4));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&fx.dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &fx.dev.mmio;
    hs_common_virtio_mmio_bus_write(m, 0x0c0, 4, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 0);
    HS_VIRTIO_TEST_CHECK(fx.q->flags.resetting == 1 && fx.q->flags.ready == 0 && fx.dev.queue_reset_calls == 0);
    hs_common_virtio_mmio_bus_write(m, 0x0c0, 4, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_loop(m) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(fx.dev.queue_reset_calls == 1 && fx.dev.last_queue_reset_index == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 0);
    HS_VIRTIO_TEST_CHECK(fx.q->flags.resetting == 0 && fx.q->size == 0 && fx.q->desc_addr == 0);
    HS_VIRTIO_TEST_CHECK(fx.q->size_max == 4 && fx.q->role == 1 && fx.q->flags.packed == 0 && fx.q->flags.legacy == 0);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 4);
    hs_common_virtio_mmio_bus_write(m, 0x080, 4, 0x1000);
    hs_common_virtio_mmio_bus_write(m, 0x090, 4, 0x2000);
    hs_common_virtio_mmio_bus_write(m, 0x0a0, 4, 0x3000);
    hs_common_virtio_mmio_bus_write(m, 0x044, 4, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x0c0, 4, 1);
    HS_VIRTIO_TEST_CHECK(fx.q->flags.resetting == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 1);
    hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 0);
    HS_VIRTIO_TEST_CHECK(fx.q->flags.resetting == 0 && fx.q->flags.ready == 0);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&fx.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_loop(m) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(fx.q->flags.resetting == 0 && fx.q->flags.ready == 0);
    HS_VIRTIO_TEST_CHECK(fx.dev.queue_reset_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&fx.dev.base) == gen + 1);
    hs_common_virtio_mmio_deinit(m);
    hs_virtio_test_fixture_finish(&fx);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
