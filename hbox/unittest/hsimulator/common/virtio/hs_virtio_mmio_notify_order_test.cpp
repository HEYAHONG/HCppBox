#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t pf;
    hs_common_virtio_features_zero(&pf);
    hs_common_virtio_feature_set(&pf, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(&pf, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &pf, &pf, true, 4));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&fx.dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_t *m = &fx.dev.mmio;
    hs_common_virtio_mmio_bus_write(m, 0x050, 4, ((uint32_t)4u << 16));
    HS_VIRTIO_TEST_CHECK(fx.dev.queue_notify_calls == 0);
    hs_common_virtio_mmio_bus_write(m, 0x050, 4, ((uint32_t)3u << 16) | 0x80000000u);
    HS_VIRTIO_TEST_CHECK(fx.dev.queue_notify_calls == 1);
    HS_VIRTIO_TEST_CHECK(fx.dev.last_notify_index == 0 && fx.dev.last_notify.next_off == 3 && fx.dev.last_notify.next_wrap == 1);
    HS_VIRTIO_TEST_CHECK(fx.q->next_avail_off == 0 && fx.q->avail_wrap == 1);
    hs_common_virtio_mmio_bus_write(m, 0x050, 4, ((uint32_t)1u << 16) | 1u);
    HS_VIRTIO_TEST_CHECK(fx.dev.queue_notify_calls == 1);
    hs_common_virtio_queue_disable_locked(fx.q);
    hs_common_virtio_mmio_bus_write(m, 0x050, 4, ((uint32_t)3u << 16));
    HS_VIRTIO_TEST_CHECK(fx.dev.queue_notify_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_enable_locked(fx.q) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_bus_write(m, 0x050, 4, ((uint32_t)4u << 16));
    HS_VIRTIO_TEST_CHECK(fx.dev.queue_notify_calls == 1);
    hs_common_virtio_mmio_bus_write(m, 0x050, 4, ((uint32_t)3u << 16));
    HS_VIRTIO_TEST_CHECK(fx.dev.queue_notify_calls == 2);
    HS_VIRTIO_TEST_CHECK(fx.dev.last_notify.next_off == 3 && fx.dev.last_notify.next_wrap == 0);
    hs_common_virtio_mmio_deinit(m);
    hs_virtio_test_fixture_finish(&fx);

    hs_common_virtio_features_t sf;
    hs_common_virtio_features_zero(&sf);
    hs_common_virtio_feature_set(&sf, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx2, HS_COMMON_VIRTIO_MMIO_VERSION_2, &sf, &sf, false, 4));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init_mmio(&fx2.dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_mmio_bus_write(&fx2.dev.mmio, 0x050, 4, ((uint32_t)0x7fffu << 16) | 0x80000000u);
    HS_VIRTIO_TEST_CHECK(fx2.dev.queue_notify_calls == 1);
    HS_VIRTIO_TEST_CHECK(fx2.dev.last_notify.next_off == 0x7fff && fx2.dev.last_notify.next_wrap == 1);
    hs_common_virtio_mmio_deinit(&fx2.dev.mmio);
    hs_virtio_test_fixture_finish(&fx2);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
