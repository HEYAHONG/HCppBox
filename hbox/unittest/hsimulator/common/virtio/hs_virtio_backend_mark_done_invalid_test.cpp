#include "hs_virtio_test_common.h"

static hs_virtio_test_device_t g_dev;
static hs_virtio_test_mem_t g_mem;
static hs_common_virtio_backend_slot_t g_slots[2];

static bool run(void)
{
    hs_virtio_test_lock_t lock;
    hs_virtio_test_irq_t irq;
    hs_virtio_test_mem_init(&g_mem);
    hs_virtio_test_lock_init(&lock);
    hs_virtio_test_irq_init(&irq, &lock);
    hs_virtio_test_device_setup(&g_dev, &g_mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&g_dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_negotiate_modern(&g_dev, &guest) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_queue_t *q = hs_virtio_test_queue_split(&g_dev, 0, 4, 0x1000, 0x2000, 0x3000);
    HS_VIRTIO_TEST_CHECK(q != NULL);
    hs_virtio_test_split_desc(&g_mem, 0x1000, 0, 0x4000, 4, 0, 0);
    hs_virtio_test_mem_store_u16(&g_mem, 0x2002, 1);
    hs_virtio_test_mem_store_u16(&g_mem, 0x2004, 0);
    hs_common_virtio_chain_t c;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &c) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_backend_t b;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_init(&b, &g_dev.base, g_slots, 2) == HS_COMMON_VIRTIO_OK);
    uint32_t s = 0;
    uint64_t t = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_enqueue_locked(&b, q, &c, NULL, &s, &t) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_mark_done_locked(&b, 99, t, 1, false, true) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_mark_done_locked(&b, s, t + 1, 1, false, true) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(!g_slots[s].done);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_mark_done_locked(&b, s, t, 3, true, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_slots[s].done && g_slots[s].used_len == 3 && g_slots[s].has_write == 1 && g_slots[s].success == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_mark_done_locked(&b, s, t, 5, false, true) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(g_slots[s].used_len == 3);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_loop_locked(&b) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_mem, 0x3002) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_mem, 0x3008) == 3);
    HS_VIRTIO_TEST_CHECK(!g_slots[s].in_use);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_mark_done_locked(&b, s, t, 1, false, true) == HS_COMMON_VIRTIO_ERR_STATE);
    hs_common_virtio_backend_deinit(&b);
    hs_common_virtio_device_deinit(&g_dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
