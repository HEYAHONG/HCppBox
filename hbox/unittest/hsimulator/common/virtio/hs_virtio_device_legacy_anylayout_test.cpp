#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_device_t dev;
    hs_virtio_test_mem_t mem;
    hs_virtio_test_lock_t lock;
    hs_virtio_test_irq_t irq;
    hs_virtio_test_mem_init(&mem);
    hs_virtio_test_lock_init(&lock);
    hs_virtio_test_irq_init(&irq, &lock);
    hs_virtio_test_device_setup(&dev, &mem, &lock, &irq, HS_COMMON_VIRTIO_MMIO_VERSION_1, 1, 8);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_device_init(&dev) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *hf = hs_common_virtio_device_host_features_get(&dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    hs_common_virtio_guest_mem_t gm;
    hs_common_virtio_guest_mem_init(&gm);
    hs_common_virtio_guest_mem_set_callbacks(&gm,
            hs_virtio_test_mem_read_cb, hs_virtio_test_mem_write_cb, &mem);
    hs_virtio_test_mem_store_u8(&mem, 0x7100, 0x5a);
    hs_virtio_test_mem_store_u8(&mem, 0x7200, 0x00);
    hs_common_virtio_chain_t chain;
    memset(&chain, 0, sizeof(chain));
    chain.seg_count = 2;
    chain.segs[0].addr = 0x7200; chain.segs[0].len = 2; chain.segs[0].write = 1;
    chain.segs[1].addr = 0x7100; chain.segs[1].len = 1; chain.segs[1].write = 0;
    chain.writable_len = 2;
    chain.readable_len = 1;
    uint8_t r = 0;
    size_t actual = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_chain_read(&chain, &gm, 0, &r, 1, &actual) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(r == 0x5a && actual == 1);
    uint8_t w[2] = { 0x11, 0x22 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_chain_write(&chain, &gm, 0, w, 2, &actual) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&mem, 0x7200) == 0x11);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&mem, 0x7201) == 0x22);
    hs_common_virtio_device_deinit(&dev.base);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
