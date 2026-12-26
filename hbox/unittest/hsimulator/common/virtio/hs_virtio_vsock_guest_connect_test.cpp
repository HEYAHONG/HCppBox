#include "hs_virtio_vsock_test_common.h"
static hs_common_virtio_vsock_t g_dev; static hs_vt_env_t g_env;
static hs_vsock_test_mock_t g_mock; static hs_common_virtio_vsock_backend_t g_backend;
static bool init_dev(uint32_t max_conns)
{
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x7, 0x3, 3, 0);
    g_backend.params.max_conns = max_conns;
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_STREAM,
            HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET, HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev(0));
    g_mock.req_mode = HS_COMMON_VIRTIO_VSOCK_RES_ACCEPTED;
    g_mock.req_backend_id_value = 7;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST,
            0, 555, 10, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_req.src_cid == 3 && g_mock.last_req.dst_cid == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.last_req.src_port == 200 && g_mock.last_req.dst_port == 100);
    HS_VIRTIO_TEST_CHECK(g_mock.last_req.type == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.req_token != 0 && g_mock.req_ctx != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 1) == 0);
    /* RESPONSE 地址交换/credit/ctrl优先 */
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 44);
    uint64_t sc=0, dc=0; uint32_t sp=0, dp=0, len=0, flags=0, alloc=0, fwd=0; uint16_t typ=0, op=0;
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(sc == 2 && dc == 3 && sp == 100 && dp == 200 && len == 0);
    HS_VIRTIO_TEST_CHECK(typ == 1 && op == HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE && flags == 0);
    HS_VIRTIO_TEST_CHECK(alloc == g_dev.buf_alloc && fwd == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.connected_calls == 1 && g_mock.last_connected_bid == 7);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].backend_id == 7 && g_dev.conns[0].guest_buf_alloc == 555 &&
            g_dev.conns[0].guest_fwd_cnt == 10);
    /* duplicate REQUEST -> RST, backend request 不再调用 */
    uint64_t sc2; uint32_t alloc2;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST,
            0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 1);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op,
            &flags, &alloc2, &fwd);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RST && typ == 1);
    (void)sc2; (void)alloc2;
    hs_common_virtio_vsock_deinit(&g_dev);

    /* REJECTED -> RST, 不建槽 */
    HS_VIRTIO_TEST_CHECK(init_dev(0));
    g_mock.req_mode = HS_COMMON_VIRTIO_VSOCK_RES_REJECTED;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 201, 101, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.connected_calls == 0);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op,
            &flags, &alloc, &fwd);
    HS_VIRTIO_TEST_CHECK(sc == 2 && dc == 3 && sp == 101 && dp == 201 && typ == 1 &&
            op == HS_COMMON_VIRTIO_VSOCK_OP_RST && alloc == 0 && fwd == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 无空闲槽 -> RST；max_conns=1 已占用后第二元组拒绝 */
    HS_VIRTIO_TEST_CHECK(init_dev(1));
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    uint32_t reqs = g_mock.req_calls;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 202, 102, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == reqs);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &typ, &op, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(op == HS_COMMON_VIRTIO_VSOCK_OP_RST && sp == 102 && dp == 202);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* malformed/地址非法/短包 */
    HS_VIRTIO_TEST_CHECK(init_dev(0));
    /* src cid 不匹配 -> 丢弃 */
    hs_vsock_publish_tx_packet(&g_dev, 9, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 0 && g_dev.ctrl_count == 0);
    /* 高 32 位非0 dst cid -> 丢弃 */
    hs_vsock_publish_tx_packet(&g_dev, 3, 0x100000002ull, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 0 && g_dev.ctrl_count == 0);
    /* REQUEST len!=0 -> malformed 丢弃 */
    uint8_t one[1] = {0x55};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 1, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, one);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 0 && g_dev.ctrl_count == 0);
    /* 短包 */
    uint8_t hdr[44]; hs_vsock_make_hdr(hdr, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0);
    hs_virtio_test_mem_store_bytes(&g_env.mem, HS_VSOCK_TEST_DATA_ADDR, hdr, 20);
    { uint32_t slot=0,next=0,uslot=0; hs_vsock_publish(&g_dev,1,3,HS_VSOCK_TEST_DATA_ADDR,20,false,0,0); }
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 0 && hs_vsock_last_used_len(&g_dev,1) == 0);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
