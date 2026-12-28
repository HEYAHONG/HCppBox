#include "hs_virtio_net_test_common.h"

static uint32_t g_tag = 0x1234u;

static bool net_test_tx_read(hs_common_virtio_net_tx_slot_t *ctx, uint64_t token,
        uint32_t off, uint8_t *buf, size_t len)
{
    (void)ctx; (void)token; (void)off; (void)buf; (void)len;
    return false;
}

static bool test_tx_meta_helpers(void)
{
    hs_common_virtio_net_tx_meta_t meta;
    memset(&meta, 0xAA, sizeof(meta));
    hs_common_virtio_net_tx_meta_init(&meta);
    HS_VIRTIO_TEST_CHECK(meta.flags == 0 && meta.gso_type == 0 && meta.hdr_len == 0 &&
                         meta.gso_size == 0 && meta.csum_start == 0 &&
                         meta.csum_offset == 0 && meta.outer_th_offset == 0 &&
                         meta.inner_nh_offset == 0 && meta.outer_nh_offset == 0 &&
                         meta.payload_len == 0);

    uint8_t flags = 0, gso_type = 0, out_flags = 0, out_gso_type = 0;
    uint16_t hdr_len = 0, gso_size = 0, out_hdr_len = 0, out_gso_size = 0;
    hs_common_virtio_net_tx_meta_get_flags_gso(&meta, &flags, &gso_type,
            &hdr_len, &gso_size);
    HS_VIRTIO_TEST_CHECK(flags == 0 && gso_type == 0 && hdr_len == 0 && gso_size == 0);

    hs_common_virtio_net_tx_meta_set_flags_gso(&meta, 0x12u, 0x34u, 0x5678u, 0x9abcu);
    hs_common_virtio_net_tx_meta_get_flags_gso(&meta, &out_flags, &out_gso_type,
            &out_hdr_len, &out_gso_size);
    HS_VIRTIO_TEST_CHECK(out_flags == 0x12u && out_gso_type == 0x34u &&
                         out_hdr_len == 0x5678u && out_gso_size == 0x9abcu);

    uint16_t csum_start = 0, csum_offset = 0, out_start = 0, out_offset = 0;
    hs_common_virtio_net_tx_meta_get_csum(&meta, &csum_start, &csum_offset);
    HS_VIRTIO_TEST_CHECK(csum_start == 0 && csum_offset == 0);
    hs_common_virtio_net_tx_meta_set_csum(&meta, 0x1111u, 0x2222u);
    hs_common_virtio_net_tx_meta_get_csum(&meta, &out_start, &out_offset);
    HS_VIRTIO_TEST_CHECK(out_start == 0x1111u && out_offset == 0x2222u);
    HS_VIRTIO_TEST_CHECK(meta.flags == 0x12u && meta.gso_type == 0x34u &&
                         meta.hdr_len == 0x5678u && meta.gso_size == 0x9abcu &&
                         meta.payload_len == 0);

    uint16_t outer_th = 0, inner_nh = 0, outer_nh = 0;
    hs_common_virtio_net_tx_meta_set_tunnel(&meta, 0x11u, 0x22u, 0x33u);
    hs_common_virtio_net_tx_meta_get_tunnel(&meta, &outer_th, &inner_nh, &outer_nh);
    HS_VIRTIO_TEST_CHECK(outer_th == 0x11u && inner_nh == 0x22u && outer_nh == 0x33u);
    HS_VIRTIO_TEST_CHECK(meta.csum_start == 0x1111u && meta.csum_offset == 0x2222u &&
                         meta.payload_len == 0);

    hs_common_virtio_net_tx_meta_set_payload_len(&meta, 0x12345678u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_tx_meta_get_payload_len(&meta) ==
                         0x12345678u);
    HS_VIRTIO_TEST_CHECK(meta.outer_th_offset == 0x11u && meta.inner_nh_offset == 0x22u &&
                         meta.outer_nh_offset == 0x33u);

    out_flags = 0xFFu;
    out_gso_type = 0xFFu;
    out_hdr_len = 0xFFFFu;
    out_gso_size = 0xFFFFu;
    out_start = 0xFFFFu;
    out_offset = 0xFFFFu;
    outer_th = 0xFFFFu;
    inner_nh = 0xFFFFu;
    outer_nh = 0xFFFFu;
    hs_common_virtio_net_tx_meta_get_flags_gso(NULL, &out_flags, &out_gso_type,
            &out_hdr_len, &out_gso_size);
    HS_VIRTIO_TEST_CHECK(out_flags == 0 && out_gso_type == 0 &&
                         out_hdr_len == 0 && out_gso_size == 0);
    hs_common_virtio_net_tx_meta_get_csum(NULL, &out_start, &out_offset);
    HS_VIRTIO_TEST_CHECK(out_start == 0 && out_offset == 0);
    hs_common_virtio_net_tx_meta_get_tunnel(NULL, &outer_th, &inner_nh, &outer_nh);
    HS_VIRTIO_TEST_CHECK(outer_th == 0 && inner_nh == 0 && outer_nh == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_tx_meta_get_payload_len(NULL) == 0);
    hs_common_virtio_net_tx_meta_get_flags_gso(&meta, NULL, NULL, NULL, NULL);
    hs_common_virtio_net_tx_meta_get_csum(&meta, NULL, NULL);
    hs_common_virtio_net_tx_meta_get_tunnel(&meta, NULL, NULL, NULL);

    hs_common_virtio_net_tx_meta_init(NULL);
    hs_common_virtio_net_tx_meta_set_flags_gso(NULL, 1, 2, 3, 4);
    hs_common_virtio_net_tx_meta_set_csum(NULL, 1, 2);
    hs_common_virtio_net_tx_meta_set_tunnel(NULL, 1, 2, 3);
    hs_common_virtio_net_tx_meta_set_payload_len(NULL, 1);
    return true;
}

static bool test_tx_packet_helpers(void)
{
    hs_common_virtio_net_tx_packet_t pkt;
    memset(&pkt, 0xAA, sizeof(pkt));
    hs_common_virtio_net_tx_packet_init(&pkt);
    HS_VIRTIO_TEST_CHECK(pkt.queue_index == 0 && pkt.slot == 0 &&
                         pkt.meta.flags == 0 && pkt.meta.payload_len == 0 &&
                         pkt.read == NULL && pkt.read_ctx == NULL);

    hs_common_virtio_net_tx_slot_t slot;
    memset(&slot, 0, sizeof(slot));

    hs_common_virtio_net_tx_packet_set_queue(&pkt, 7u, 42u);
    uint16_t queue_index = 0;
    uint32_t slot_index = 0;
    hs_common_virtio_net_tx_packet_get_queue(&pkt, &queue_index, &slot_index);
    HS_VIRTIO_TEST_CHECK(queue_index == 7u && slot_index == 42u);

    hs_common_virtio_net_tx_packet_set_reader(&pkt, net_test_tx_read, &slot);
    hs_common_virtio_net_tx_read_fn read = NULL;
    hs_common_virtio_net_tx_slot_t *read_ctx = NULL;
    hs_common_virtio_net_tx_packet_get_reader(&pkt, &read, &read_ctx);
    HS_VIRTIO_TEST_CHECK(read == net_test_tx_read && read_ctx == &slot);

    hs_common_virtio_net_tx_meta_t meta;
    hs_common_virtio_net_tx_meta_init(&meta);
    hs_common_virtio_net_tx_meta_set_payload_len(&meta, 1234u);
    hs_common_virtio_net_tx_meta_set_flags_gso(&meta, 3u, 4u, 5u, 6u);
    hs_common_virtio_net_tx_packet_set_meta(&pkt, &meta);
    hs_common_virtio_net_tx_meta_t out_meta;
    memset(&out_meta, 0xAA, sizeof(out_meta));
    hs_common_virtio_net_tx_packet_get_meta(&pkt, &out_meta);
    HS_VIRTIO_TEST_CHECK(out_meta.flags == 3u && out_meta.gso_type == 4u &&
                         out_meta.hdr_len == 5u && out_meta.gso_size == 6u &&
                         out_meta.payload_len == 1234u);
    HS_VIRTIO_TEST_CHECK(pkt.queue_index == 7u && pkt.slot == 42u &&
                         pkt.read == net_test_tx_read && pkt.read_ctx == &slot);

    hs_common_virtio_net_tx_packet_set_meta(&pkt, NULL);
    HS_VIRTIO_TEST_CHECK(pkt.meta.flags == 0 && pkt.meta.payload_len == 0);
    HS_VIRTIO_TEST_CHECK(pkt.queue_index == 7u && pkt.read == net_test_tx_read &&
                         pkt.read_ctx == &slot);
    hs_common_virtio_net_tx_packet_get_meta(NULL, &out_meta);
    HS_VIRTIO_TEST_CHECK(out_meta.flags == 0 && out_meta.payload_len == 0);

    hs_common_virtio_net_tx_packet_set_reader(&pkt, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(pkt.read == NULL && pkt.read_ctx == NULL);
    HS_VIRTIO_TEST_CHECK(pkt.queue_index == 7u && pkt.slot == 42u);

    queue_index = 0xFFFFu;
    slot_index = 0xFFFFFFFFu;
    read = net_test_tx_read;
    read_ctx = &slot;
    hs_common_virtio_net_tx_packet_get_queue(NULL, &queue_index, &slot_index);
    HS_VIRTIO_TEST_CHECK(queue_index == 0 && slot_index == 0);
    hs_common_virtio_net_tx_packet_get_reader(NULL, &read, &read_ctx);
    HS_VIRTIO_TEST_CHECK(read == NULL && read_ctx == NULL);
    hs_common_virtio_net_tx_packet_get_queue(&pkt, NULL, NULL);
    hs_common_virtio_net_tx_packet_get_reader(&pkt, NULL, NULL);
    hs_common_virtio_net_tx_packet_get_meta(&pkt, NULL);

    hs_common_virtio_net_tx_packet_init(NULL);
    hs_common_virtio_net_tx_packet_set_queue(NULL, 1, 2);
    hs_common_virtio_net_tx_packet_set_meta(NULL, &meta);
    hs_common_virtio_net_tx_packet_set_reader(NULL, net_test_tx_read, &slot);
    return true;
}

static bool test_tx_completion_helpers(void)
{
    hs_common_virtio_net_tx_completion_t comp;
    memset(&comp, 0xAA, sizeof(comp));
    hs_common_virtio_net_tx_completion_init(&comp);
    HS_VIRTIO_TEST_CHECK(comp.token == 0 && comp.ctx == NULL && comp.status == 0 &&
                         comp.pad[0] == 0 && comp.pad[1] == 0 && comp.pad[2] == 0 &&
                         comp.tx_bytes == 0 && comp.segments == 0 &&
                         comp.segments_bytes == 0);

    uint64_t token = 0xFFFFFFFFFFFFFFFFULL;
    void *ctx = &g_tag;
    hs_common_virtio_net_tx_completion_get_token(&comp, &token, &ctx);
    HS_VIRTIO_TEST_CHECK(token == 0 && ctx == NULL);
    hs_common_virtio_net_tx_completion_set_token(&comp, 0x123456789ABCDEF0ULL, &g_tag);
    hs_common_virtio_net_tx_completion_get_token(&comp, &token, &ctx);
    HS_VIRTIO_TEST_CHECK(token == 0x123456789ABCDEF0ULL && ctx == &g_tag);
    HS_VIRTIO_TEST_CHECK(comp.status == 0 && comp.tx_bytes == 0);

    comp.pad[0] = 0xAAu;
    comp.pad[1] = 0xAAu;
    comp.pad[2] = 0xAAu;
    hs_common_virtio_net_tx_completion_set_result(&comp, 0x55u, 0x1000u, 7u,
            0x200000000ULL);
    uint8_t status = 0;
    uint32_t tx_bytes = 0, segments = 0;
    uint64_t segments_bytes = 0;
    hs_common_virtio_net_tx_completion_get_result(&comp, &status, &tx_bytes,
            &segments, &segments_bytes);
    HS_VIRTIO_TEST_CHECK(status == 0x55u && tx_bytes == 0x1000u && segments == 7u &&
                         segments_bytes == 0x200000000ULL);
    HS_VIRTIO_TEST_CHECK(comp.pad[0] == 0 && comp.pad[1] == 0 && comp.pad[2] == 0);
    HS_VIRTIO_TEST_CHECK(comp.token == 0x123456789ABCDEF0ULL && comp.ctx == &g_tag);

    token = 1;
    ctx = &g_tag;
    status = 1;
    tx_bytes = 1;
    segments = 1;
    segments_bytes = 1;
    hs_common_virtio_net_tx_completion_get_token(NULL, &token, &ctx);
    HS_VIRTIO_TEST_CHECK(token == 0 && ctx == NULL);
    hs_common_virtio_net_tx_completion_get_result(NULL, &status, &tx_bytes,
            &segments, &segments_bytes);
    HS_VIRTIO_TEST_CHECK(status == 0 && tx_bytes == 0 && segments == 0 &&
                         segments_bytes == 0);
    hs_common_virtio_net_tx_completion_get_token(&comp, NULL, NULL);
    hs_common_virtio_net_tx_completion_get_result(&comp, NULL, NULL, NULL, NULL);

    hs_common_virtio_net_tx_completion_init(NULL);
    hs_common_virtio_net_tx_completion_set_token(NULL, 1, &g_tag);
    hs_common_virtio_net_tx_completion_set_result(NULL, 1, 2, 3, 4);
    return true;
}

static bool test_rx_packet_helpers(void)
{
    hs_common_virtio_net_rx_packet_t pkt;
    memset(&pkt, 0xAA, sizeof(pkt));
    hs_common_virtio_net_rx_packet_init(&pkt);
    HS_VIRTIO_TEST_CHECK(pkt.queue_hint == 0 && pkt.flags == 0 && pkt.gso_type == 0 &&
                         pkt.hdr_len == 0 && pkt.gso_size == 0 && pkt.csum_start == 0 &&
                         pkt.csum_offset == 0 && pkt.outer_th_offset == 0 &&
                         pkt.inner_nh_offset == 0 && pkt.outer_nh_offset == 0 &&
                         pkt.hash_value == 0 && pkt.hash_report == 0 &&
                         pkt.rsc_segments == 0 && pkt.rsc_dup_acks == 0 &&
                         pkt.rsc_valid == 0 && pkt.csum_bad == 0 && pkt.gso_ecn == 0 &&
                         pkt.payload == NULL && pkt.payload_len == 0);

    hs_common_virtio_net_rx_packet_set_queue_hint(&pkt, 12u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_rx_packet_get_queue_hint(&pkt) == 12u);

    hs_common_virtio_net_rx_packet_set_flags_gso(&pkt, 0x5u, 0x6u, 0x700u,
            0x800u, true);
    uint8_t flags = 0, gso_type = 0;
    uint16_t hdr_len = 0, gso_size = 0;
    bool gso_ecn = false;
    hs_common_virtio_net_rx_packet_get_flags_gso(&pkt, &flags, &gso_type, &hdr_len,
            &gso_size, &gso_ecn);
    HS_VIRTIO_TEST_CHECK(flags == 0x5u && gso_type == 0x6u && hdr_len == 0x700u &&
                         gso_size == 0x800u && gso_ecn);
    HS_VIRTIO_TEST_CHECK(pkt.queue_hint == 12u && pkt.csum_bad == 0);

    hs_common_virtio_net_rx_packet_set_csum(&pkt, 0x123u, 0x456u, true);
    uint16_t csum_start = 0, csum_offset = 0;
    bool csum_bad = false;
    hs_common_virtio_net_rx_packet_get_csum(&pkt, &csum_start, &csum_offset, &csum_bad);
    HS_VIRTIO_TEST_CHECK(csum_start == 0x123u && csum_offset == 0x456u && csum_bad);
    HS_VIRTIO_TEST_CHECK(pkt.flags == 0x5u && pkt.gso_type == 0x6u &&
                         pkt.gso_ecn == 1u);

    hs_common_virtio_net_rx_packet_set_tunnel(&pkt, 0xA1u, 0xB2u, 0xC3u);
    uint16_t outer_th = 0, inner_nh = 0, outer_nh = 0;
    hs_common_virtio_net_rx_packet_get_tunnel(&pkt, &outer_th, &inner_nh, &outer_nh);
    HS_VIRTIO_TEST_CHECK(outer_th == 0xA1u && inner_nh == 0xB2u && outer_nh == 0xC3u);
    HS_VIRTIO_TEST_CHECK(pkt.csum_start == 0x123u && pkt.csum_offset == 0x456u &&
                         pkt.csum_bad == 1u);

    hs_common_virtio_net_rx_packet_set_hash(&pkt, 0xDEADBEEFu, 0x77u);
    uint32_t hash_value = 0;
    uint16_t hash_report = 0;
    hs_common_virtio_net_rx_packet_get_hash(&pkt, &hash_value, &hash_report);
    HS_VIRTIO_TEST_CHECK(hash_value == 0xDEADBEEFu && hash_report == 0x77u);
    HS_VIRTIO_TEST_CHECK(pkt.outer_th_offset == 0xA1u && pkt.rsc_segments == 0);

    hs_common_virtio_net_rx_packet_set_rsc(&pkt, 3u, 4u, true);
    uint16_t rsc_segments = 0, rsc_dup_acks = 0;
    bool rsc_valid = false;
    hs_common_virtio_net_rx_packet_get_rsc(&pkt, &rsc_segments, &rsc_dup_acks,
            &rsc_valid);
    HS_VIRTIO_TEST_CHECK(rsc_segments == 3u && rsc_dup_acks == 4u && rsc_valid);
    HS_VIRTIO_TEST_CHECK(pkt.hash_value == 0xDEADBEEFu && pkt.hash_report == 0x77u);

    static const uint8_t payload[4] = { 1, 2, 3, 4 };
    const uint8_t *out_payload = NULL;
    uint32_t payload_len = 0;
    hs_common_virtio_net_rx_packet_get_payload(&pkt, &out_payload, &payload_len);
    HS_VIRTIO_TEST_CHECK(out_payload == NULL && payload_len == 0);
    hs_common_virtio_net_rx_packet_set_payload(&pkt, payload, 4u);
    hs_common_virtio_net_rx_packet_get_payload(&pkt, &out_payload, &payload_len);
    HS_VIRTIO_TEST_CHECK(out_payload == payload && payload_len == 4u);
    HS_VIRTIO_TEST_CHECK(pkt.rsc_segments == 3u && pkt.rsc_dup_acks == 4u &&
                         pkt.rsc_valid == 1u);

    hs_common_virtio_net_rx_packet_set_payload(&pkt, NULL, 4u);
    HS_VIRTIO_TEST_CHECK(pkt.payload == NULL && pkt.payload_len == 0);
    hs_common_virtio_net_rx_packet_set_payload(&pkt, payload, 0u);
    HS_VIRTIO_TEST_CHECK(pkt.payload == NULL && pkt.payload_len == 0);

    out_payload = payload;
    payload_len = 99;
    hs_common_virtio_net_rx_packet_get_queue_hint(NULL);
    hs_common_virtio_net_rx_packet_get_flags_gso(NULL, &flags, &gso_type, &hdr_len,
            &gso_size, &gso_ecn);
    HS_VIRTIO_TEST_CHECK(flags == 0 && gso_type == 0 && hdr_len == 0 &&
                         gso_size == 0 && !gso_ecn);
    hs_common_virtio_net_rx_packet_get_csum(NULL, &csum_start, &csum_offset, &csum_bad);
    HS_VIRTIO_TEST_CHECK(csum_start == 0 && csum_offset == 0 && !csum_bad);
    hs_common_virtio_net_rx_packet_get_tunnel(NULL, &outer_th, &inner_nh, &outer_nh);
    HS_VIRTIO_TEST_CHECK(outer_th == 0 && inner_nh == 0 && outer_nh == 0);
    hs_common_virtio_net_rx_packet_get_hash(NULL, &hash_value, &hash_report);
    HS_VIRTIO_TEST_CHECK(hash_value == 0 && hash_report == 0);
    hs_common_virtio_net_rx_packet_get_rsc(NULL, &rsc_segments, &rsc_dup_acks, &rsc_valid);
    HS_VIRTIO_TEST_CHECK(rsc_segments == 0 && rsc_dup_acks == 0 && !rsc_valid);
    hs_common_virtio_net_rx_packet_get_payload(NULL, &out_payload, &payload_len);
    HS_VIRTIO_TEST_CHECK(out_payload == NULL && payload_len == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_rx_packet_get_queue_hint(NULL) == 0);
    hs_common_virtio_net_rx_packet_get_queue_hint(&pkt);
    hs_common_virtio_net_rx_packet_get_flags_gso(&pkt, NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_net_rx_packet_get_csum(&pkt, NULL, NULL, NULL);
    hs_common_virtio_net_rx_packet_get_tunnel(&pkt, NULL, NULL, NULL);
    hs_common_virtio_net_rx_packet_get_hash(&pkt, NULL, NULL);
    hs_common_virtio_net_rx_packet_get_rsc(&pkt, NULL, NULL, NULL);
    hs_common_virtio_net_rx_packet_get_payload(&pkt, NULL, NULL);

    hs_common_virtio_net_rx_packet_init(NULL);
    hs_common_virtio_net_rx_packet_set_queue_hint(NULL, 1);
    hs_common_virtio_net_rx_packet_set_flags_gso(NULL, 1, 2, 3, 4, true);
    hs_common_virtio_net_rx_packet_set_csum(NULL, 1, 2, true);
    hs_common_virtio_net_rx_packet_set_tunnel(NULL, 1, 2, 3);
    hs_common_virtio_net_rx_packet_set_hash(NULL, 1, 2);
    hs_common_virtio_net_rx_packet_set_rsc(NULL, 1, 2, true);
    hs_common_virtio_net_rx_packet_set_payload(NULL, payload, 4);
    return true;
}

static bool test_params_helpers(void)
{
    hs_common_virtio_net_params_t params;
    memset(&params, 0xAA, sizeof(params));
    hs_common_virtio_net_params_init(&params);
    HS_VIRTIO_TEST_CHECK(params.mac[0] == 0x02u && params.mac[1] == 0x00u &&
                         params.mac[2] == 0x00u && params.mac[3] == 0x00u &&
                         params.mac[4] == 0x00u && params.mac[5] == 0x01u);
    HS_VIRTIO_TEST_CHECK(params.max_virtqueue_pairs == 1u && params.mtu == 1500u &&
                         params.speed == 10000u && params.duplex == 1u);
    HS_VIRTIO_TEST_CHECK(params.rss_max_key_size ==
                         HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE);
    HS_VIRTIO_TEST_CHECK(params.rss_max_indirection_table_length ==
                         HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN);
    HS_VIRTIO_TEST_CHECK(params.supported_hash_types == 0x1FFu &&
                         params.supported_tunnel_types == 0x1FFu &&
                         params.max_rss_contexts == HS_COMMON_VIRTIO_NET_MAX_RSS_CONTEXTS);
    HS_VIRTIO_TEST_CHECK(params.link_up == 1u && params.standby == 0u);
    hs_common_virtio_features_t feat;
    hs_common_virtio_net_params_get_features(&params, &feat);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(&feat, 0));

    uint8_t mac[6] = { 0 };
    uint8_t out_mac[6] = { 0 };
    hs_common_virtio_net_params_get_mac(&params, mac);
    HS_VIRTIO_TEST_CHECK(mac[0] == 0x02u && mac[5] == 0x01u);
    static const uint8_t new_mac[6] = { 1, 2, 3, 4, 5, 6 };
    hs_common_virtio_net_params_set_mac(&params, new_mac);
    hs_common_virtio_net_params_get_mac(&params, out_mac);
    HS_VIRTIO_TEST_CHECK(memcmp(out_mac, new_mac, 6) == 0);
    HS_VIRTIO_TEST_CHECK(params.max_virtqueue_pairs == 1u && params.mtu == 1500u &&
                         params.link_up == 1u);

    uint16_t pairs = 0, mtu = 0, max_contexts = 0;
    uint32_t speed = 0, hash_types = 0, tunnel_types = 0;
    uint8_t duplex = 0, key_size = 0;
    uint16_t table_len = 0;
    bool link_up = false, standby = true;
    hs_common_virtio_net_params_get_link(&params, &pairs, &mtu, &speed, &duplex,
            &link_up, &standby);
    HS_VIRTIO_TEST_CHECK(pairs == 1u && mtu == 1500u && speed == 10000u &&
                         duplex == 1u && link_up && !standby);
    hs_common_virtio_net_params_set_link(&params, 4u, 9000u, 2500u, 0u, false, true);
    hs_common_virtio_net_params_get_link(&params, &pairs, &mtu, &speed, &duplex,
            &link_up, &standby);
    HS_VIRTIO_TEST_CHECK(pairs == 4u && mtu == 9000u && speed == 2500u &&
                         duplex == 0u && !link_up && standby);
    hs_common_virtio_net_params_get_mac(&params, out_mac);
    HS_VIRTIO_TEST_CHECK(memcmp(out_mac, new_mac, 6) == 0 &&
                         params.rss_max_key_size == HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE);

    hs_common_virtio_net_params_get_rss(&params, &key_size, &table_len, &hash_types,
            &tunnel_types, &max_contexts);
    HS_VIRTIO_TEST_CHECK(key_size == HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE &&
                         table_len == HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN &&
                         hash_types == 0x1FFu && tunnel_types == 0x1FFu &&
                         max_contexts == HS_COMMON_VIRTIO_NET_MAX_RSS_CONTEXTS);
    hs_common_virtio_net_params_set_rss(&params, 60u, 64u, 0x3u, 0x5u, 2u);
    hs_common_virtio_net_params_get_rss(&params, &key_size, &table_len, &hash_types,
            &tunnel_types, &max_contexts);
    HS_VIRTIO_TEST_CHECK(key_size == 60u && table_len == 64u && hash_types == 0x3u &&
                         tunnel_types == 0x5u && max_contexts == 2u);
    HS_VIRTIO_TEST_CHECK(params.max_virtqueue_pairs == 4u && params.mtu == 9000u &&
                         params.link_up == 0u && params.standby == 1u);

    hs_common_virtio_features_t new_feat;
    hs_common_virtio_features_init(&new_feat);
    hs_common_virtio_feature_set(&new_feat, 0);
    hs_common_virtio_feature_set(&new_feat, 33);
    hs_common_virtio_net_params_set_features(&params, &new_feat);
    hs_common_virtio_net_params_get_features(&params, &feat);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(&feat, 0));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(&feat, 33));
    HS_VIRTIO_TEST_CHECK(params.mac[0] == 1u && params.mac[5] == 6u &&
                         params.max_virtqueue_pairs == 4u);

    hs_common_virtio_net_params_get_mac(NULL, out_mac);
    HS_VIRTIO_TEST_CHECK(out_mac[0] == 0 && out_mac[5] == 0);
    hs_common_virtio_net_params_get_link(NULL, &pairs, &mtu, &speed, &duplex,
            &link_up, &standby);
    HS_VIRTIO_TEST_CHECK(pairs == 0 && mtu == 0 && speed == 0 && duplex == 0 &&
                         !link_up && !standby);
    hs_common_virtio_net_params_get_rss(NULL, &key_size, &table_len, &hash_types,
            &tunnel_types, &max_contexts);
    HS_VIRTIO_TEST_CHECK(key_size == 0 && table_len == 0 && hash_types == 0 &&
                         tunnel_types == 0 && max_contexts == 0);
    hs_common_virtio_net_params_get_features(NULL, &feat);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(&feat, 0));
    hs_common_virtio_net_params_get_mac(&params, NULL);
    hs_common_virtio_net_params_get_link(&params, NULL, NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_net_params_get_rss(&params, NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_net_params_get_features(&params, NULL);

    hs_common_virtio_net_params_init(NULL);
    hs_common_virtio_net_params_set_mac(NULL, new_mac);
    hs_common_virtio_net_params_set_link(NULL, 1, 68, 0, 0, true, true);
    hs_common_virtio_net_params_set_rss(NULL, 40, 32, 0, 0, 0);
    hs_common_virtio_net_params_set_features(NULL, &new_feat);
    return true;
}

static bool test_rss_config_helpers(void)
{
    hs_common_virtio_net_rss_config_t cfg;
    memset(&cfg, 0xAA, sizeof(cfg));
    hs_common_virtio_net_rss_config_init(&cfg);
    HS_VIRTIO_TEST_CHECK(cfg.hash_types == 0 && cfg.indirection_mask == 0 &&
                         cfg.unclassified == 0 && cfg.table_len == 0 &&
                         cfg.max_tx_vq == 0 && cfg.key_len == 0);
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN; i++)
    {
        HS_VIRTIO_TEST_CHECK(cfg.table[i] == 0);
    }
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE; i++)
    {
        HS_VIRTIO_TEST_CHECK(cfg.key[i] == 0);
    }

    uint32_t hash_types = 0;
    uint16_t indirection_mask = 0, unclassified = 0;
    hs_common_virtio_net_rss_config_get_hash(&cfg, &hash_types, &indirection_mask,
            &unclassified);
    HS_VIRTIO_TEST_CHECK(hash_types == 0 && indirection_mask == 0 && unclassified == 0);
    hs_common_virtio_net_rss_config_set_hash(&cfg, 0x1Au, 15u, 3u);
    hs_common_virtio_net_rss_config_get_hash(&cfg, &hash_types, &indirection_mask,
            &unclassified);
    HS_VIRTIO_TEST_CHECK(hash_types == 0x1Au && indirection_mask == 15u &&
                         unclassified == 3u);
    HS_VIRTIO_TEST_CHECK(cfg.table_len == 0 && cfg.key_len == 0 && cfg.max_tx_vq == 0);

    uint16_t table[HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN];
    uint16_t out_table[HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN];
    static const uint16_t src_table[4] = { 7, 6, 5, 4 };
    uint16_t table_len = 0;
    memset(table, 0, sizeof(table));
    hs_common_virtio_net_rss_config_get_table(&cfg, table, &table_len);
    HS_VIRTIO_TEST_CHECK(table_len == 0);
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN; i++)
    {
        HS_VIRTIO_TEST_CHECK(table[i] == 0);
    }
    hs_common_virtio_net_rss_config_set_table(&cfg, src_table, 4u);
    memset(out_table, 0xAA, sizeof(out_table));
    hs_common_virtio_net_rss_config_get_table(&cfg, out_table, &table_len);
    HS_VIRTIO_TEST_CHECK(table_len == 4u && out_table[0] == 7u && out_table[1] == 6u &&
                         out_table[2] == 5u && out_table[3] == 4u);
    HS_VIRTIO_TEST_CHECK(out_table[4] == 0 && out_table[127] == 0);
    HS_VIRTIO_TEST_CHECK(cfg.hash_types == 0x1Au && cfg.indirection_mask == 15u &&
                         cfg.unclassified == 3u && cfg.key_len == 0 && cfg.max_tx_vq == 0);

    uint8_t key[HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE];
    uint8_t out_key[HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE];
    uint8_t key_len = 0;
    memset(key, 0, sizeof(key));
    hs_common_virtio_net_rss_config_get_key(&cfg, key, &key_len);
    HS_VIRTIO_TEST_CHECK(key_len == 0);
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE; i++)
    {
        key[i] = (uint8_t)(0xA0u + i);
    }
    hs_common_virtio_net_rss_config_set_key(&cfg, key, 40u);
    memset(out_key, 0xAA, sizeof(out_key));
    hs_common_virtio_net_rss_config_get_key(&cfg, out_key, &key_len);
    HS_VIRTIO_TEST_CHECK(key_len == 40u && memcmp(out_key, key, 40u) == 0);
    HS_VIRTIO_TEST_CHECK(cfg.hash_types == 0x1Au && cfg.table_len == 4u &&
                         cfg.table[0] == 7u && cfg.max_tx_vq == 0);

    hs_common_virtio_net_rss_config_set_max_tx_vq(&cfg, 4u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_rss_config_get_max_tx_vq(&cfg) == 4u);
    HS_VIRTIO_TEST_CHECK(cfg.hash_types == 0x1Au && cfg.table_len == 4u &&
                         cfg.key_len == 40u);

    hs_common_virtio_net_rss_config_set_table(&cfg, NULL, 5u);
    HS_VIRTIO_TEST_CHECK(cfg.table_len == 0);
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_NET_RSS_MAX_TABLE_LEN; i++)
    {
        HS_VIRTIO_TEST_CHECK(cfg.table[i] == 0);
    }
    hs_common_virtio_net_rss_config_set_key(&cfg, NULL, 5u);
    HS_VIRTIO_TEST_CHECK(cfg.key_len == 0);
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_NET_RSS_MAX_KEY_SIZE; i++)
    {
        HS_VIRTIO_TEST_CHECK(cfg.key[i] == 0);
    }
    HS_VIRTIO_TEST_CHECK(cfg.hash_types == 0x1Au && cfg.max_tx_vq == 4u);

    hs_common_virtio_net_rss_config_get_hash(NULL, &hash_types, &indirection_mask,
            &unclassified);
    HS_VIRTIO_TEST_CHECK(hash_types == 0 && indirection_mask == 0 && unclassified == 0);
    memset(out_table, 0xAA, sizeof(out_table));
    table_len = 99;
    hs_common_virtio_net_rss_config_get_table(NULL, out_table, &table_len);
    HS_VIRTIO_TEST_CHECK(table_len == 0 && out_table[0] == 0 && out_table[127] == 0);
    memset(out_key, 0xAA, sizeof(out_key));
    key_len = 99;
    hs_common_virtio_net_rss_config_get_key(NULL, out_key, &key_len);
    HS_VIRTIO_TEST_CHECK(key_len == 0 && out_key[0] == 0 && out_key[39] == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_rss_config_get_max_tx_vq(NULL) == 0);
    hs_common_virtio_net_rss_config_get_hash(&cfg, NULL, NULL, NULL);
    hs_common_virtio_net_rss_config_get_table(&cfg, NULL, NULL);
    hs_common_virtio_net_rss_config_get_key(&cfg, NULL, NULL);

    hs_common_virtio_net_rss_config_init(NULL);
    hs_common_virtio_net_rss_config_set_hash(NULL, 1, 2, 3);
    hs_common_virtio_net_rss_config_set_table(NULL, src_table, 4);
    hs_common_virtio_net_rss_config_set_key(NULL, key, 40);
    hs_common_virtio_net_rss_config_set_max_tx_vq(NULL, 1);
    return true;
}

static bool test_rss_context_helpers(void)
{
    hs_common_virtio_net_rss_context_t ctx;
    memset(&ctx, 0xAA, sizeof(ctx));
    hs_common_virtio_net_rss_context_init(&ctx);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_net_rss_context_get_used(&ctx));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_rss_context_get_id(&ctx) == 0);
    HS_VIRTIO_TEST_CHECK(ctx.cfg.hash_types == 0 && ctx.cfg.table_len == 0 &&
                         ctx.cfg.key_len == 0 && ctx.cfg.max_tx_vq == 0);
    hs_common_virtio_net_rss_config_t out_cfg;
    memset(&out_cfg, 0xAA, sizeof(out_cfg));
    hs_common_virtio_net_rss_context_get_config(&ctx, &out_cfg);
    HS_VIRTIO_TEST_CHECK(out_cfg.hash_types == 0 && out_cfg.table_len == 0 &&
                         out_cfg.key_len == 0 && out_cfg.max_tx_vq == 0);

    hs_common_virtio_net_rss_config_t cfg;
    hs_common_virtio_net_rss_config_init(&cfg);
    hs_common_virtio_net_rss_config_set_hash(&cfg, 0x3u, 7u, 1u);
    hs_common_virtio_net_rss_config_set_max_tx_vq(&cfg, 2u);
    hs_common_virtio_net_rss_context_set_config(&ctx, &cfg);
    hs_common_virtio_net_rss_context_get_config(&ctx, &out_cfg);
    HS_VIRTIO_TEST_CHECK(out_cfg.hash_types == 0x3u && out_cfg.indirection_mask == 7u &&
                         out_cfg.unclassified == 1u && out_cfg.max_tx_vq == 2u);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_net_rss_context_get_used(&ctx) &&
                         hs_common_virtio_net_rss_context_get_id(&ctx) == 0);

    hs_common_virtio_net_rss_context_set_used(&ctx, true);
    hs_common_virtio_net_rss_context_set_id(&ctx, 9u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_rss_context_get_used(&ctx));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_rss_context_get_id(&ctx) == 9u);
    HS_VIRTIO_TEST_CHECK(ctx.cfg.hash_types == 0x3u && ctx.cfg.max_tx_vq == 2u);

    hs_common_virtio_net_rss_context_set_config(&ctx, NULL);
    HS_VIRTIO_TEST_CHECK(ctx.cfg.hash_types == 0 && ctx.cfg.table_len == 0 &&
                         ctx.cfg.key_len == 0 && ctx.cfg.max_tx_vq == 0);
    HS_VIRTIO_TEST_CHECK(ctx.used == 1u && ctx.id == 9u);

    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_net_rss_context_get_used(NULL));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_rss_context_get_id(NULL) == 0);
    hs_common_virtio_net_rss_context_get_config(NULL, &out_cfg);
    HS_VIRTIO_TEST_CHECK(out_cfg.hash_types == 0 && out_cfg.table_len == 0);
    hs_common_virtio_net_rss_context_get_config(&ctx, NULL);

    hs_common_virtio_net_rss_context_init(NULL);
    hs_common_virtio_net_rss_context_set_used(NULL, true);
    hs_common_virtio_net_rss_context_set_id(NULL, 1);
    hs_common_virtio_net_rss_context_set_config(NULL, &cfg);
    return true;
}

static bool test_backend_helpers(void)
{
    hs_common_virtio_net_backend_t backend;
    memset(&backend, 0xAA, sizeof(backend));
    hs_common_virtio_net_backend_init(&backend);
    HS_VIRTIO_TEST_CHECK(backend.usr == NULL && backend.caps[0] == 0 &&
                         backend.caps[1] == 0);
    HS_VIRTIO_TEST_CHECK(backend.tx == NULL && backend.tx_poll == NULL &&
                         backend.tx_cancel == NULL && backend.rx_poll == NULL &&
                         backend.rx_release == NULL && backend.time_us == NULL &&
                         backend.guest_offloads_changed == NULL &&
                         backend.mq_changed == NULL && backend.rss_changed == NULL &&
                         backend.hash_changed == NULL && backend.mac_changed == NULL &&
                         backend.stop == NULL && backend.reset == NULL);
    HS_VIRTIO_TEST_CHECK(backend.params.mac[0] == 0x02u &&
                         backend.params.max_virtqueue_pairs == 1u &&
                         backend.params.mtu == 1500u &&
                         backend.params.link_up == 1u);

    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_backend_get_usr(&backend) == NULL);
    uint64_t caps0 = 99, caps1 = 99;
    hs_common_virtio_net_backend_get_caps(&backend, &caps0, &caps1);
    HS_VIRTIO_TEST_CHECK(caps0 == 0 && caps1 == 0);
    hs_common_virtio_net_backend_set_usr(&backend, &g_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_backend_get_usr(&backend) == &g_tag);
    hs_common_virtio_net_backend_set_caps(&backend, 0x123u, 0x456u);
    hs_common_virtio_net_backend_get_caps(&backend, &caps0, &caps1);
    HS_VIRTIO_TEST_CHECK(caps0 == 0x123u && caps1 == 0x456u);
    HS_VIRTIO_TEST_CHECK(backend.params.mtu == 1500u);

    hs_common_virtio_net_params_t params;
    hs_common_virtio_net_params_init(&params);
    static const uint8_t mac[6] = { 9, 8, 7, 6, 5, 4 };
    hs_common_virtio_net_params_set_mac(&params, mac);
    hs_common_virtio_net_params_set_link(&params, 2u, 1280u, 100u, 1u, true, false);
    hs_common_virtio_net_backend_set_params(&backend, &params);
    hs_common_virtio_net_params_t out_params;
    hs_common_virtio_net_backend_get_params(&backend, &out_params);
    HS_VIRTIO_TEST_CHECK(out_params.mac[0] == 9u && out_params.mac[5] == 4u &&
                         out_params.max_virtqueue_pairs == 2u &&
                         out_params.mtu == 1280u && out_params.speed == 100u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_backend_get_usr(&backend) == &g_tag &&
                         backend.caps[0] == 0x123u && backend.caps[1] == 0x456u);
    hs_common_virtio_net_backend_set_params(&backend, NULL);
    hs_common_virtio_net_backend_get_params(&backend, &out_params);
    HS_VIRTIO_TEST_CHECK(out_params.mac[0] == 0x02u &&
                         out_params.max_virtqueue_pairs == 1u &&
                         out_params.mtu == 1500u);
    hs_common_virtio_net_backend_get_params(NULL, &out_params);
    HS_VIRTIO_TEST_CHECK(out_params.mac[0] == 0x02u && out_params.mtu == 1500u);

    hs_common_virtio_net_tx_result_t (*tx_cb)(hs_common_virtio_net_t *,
            const hs_common_virtio_net_tx_packet_t *, uint64_t, void *) = NULL;
    bool (*tx_poll_cb)(hs_common_virtio_net_t *,
            hs_common_virtio_net_tx_completion_t *) = NULL;
    void (*tx_cancel_cb)(hs_common_virtio_net_t *, uint64_t, void *) = NULL;
    int (*rx_poll_cb)(hs_common_virtio_net_t *,
            hs_common_virtio_net_rx_packet_t *) = NULL;
    void (*rx_release_cb)(hs_common_virtio_net_t *,
            const hs_common_virtio_net_rx_packet_t *) = NULL;
    void (*offloads_cb)(hs_common_virtio_net_t *, uint64_t) = NULL;
    void (*mq_cb)(hs_common_virtio_net_t *, uint16_t, uint16_t) = NULL;
    void (*rss_cb)(hs_common_virtio_net_t *, const uint16_t *, uint16_t,
            uint16_t) = NULL;
    void (*hash_cb)(hs_common_virtio_net_t *, uint32_t, const uint8_t *,
            uint32_t, uint32_t) = NULL;
    void (*mac_cb)(hs_common_virtio_net_t *, const uint8_t *) = NULL;
    uint64_t (*time_cb)(hs_common_virtio_net_t *) = NULL;
    void (*stop_cb)(hs_common_virtio_net_t *) = NULL;
    void (*reset_cb)(hs_common_virtio_net_t *) = NULL;

    hs_common_virtio_net_backend_get_tx_callbacks(&backend, &tx_cb, &tx_poll_cb,
            &tx_cancel_cb);
    HS_VIRTIO_TEST_CHECK(tx_cb == NULL && tx_poll_cb == NULL && tx_cancel_cb == NULL);
    hs_common_virtio_net_backend_get_rx_callbacks(&backend, &rx_poll_cb, &rx_release_cb);
    HS_VIRTIO_TEST_CHECK(rx_poll_cb == NULL && rx_release_cb == NULL);
    hs_common_virtio_net_backend_get_control_callbacks(&backend, &offloads_cb, &mq_cb,
            &rss_cb, &hash_cb, &mac_cb);
    HS_VIRTIO_TEST_CHECK(offloads_cb == NULL && mq_cb == NULL && rss_cb == NULL &&
                         hash_cb == NULL && mac_cb == NULL);
    hs_common_virtio_net_backend_get_time_callback(&backend, &time_cb);
    HS_VIRTIO_TEST_CHECK(time_cb == NULL);
    hs_common_virtio_net_backend_get_lifecycle_callbacks(&backend, &stop_cb, &reset_cb);
    HS_VIRTIO_TEST_CHECK(stop_cb == NULL && reset_cb == NULL);

    hs_common_virtio_net_backend_set_tx_callbacks(&backend, hs_net_mock_tx,
            hs_net_mock_tx_poll, hs_net_mock_tx_cancel);
    hs_common_virtio_net_backend_get_tx_callbacks(&backend, &tx_cb, &tx_poll_cb,
            &tx_cancel_cb);
    HS_VIRTIO_TEST_CHECK(tx_cb == hs_net_mock_tx && tx_poll_cb == hs_net_mock_tx_poll &&
                         tx_cancel_cb == hs_net_mock_tx_cancel);
    hs_common_virtio_net_backend_get_rx_callbacks(&backend, &rx_poll_cb, &rx_release_cb);
    HS_VIRTIO_TEST_CHECK(rx_poll_cb == NULL && rx_release_cb == NULL);
    HS_VIRTIO_TEST_CHECK(backend.time_us == NULL && backend.stop == NULL &&
                         backend.reset == NULL && backend.mq_changed == NULL);

    hs_common_virtio_net_backend_set_rx_callbacks(&backend, hs_net_mock_rx_poll,
            hs_net_mock_rx_release);
    hs_common_virtio_net_backend_get_rx_callbacks(&backend, &rx_poll_cb, &rx_release_cb);
    HS_VIRTIO_TEST_CHECK(rx_poll_cb == hs_net_mock_rx_poll &&
                         rx_release_cb == hs_net_mock_rx_release);
    hs_common_virtio_net_backend_get_tx_callbacks(&backend, &tx_cb, &tx_poll_cb,
            &tx_cancel_cb);
    HS_VIRTIO_TEST_CHECK(tx_cb == hs_net_mock_tx && tx_poll_cb == hs_net_mock_tx_poll &&
                         tx_cancel_cb == hs_net_mock_tx_cancel);

    hs_common_virtio_net_backend_set_control_callbacks(&backend, hs_net_mock_offloads,
            hs_net_mock_mq, hs_net_mock_rss, hs_net_mock_hash, hs_net_mock_mac);
    hs_common_virtio_net_backend_get_control_callbacks(&backend, &offloads_cb, &mq_cb,
            &rss_cb, &hash_cb, &mac_cb);
    HS_VIRTIO_TEST_CHECK(offloads_cb == hs_net_mock_offloads && mq_cb == hs_net_mock_mq &&
                         rss_cb == hs_net_mock_rss && hash_cb == hs_net_mock_hash &&
                         mac_cb == hs_net_mock_mac);
    HS_VIRTIO_TEST_CHECK(backend.rx_poll == hs_net_mock_rx_poll &&
                         backend.tx == hs_net_mock_tx && backend.time_us == NULL);

    hs_common_virtio_net_backend_set_time_callback(&backend, hs_net_mock_time);
    hs_common_virtio_net_backend_get_time_callback(&backend, &time_cb);
    HS_VIRTIO_TEST_CHECK(time_cb == hs_net_mock_time);
    HS_VIRTIO_TEST_CHECK(backend.guest_offloads_changed == hs_net_mock_offloads &&
                         backend.stop == NULL);

    hs_common_virtio_net_backend_set_lifecycle_callbacks(&backend, hs_net_mock_stop,
            hs_net_mock_reset);
    hs_common_virtio_net_backend_get_lifecycle_callbacks(&backend, &stop_cb, &reset_cb);
    HS_VIRTIO_TEST_CHECK(stop_cb == hs_net_mock_stop && reset_cb == hs_net_mock_reset);
    HS_VIRTIO_TEST_CHECK(backend.time_us == hs_net_mock_time &&
                         backend.mac_changed == hs_net_mock_mac);

    hs_common_virtio_net_backend_set_tx_callbacks(&backend, NULL, NULL, NULL);
    hs_common_virtio_net_backend_get_tx_callbacks(&backend, &tx_cb, &tx_poll_cb,
            &tx_cancel_cb);
    HS_VIRTIO_TEST_CHECK(tx_cb == NULL && tx_poll_cb == NULL && tx_cancel_cb == NULL);
    HS_VIRTIO_TEST_CHECK(backend.rx_poll == hs_net_mock_rx_poll &&
                         backend.stop == hs_net_mock_stop);

    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_backend_get_usr(NULL) == NULL);
    caps0 = 99;
    caps1 = 99;
    hs_common_virtio_net_backend_get_caps(NULL, &caps0, &caps1);
    HS_VIRTIO_TEST_CHECK(caps0 == 0 && caps1 == 0);
    tx_cb = hs_net_mock_tx;
    tx_poll_cb = hs_net_mock_tx_poll;
    tx_cancel_cb = hs_net_mock_tx_cancel;
    hs_common_virtio_net_backend_get_tx_callbacks(NULL, &tx_cb, &tx_poll_cb,
            &tx_cancel_cb);
    HS_VIRTIO_TEST_CHECK(tx_cb == NULL && tx_poll_cb == NULL && tx_cancel_cb == NULL);
    rx_poll_cb = hs_net_mock_rx_poll;
    rx_release_cb = hs_net_mock_rx_release;
    hs_common_virtio_net_backend_get_rx_callbacks(NULL, &rx_poll_cb, &rx_release_cb);
    HS_VIRTIO_TEST_CHECK(rx_poll_cb == NULL && rx_release_cb == NULL);
    offloads_cb = hs_net_mock_offloads;
    mq_cb = hs_net_mock_mq;
    rss_cb = hs_net_mock_rss;
    hash_cb = hs_net_mock_hash;
    mac_cb = hs_net_mock_mac;
    hs_common_virtio_net_backend_get_control_callbacks(NULL, &offloads_cb, &mq_cb,
            &rss_cb, &hash_cb, &mac_cb);
    HS_VIRTIO_TEST_CHECK(offloads_cb == NULL && mq_cb == NULL && rss_cb == NULL &&
                         hash_cb == NULL && mac_cb == NULL);
    time_cb = hs_net_mock_time;
    hs_common_virtio_net_backend_get_time_callback(NULL, &time_cb);
    HS_VIRTIO_TEST_CHECK(time_cb == NULL);
    stop_cb = hs_net_mock_stop;
    reset_cb = hs_net_mock_reset;
    hs_common_virtio_net_backend_get_lifecycle_callbacks(NULL, &stop_cb, &reset_cb);
    HS_VIRTIO_TEST_CHECK(stop_cb == NULL && reset_cb == NULL);
    hs_common_virtio_net_backend_get_tx_callbacks(&backend, NULL, NULL, NULL);
    hs_common_virtio_net_backend_get_rx_callbacks(&backend, NULL, NULL);
    hs_common_virtio_net_backend_get_control_callbacks(&backend, NULL, NULL, NULL,
            NULL, NULL);
    hs_common_virtio_net_backend_get_time_callback(&backend, NULL);
    hs_common_virtio_net_backend_get_lifecycle_callbacks(&backend, NULL, NULL);
    hs_common_virtio_net_backend_get_caps(&backend, NULL, NULL);

    hs_common_virtio_net_backend_init(NULL);
    hs_common_virtio_net_backend_set_usr(NULL, &g_tag);
    hs_common_virtio_net_backend_set_caps(NULL, 1, 2);
    hs_common_virtio_net_backend_set_params(NULL, &params);
    hs_common_virtio_net_backend_set_tx_callbacks(NULL, hs_net_mock_tx,
            hs_net_mock_tx_poll, hs_net_mock_tx_cancel);
    hs_common_virtio_net_backend_set_rx_callbacks(NULL, hs_net_mock_rx_poll,
            hs_net_mock_rx_release);
    hs_common_virtio_net_backend_set_control_callbacks(NULL, hs_net_mock_offloads,
            hs_net_mock_mq, hs_net_mock_rss, hs_net_mock_hash, hs_net_mock_mac);
    hs_common_virtio_net_backend_set_time_callback(NULL, hs_net_mock_time);
    hs_common_virtio_net_backend_set_lifecycle_callbacks(NULL, hs_net_mock_stop,
            hs_net_mock_reset);
    return true;
}

static bool test_runtime_helpers(void)
{
    hs_vt_env_t env;
    hs_vt_env_init(&env);
    hs_common_virtio_guest_mem_t mem = hs_vt_mem_get(&env.mem);
    hs_common_virtio_lock_t lock = hs_vt_lock_get(&env.lock);

    hs_common_virtio_net_runtime_t runtime;
    memset(&runtime, 0xAA, sizeof(runtime));
    hs_common_virtio_net_runtime_init(&runtime);
    HS_VIRTIO_TEST_CHECK(runtime.mem.read == NULL && runtime.mem.write == NULL &&
                         runtime.mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.lock.lock == NULL && runtime.lock.unlock == NULL &&
                         runtime.lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.irq == NULL && runtime.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_3);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 3u);
    HS_VIRTIO_TEST_CHECK(
            hs_common_virtio_net_runtime_get_transport_version(&runtime) == 3u);

    hs_common_virtio_net_runtime_set_transport_version(&runtime, 2u);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 2u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_runtime_get_transport_version(&runtime) == 2u);
    HS_VIRTIO_TEST_CHECK(runtime.mem.read == NULL && runtime.irq == NULL);

    hs_common_virtio_net_runtime_set_io(&runtime, &mem, &lock,
            hs_virtio_test_irq_cb, &env.irq);
    hs_common_virtio_guest_mem_t out_mem;
    hs_common_virtio_lock_t out_lock;
    hs_common_virtio_irq_callback_t out_irq = NULL;
    void *out_irq_usr = NULL;
    hs_common_virtio_net_runtime_get_io(&runtime, &out_mem, &out_lock, &out_irq,
            &out_irq_usr);
    HS_VIRTIO_TEST_CHECK(out_mem.read == hs_virtio_test_mem_read_cb &&
                         out_mem.write == hs_virtio_test_mem_write_cb &&
                         out_mem.usr == &env.mem);
    HS_VIRTIO_TEST_CHECK(out_lock.lock == hs_virtio_test_lock_cb &&
                         out_lock.unlock == hs_virtio_test_unlock_cb &&
                         out_lock.usr == &env.lock);
    HS_VIRTIO_TEST_CHECK(out_irq == hs_virtio_test_irq_cb && out_irq_usr == &env.irq);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 2u);

    hs_common_virtio_net_runtime_set_transport_version(&runtime,
            HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 1u);
    HS_VIRTIO_TEST_CHECK(
            hs_common_virtio_net_runtime_get_transport_version(&runtime) == 1u);
    HS_VIRTIO_TEST_CHECK(runtime.mem.read == hs_virtio_test_mem_read_cb &&
                         runtime.mem.usr == &env.mem &&
                         runtime.lock.lock == hs_virtio_test_lock_cb &&
                         runtime.irq == hs_virtio_test_irq_cb &&
                         runtime.irq_usr == &env.irq);

    hs_common_virtio_net_runtime_set_io(&runtime, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(runtime.mem.read == NULL && runtime.mem.write == NULL &&
                         runtime.mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.lock.lock == NULL && runtime.lock.unlock == NULL &&
                         runtime.lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.irq == NULL && runtime.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 1u);

    hs_common_virtio_net_runtime_get_io(NULL, &out_mem, &out_lock, &out_irq,
            &out_irq_usr);
    HS_VIRTIO_TEST_CHECK(out_mem.read == NULL && out_mem.write == NULL &&
                         out_mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(out_lock.lock == NULL && out_lock.unlock == NULL &&
                         out_lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(out_irq == NULL && out_irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(
            hs_common_virtio_net_runtime_get_transport_version(NULL) == 0u);
    hs_common_virtio_net_runtime_get_io(&runtime, NULL, NULL, NULL, NULL);

    hs_common_virtio_net_runtime_init(NULL);
    hs_common_virtio_net_runtime_set_io(NULL, &mem, &lock, hs_virtio_test_irq_cb,
            &env.irq);
    hs_common_virtio_net_runtime_set_transport_version(NULL, 1u);
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(test_tx_meta_helpers());
    HS_VIRTIO_TEST_CHECK(test_tx_packet_helpers());
    HS_VIRTIO_TEST_CHECK(test_tx_completion_helpers());
    HS_VIRTIO_TEST_CHECK(test_rx_packet_helpers());
    HS_VIRTIO_TEST_CHECK(test_params_helpers());
    HS_VIRTIO_TEST_CHECK(test_rss_config_helpers());
    HS_VIRTIO_TEST_CHECK(test_rss_context_helpers());
    HS_VIRTIO_TEST_CHECK(test_backend_helpers());
    HS_VIRTIO_TEST_CHECK(test_runtime_helpers());
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
