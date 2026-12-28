#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t f;
    memset(&f, 0xAA, sizeof(f));
    hs_common_virtio_features_init(&f);
    HS_VIRTIO_TEST_CHECK(f.word[0] == 0 && f.word[1] == 0 && f.word[2] == 0 && f.word[3] == 0);
    hs_common_virtio_feature_set(&f, 3);
    hs_common_virtio_features_t z;
    hs_common_virtio_features_zero(&z);
    hs_common_virtio_features_init(&z);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(&z, 3));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(&f, 3));
    hs_common_virtio_features_init(NULL);
    hs_common_virtio_features_zero(NULL);

    hs_common_virtio_notify_data_t nd;
    memset(&nd, 0xAA, sizeof(nd));
    hs_common_virtio_notify_data_init(&nd);
    HS_VIRTIO_TEST_CHECK(nd.vq_index == 0 && nd.next_off == 0 && nd.next_wrap == 0);
    hs_common_virtio_notify_data_set(&nd, 0x1234, 0x4567, true);
    HS_VIRTIO_TEST_CHECK(nd.vq_index == 0x1234 && nd.next_off == 0x4567 && nd.next_wrap == 1);
    uint16_t idx = 0, off = 0;
    bool wrap = false;
    hs_common_virtio_notify_data_get(&nd, &idx, &off, &wrap);
    HS_VIRTIO_TEST_CHECK(idx == 0x1234 && off == 0x4567 && wrap);
    hs_common_virtio_notify_data_get(&nd, NULL, NULL, NULL);
    uint32_t raw = hs_common_virtio_notify_data_encode(&nd);
    hs_common_virtio_notify_data_t decoded;
    memset(&decoded, 0xAA, sizeof(decoded));
    hs_common_virtio_notify_data_decode(raw, &decoded);
    HS_VIRTIO_TEST_CHECK(decoded.vq_index == 0x1234 && decoded.next_off == 0x4567 &&
                         decoded.next_wrap == 1);
    hs_common_virtio_notify_data_set(&nd, 1, 2, false);
    HS_VIRTIO_TEST_CHECK(nd.vq_index == 1 && nd.next_off == 2 && nd.next_wrap == 0);
    hs_common_virtio_notify_data_get(NULL, &idx, &off, &wrap);
    HS_VIRTIO_TEST_CHECK(idx == 0 && off == 0 && !wrap);
    hs_common_virtio_notify_data_init(NULL);
    hs_common_virtio_notify_data_set(NULL, 1, 2, true);

    hs_common_virtio_seg_t seg;
    memset(&seg, 0xAA, sizeof(seg));
    hs_common_virtio_seg_init(&seg);
    HS_VIRTIO_TEST_CHECK(seg.addr == 0 && seg.len == 0 && seg.write == 0);
    hs_common_virtio_seg_set(&seg, 0x123456789ULL, 0x400, true);
    HS_VIRTIO_TEST_CHECK(seg.addr == 0x123456789ULL && seg.len == 0x400 && seg.write == 1);
    uint64_t addr = 0;
    uint32_t len = 0;
    bool write = false;
    hs_common_virtio_seg_get(&seg, &addr, &len, &write);
    HS_VIRTIO_TEST_CHECK(addr == 0x123456789ULL && len == 0x400 && write);
    hs_common_virtio_seg_get(NULL, &addr, &len, &write);
    HS_VIRTIO_TEST_CHECK(addr == 0 && len == 0 && !write);
    hs_common_virtio_seg_get(&seg, NULL, NULL, NULL);
    hs_common_virtio_seg_set(&seg, 0x10, 0x20, false);
    HS_VIRTIO_TEST_CHECK(seg.addr == 0x10 && seg.len == 0x20 && seg.write == 0);
    hs_common_virtio_seg_init(NULL);
    hs_common_virtio_seg_set(NULL, 1, 2, true);

    hs_common_virtio_chain_t chain;
    memset(&chain, 0xAA, sizeof(chain));
    hs_common_virtio_chain_init(&chain);
    HS_VIRTIO_TEST_CHECK(chain.id == 0 && chain.ndescs == 0 && chain.seq == 0 &&
                         chain.seg_count == 0 && chain.readable_len == 0 &&
                         chain.writable_len == 0 && chain.has_write == 0 &&
                         chain.indirect == 0 && chain.legacy == 0);
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_CHAIN_SEG_MAX; i++)
    {
        HS_VIRTIO_TEST_CHECK(chain.segs[i].addr == 0 && chain.segs[i].len == 0 &&
                             chain.segs[i].write == 0);
    }
    hs_common_virtio_chain_init(NULL);

    hs_common_virtio_completion_t c;
    memset(&c, 0xAA, sizeof(c));
    hs_common_virtio_completion_init(&c);
    HS_VIRTIO_TEST_CHECK(c.id == 0 && c.len == 0 && c.ndescs == 0 && c.seq == 0 && c.has_write == 0);
    hs_common_virtio_completion_set(&c, 0x11, 0x22, 0x33, 0x44, true);
    HS_VIRTIO_TEST_CHECK(c.id == 0x11 && c.len == 0x22 && c.ndescs == 0x33 &&
                         c.seq == 0x44 && c.has_write == 1);
    uint32_t id = 0, clen = 0, ndescs = 0, seq = 0;
    bool has_write = false;
    hs_common_virtio_completion_get(&c, &id, &clen, &ndescs, &seq, &has_write);
    HS_VIRTIO_TEST_CHECK(id == 0x11 && clen == 0x22 && ndescs == 0x33 && seq == 0x44 && has_write);
    hs_common_virtio_completion_get(&c, NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_completion_get(NULL, &id, &clen, &ndescs, &seq, &has_write);
    HS_VIRTIO_TEST_CHECK(id == 0 && clen == 0 && ndescs == 0 && seq == 0 && !has_write);
    hs_common_virtio_completion_set(&c, 1, 2, 3, 4, false);
    HS_VIRTIO_TEST_CHECK(c.id == 1 && c.len == 2 && c.ndescs == 3 && c.seq == 4 && c.has_write == 0);
    hs_common_virtio_completion_init(NULL);
    hs_common_virtio_completion_set(NULL, 1, 2, 3, 4, true);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
