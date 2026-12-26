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
    hs_virtio_test_mem_store_u16(&g_mem, 0x2002, 2);
    hs_virtio_test_mem_store_u16(&g_mem, 0x2004, 0);
    hs_virtio_test_mem_store_u16(&g_mem, 0x2006, 1);
    hs_common_virtio_chain_t c1, c2;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &c1) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &c2) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_backend_t b;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_init(&b, &g_dev.base, g_slots, 2) == HS_COMMON_VIRTIO_OK);
    uint32_t s1 = 0, s2 = 0;
    uint64_t t1 = 0, t2 = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_enqueue_locked(&b, q, &c1, &g_dev, &s1, &t1) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_enqueue_locked(&b, q, &c2, &g_dev, &s2, &t2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_cancel_queue_locked(&b, 0) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_slots[0].in_use == 0 && g_slots[1].in_use == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_mark_done_locked(&b, s1, t1, 1, false, true) == HS_COMMON_VIRTIO_ERR_STATE);
    uint32_t s3 = 0;
    uint64_t t3 = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_enqueue_locked(&b, q, &c1, &g_dev, &s3, &t3) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(t3 == t2 + 1 && t3 != t1);
    HS_VIRTIO_TEST_CHECK(s3 == s1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_mark_done_locked(&b, s3, t1, 1, false, true) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_mark_done_locked(&b, s3, t3, 3, true, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_loop_locked(&b) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_cancel_all_locked(&b) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_backend_deinit(&b);
    hs_common_virtio_device_deinit(&g_dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
