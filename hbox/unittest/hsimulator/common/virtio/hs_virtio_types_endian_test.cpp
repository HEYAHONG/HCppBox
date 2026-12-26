#include "hs_virtio_test_common.h"

static bool run(void)
{
    uint8_t buf[8];
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    HS_VIRTIO_TEST_CHECK(f.word[0] == 0 && f.word[1] == 0 && f.word[2] == 0 && f.word[3] == 0);
    hs_common_virtio_feature_set(&f, 3);
    hs_common_virtio_feature_set(&f, 70);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(&f, 3));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(&f, 70));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(&f, 4));
    hs_common_virtio_feature_clear(&f, 70);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(&f, 70));

    hs_common_virtio_encode_u16(buf, 0x1234, false);
    HS_VIRTIO_TEST_CHECK(buf[0] == 0x34 && buf[1] == 0x12);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(buf, false) == 0x1234);
    hs_common_virtio_encode_u32(buf, 0x12345678u, false);
    HS_VIRTIO_TEST_CHECK(buf[0] == 0x78 && buf[3] == 0x12);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(buf, false) == 0x12345678u);
    hs_common_virtio_encode_u64(buf, 0x1122334455667788ULL, false);
    HS_VIRTIO_TEST_CHECK(buf[0] == 0x88 && buf[7] == 0x11);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u64(buf, false) == 0x1122334455667788ULL);

    hs_common_virtio_notify_data_t d;
    memset(&d, 0, sizeof(d));
    d.vq_index = 0x1234;
    d.next_off = 0x4567;
    d.next_wrap = 1;
    uint32_t raw = hs_common_virtio_notify_data_encode(&d);
    HS_VIRTIO_TEST_CHECK(raw == 0xc5671234u);
    hs_common_virtio_notify_data_t out;
    memset(&out, 0, sizeof(out));
    hs_common_virtio_notify_data_decode(raw, &out);
    HS_VIRTIO_TEST_CHECK(out.vq_index == 0x1234 && out.next_off == 0x4567 && out.next_wrap == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_is_power_of_two(8));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_is_power_of_two(0));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_align_up_u64(5, 4) == 8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_range_valid(10, 0));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_range_valid(UINT64_MAX, 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_need_event(0, 1, 0));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_need_event(1, 1, 0));
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
