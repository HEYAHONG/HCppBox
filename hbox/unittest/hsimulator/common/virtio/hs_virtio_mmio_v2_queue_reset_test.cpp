#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t offer, accept;
    hs_common_virtio_features_zero(&offer);
    hs_common_virtio_feature_set(&offer, HS_COMMON_VIRTIO_F_RING_RESET);
    accept = offer;
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &offer, &accept, false, 4));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&fx.dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &fx.dev.mmio;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x0c0, 4, 0);
    HS_VIRTIO_TEST_CHECK(fx.dev.queue_reset_calls == 0);
    hs_common_virtio_mmio_bus_write(m, 0x0c0, 4, 1);
    HS_VIRTIO_TEST_CHECK(fx.dev.queue_reset_calls == 1 && fx.dev.last_queue_reset_index == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 0);
    HS_VIRTIO_TEST_CHECK(fx.q->flags.ready == 0 && fx.q->flags.resetting == 0 && fx.q->size == 0 &&
                         fx.q->desc_addr == 0 && fx.q->size_max == 4 && fx.q->role == 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&fx.dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x030, 4, 1);
    hs_common_virtio_mmio_bus_write(m, 0x0c0, 4, 1);
    HS_VIRTIO_TEST_CHECK(fx.dev.queue_reset_calls == 1);
    hs_common_virtio_mmio_bus_write(m, 0x030, 4, 0);
    hs_common_virtio_mmio_bus_write(m, 0x038, 4, 4);
    hs_common_virtio_mmio_bus_write(m, 0x080, 4, 0x1000);
    hs_common_virtio_mmio_bus_write(m, 0x090, 4, 0x2000);
    hs_common_virtio_mmio_bus_write(m, 0x0a0, 4, 0x3000);
    hs_common_virtio_mmio_bus_write(m, 0x044, 4, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 0);
    hs_common_virtio_mmio_deinit(m);
    hs_virtio_test_fixture_finish(&fx);

    hs_common_virtio_features_t zero;
    hs_common_virtio_features_zero(&zero);
    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx2, HS_COMMON_VIRTIO_MMIO_VERSION_2, &zero, &zero, false, 4));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&fx2.dev) == HS_COMMON_VIRTIO_OK);
    m = &fx2.dev.mmio;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 0);
    hs_common_virtio_mmio_bus_write(m, 0x0c0, 4, 1);
    HS_VIRTIO_TEST_CHECK(fx2.dev.queue_reset_calls == 0 && fx2.q->flags.ready == 1 && fx2.q->flags.resetting == 0);
    hs_common_virtio_mmio_deinit(m);
    hs_virtio_test_fixture_finish(&fx2);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
