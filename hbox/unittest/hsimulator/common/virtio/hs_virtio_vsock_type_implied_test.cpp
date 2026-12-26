#include "hs_virtio_vsock_test_common.h"
static hs_common_virtio_vsock_t g_dev; static hs_vt_env_t g_env;
static hs_vsock_test_mock_t g_mock; static hs_common_virtio_vsock_backend_t g_backend;
static bool init_dev(uint32_t features, uint32_t caps)
{
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, features, caps, 3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    return true;
}
static bool recv_one(uint16_t expect_type, uint16_t expect_op, uint16_t *op_out)
{
    hs_virtio_test_mem_t *mem = &g_env.mem;
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint32_t used = hs_vsock_used_idx(&g_dev, 0);
    if(used == 0) { fprintf(stderr,"dbg used0 ctrl=%u req=%u\n",g_dev.ctrl_count,g_mock.req_calls); if(op_out) *op_out = 0xffff; return false; }
    uint32_t len; uint16_t type=0, op=0;
    hs_vsock_read_hdr(mem, HS_VSOCK_TEST_RX_ADDR, NULL, NULL, NULL, NULL, &len, &type, &op, NULL, NULL, NULL);
    if(op_out) *op_out = op;
    if(!(len == 44 && type == expect_type && op == expect_op)) fprintf(stderr,"dbg len=%u type=%u op=%u expect=%u/%u used=%u\n",len,type,op,expect_type,expect_op,used);
    (void)len;
    return type == expect_type && op == expect_op;
}
static bool run(void)
{
    /* 未协商任何设备位 -> 隐含 STREAM */
    HS_VIRTIO_TEST_CHECK(init_dev(0x1, 0x3));
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    if(!hs_vsock_setup_q(&g_dev, 0, 8) || !hs_vsock_setup_q(&g_dev, 1, 8)) return false;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 1);
    uint16_t op = 0;
    HS_VIRTIO_TEST_CHECK(recv_one(1, HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE, &op));
    hs_common_virtio_vsock_deinit(&g_dev);
    /* SEQPACKET 未协商 -> RST, type 复制 */
    HS_VIRTIO_TEST_CHECK(init_dev(0x1, 0x3));
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_STREAM}) == HS_COMMON_VIRTIO_OK);
    if(!hs_vsock_setup_q(&g_dev, 0, 8) || !hs_vsock_setup_q(&g_dev, 1, 8)) return false;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 2, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 0);
    HS_VIRTIO_TEST_CHECK(recv_one(2, HS_COMMON_VIRTIO_VSOCK_OP_RST, &op));
    /* 未知 type 9 -> RST type9 */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 9, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(recv_one(9, HS_COMMON_VIRTIO_VSOCK_OP_RST, &op));
    /* RST 不再回 RST */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 9, HS_COMMON_VIRTIO_VSOCK_OP_RST, 0, 0, 0, NULL);
    g_dev.ctrl_count = 0;
    uint32_t used_before = hs_vsock_used_idx(&g_dev, 0);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == used_before);
    hs_common_virtio_vsock_deinit(&g_dev);
    /* 仅 NO_IMPLIED -> 无类型，STREAM 请求回 RST */
    HS_VIRTIO_TEST_CHECK(init_dev(0x7, 0x3));
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM}) == HS_COMMON_VIRTIO_OK);
    if(!hs_vsock_setup_q(&g_dev, 0, 8) || !hs_vsock_setup_q(&g_dev, 1, 8)) return false;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 0);
    HS_VIRTIO_TEST_CHECK(recv_one(1, HS_COMMON_VIRTIO_VSOCK_OP_RST, &op));
    hs_common_virtio_vsock_deinit(&g_dev);
    /* SEQPACKET 未协商 NO_IMPLIED -> 隐含 STREAM + SEQPACKET */
    HS_VIRTIO_TEST_CHECK(init_dev(0x7, 0x3));
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET}) == HS_COMMON_VIRTIO_OK);
    if(!hs_vsock_setup_q(&g_dev, 0, 8) || !hs_vsock_setup_q(&g_dev, 1, 8)) return false;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 1);
    HS_VIRTIO_TEST_CHECK(recv_one(1, HS_COMMON_VIRTIO_VSOCK_OP_RESPONSE, &op));
    hs_common_virtio_vsock_deinit(&g_dev);
    /* SEQPACKET + NO_IMPLIED -> 不接受 STREAM */
    HS_VIRTIO_TEST_CHECK(init_dev(0x7, 0x3));
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET,
            HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM}) == HS_COMMON_VIRTIO_OK);
    if(!hs_vsock_setup_q(&g_dev, 0, 8) || !hs_vsock_setup_q(&g_dev, 1, 8)) return false;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST, 0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.req_calls == 0);
    HS_VIRTIO_TEST_CHECK(recv_one(1, HS_COMMON_VIRTIO_VSOCK_OP_RST, &op));
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
