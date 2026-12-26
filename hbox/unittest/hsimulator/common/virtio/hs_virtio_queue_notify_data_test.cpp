#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t offer, accept;
    hs_common_virtio_features_zero(&offer);
    hs_common_virtio_feature_set(&offer, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    accept = offer;
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &offer, &accept, false, 4));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&fx.dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_notify_data_t d;
    memset(&d, 0, sizeof(d));
    d.vq_index = 0; d.next_off = 5; d.next_wrap = 1;
    uint32_t raw = hs_common_virtio_notify_data_encode(&d);
    hs_common_virtio_mmio_bus_write(&fx.dev.mmio, 0x050, 4, raw);
    HS_VIRTIO_TEST_CHECK(fx.dev.queue_notify_calls == 1 && fx.dev.last_notify_index == 0);
    HS_VIRTIO_TEST_CHECK(fx.dev.last_notify.vq_index == 0 && fx.dev.last_notify.next_off == 5 && fx.dev.last_notify.next_wrap == 1);
    hs_common_virtio_mmio_deinit(&fx.dev.mmio);
    hs_virtio_test_fixture_finish(&fx);

    hs_common_virtio_features_t zero;
    hs_common_virtio_features_zero(&zero);
    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx2, HS_COMMON_VIRTIO_MMIO_VERSION_2, &zero, &zero, false, 4));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&fx2.dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_bus_write(&fx2.dev.mmio, 0x050, 4, 0x80050000u);
    HS_VIRTIO_TEST_CHECK(fx2.dev.queue_notify_calls == 1);
    HS_VIRTIO_TEST_CHECK(fx2.dev.last_notify.vq_index == 0 && fx2.dev.last_notify.next_off == 0 && fx2.dev.last_notify.next_wrap == 0);
    hs_common_virtio_mmio_bus_write(&fx2.dev.mmio, 0x050, 4, 0x80050001u);
    HS_VIRTIO_TEST_CHECK(fx2.dev.queue_notify_calls == 1);
    hs_common_virtio_mmio_deinit(&fx2.dev.mmio);
    hs_virtio_test_fixture_finish(&fx2);

    hs_common_virtio_features_t pf;
    hs_common_virtio_features_zero(&pf);
    hs_common_virtio_feature_set(&pf, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(&pf, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    hs_virtio_test_fixture_t fx3;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx3, HS_COMMON_VIRTIO_MMIO_VERSION_2, &pf, &pf, true, 4));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&fx3.dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_bus_write(&fx3.dev.mmio, 0x050, 4, ((uint32_t)4u << 16));
    HS_VIRTIO_TEST_CHECK(fx3.dev.queue_notify_calls == 0);
    hs_common_virtio_mmio_bus_write(&fx3.dev.mmio, 0x050, 4, ((uint32_t)3u << 16) | 0x80000000u);
    HS_VIRTIO_TEST_CHECK(fx3.dev.queue_notify_calls == 1);
    HS_VIRTIO_TEST_CHECK(fx3.dev.last_notify.next_off == 3 && fx3.dev.last_notify.next_wrap == 1);
    hs_common_virtio_mmio_deinit(&fx3.dev.mmio);
    hs_virtio_test_fixture_finish(&fx3);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
