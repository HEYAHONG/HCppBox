#include "hs_virtio_vsock_test_common.h"
static hs_common_virtio_vsock_t g_dev; static hs_vt_env_t g_env;
static hs_vsock_test_mock_t g_mock; static hs_common_virtio_vsock_backend_t g_backend;
static bool run(void)
{
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x7, 0x3, 3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_STREAM,
            HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    uint32_t len=0; uint16_t type=0, op=0; uint64_t sc=0, dc=0; uint32_t sp=0, dp=0;
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 44);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &type, &op, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(sc == 2 && dc == 3 && sp == 100 && dp == 200 && len == 0 && type == 1 && op == 2);
    /* TX len 只取前 len 有效、多余忽略 */
    uint8_t hdr[44], pay[12];
    hs_vsock_make_hdr(hdr, 3, 2, 200, 100, 4, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW, 0, 65536, 0);
    memcpy(pay, "abcdEXTRA", 9);
    hs_virtio_test_mem_store_bytes(&g_env.mem, HS_VSOCK_TEST_DATA_ADDR, hdr, 44);
    hs_virtio_test_mem_store_bytes(&g_env.mem, HS_VSOCK_TEST_DATA_ADDR + 44, pay, 8);
    hs_vsock_publish(&g_dev, 1, 0, HS_VSOCK_TEST_DATA_ADDR, 44 + 8, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1 && g_mock.tx_len == 4);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_captured_len == 4 && memcmp(g_mock.tx_captured, "abcd", 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 1) == 0);
    /* 短缓冲 <44 malformed used0 不转发 */
    uint32_t calls = g_mock.tx_calls;
    hs_virtio_test_mem_store_bytes(&g_env.mem, HS_VSOCK_TEST_DATA_ADDR, hdr, 30);
    hs_vsock_publish(&g_dev, 1, 1, HS_VSOCK_TEST_DATA_ADDR, 30, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == calls);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 1) == 0);
    /* 44+len 超过可读长度 malformed */
    hs_virtio_test_mem_store_bytes(&g_env.mem, HS_VSOCK_TEST_DATA_ADDR, hdr, 44);
    uint32_t used = hs_vsock_used_idx(&g_dev, 1);
    hs_vsock_publish(&g_dev, 1, 2, HS_VSOCK_TEST_DATA_ADDR, 44 + 3, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == calls);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == used + 1u);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 1) == 0);
    /* 先发送 RW 接受后产生的 CREDIT_UPDATE */
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    /* RX used = 44+len、len 字段正确 */
    const uint8_t data[5] = {9,8,7,6,5};
    hs_vsock_mock_add_rx(&g_mock, 7, data, 5, 0);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 0) == 49);
    hs_vsock_read_hdr(&g_env.mem, HS_VSOCK_TEST_RX_ADDR, &sc, &dc, &sp, &dp, &len, &type, &op, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(sc == 2 && dc == 3 && sp == 100 && dp == 200 && len == 5 && op == 5);
    uint8_t rp[5]; hs_virtio_test_mem_load_bytes(&g_env.mem, HS_VSOCK_TEST_RX_ADDR + 44, rp, 5);
    HS_VIRTIO_TEST_CHECK(memcmp(rp, data, 5) == 0);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
