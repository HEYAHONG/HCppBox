#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 4));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x3000) == 0x8000);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x3002) == HS_COMMON_VIRTIO_RING_EVENT_FLAGS_ENABLE);
    uint32_t base = fx.mem.write_log_count;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_avail_notify_suppress_locked(fx.q, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_log_count == base + 2);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_addr_log[base] == 0x3000 && fx.mem.write_len_log[base] == 2);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_addr_log[base + 1] == 0x3002 && fx.mem.write_len_log[base + 1] == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x3000) == 0x8000);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x3002) == HS_COMMON_VIRTIO_RING_EVENT_FLAGS_DESC);
    base = fx.mem.write_log_count;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_avail_notify_suppress_locked(fx.q, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_log_count == base + 1);
    HS_VIRTIO_TEST_CHECK(fx.mem.write_addr_log[base] == 0x3002);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x3002) == HS_COMMON_VIRTIO_RING_EVENT_FLAGS_DISABLE);
    fx.mem.fail_write_at_addr = 1;
    fx.mem.fail_write_addr = 0x3002;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_avail_notify_suppress_locked(fx.q, false) == HS_COMMON_VIRTIO_ERR_IO);
    HS_VIRTIO_TEST_CHECK(fx.q->flags.broken == 1);
    hs_virtio_test_fixture_finish(&fx);

    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_virtio_test_fixture_t fx2;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init_full(&fx2, HS_COMMON_VIRTIO_MMIO_VERSION_2, &f, &f, true, 4));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx2.mem, 0x3000) == 0x8000);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx2.mem, 0x3002) == HS_COMMON_VIRTIO_RING_EVENT_FLAGS_ENABLE);
    base = fx2.mem.write_log_count;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_set_avail_notify_suppress_locked(fx2.q, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(fx2.mem.write_log_count == base + 1);
    HS_VIRTIO_TEST_CHECK(fx2.mem.write_addr_log[base] == 0x3002);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx2.mem, 0x3002) == HS_COMMON_VIRTIO_RING_EVENT_FLAGS_ENABLE);
    hs_virtio_test_fixture_finish(&fx2);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
