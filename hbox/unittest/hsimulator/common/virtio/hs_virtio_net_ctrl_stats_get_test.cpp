#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static uint32_t build_elem(uint8_t *out, uint16_t vq, uint64_t bits)
{
    memset(out, 0, 16);
    hs_common_virtio_encode_u16(out, vq, false);
    hs_common_virtio_encode_u64(out + 8, bits, false);
    return 16;
}
static bool get_cmd(const uint8_t *data, uint32_t len, uint32_t writable,
        uint8_t *ack, uint8_t *res, uint32_t *rlen, uint32_t *used)
{
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 8, 1, data, len,
            writable, ack, res, rlen, used));
    return true;
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_DEVICE_STATS,
             HS_COMMON_VIRTIO_NET_F_GUEST_CSUM, HS_COMMON_VIRTIO_NET_F_GUEST_TSO4,
             HS_COMMON_VIRTIO_NET_F_CSUM, HS_COMMON_VIRTIO_NET_F_HOST_TSO4,
             HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_DEVICE_STATS, HS_COMMON_VIRTIO_NET_F_GUEST_CSUM,
            HS_COMMON_VIRTIO_NET_F_GUEST_TSO4, HS_COMMON_VIRTIO_NET_F_CSUM,
            HS_COMMON_VIRTIO_NET_F_HOST_TSO4, HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    uint8_t data[64], res[512]; uint8_t ack = 0xff; uint32_t rlen=0, used=0;
    /* 两元素：RX 全类型 + TX 全类型，按位升序 */
    uint64_t rx_bits = (1ULL<<0)|(1ULL<<1)|(1ULL<<2)|(1ULL<<3);
    uint64_t tx_bits = (1ULL<<16)|(1ULL<<17)|(1ULL<<18)|(1ULL<<19);
    uint32_t len = build_elem(data, 0, rx_bits);
    len += build_elem(data + 16, 1, tx_bits);
    HS_VIRTIO_TEST_CHECK(get_cmd(data, len, 400, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK(used == 1 + 320 && rlen == 320);
    const uint32_t types[] = {0,1,2,3,16,17,18,19};
    const uint32_t sizes[] = {56,40,40,24,56,24,56,24};
    uint32_t off = 0;
    for(uint32_t i = 0; i < 8; i++)
    {
        HS_VIRTIO_TEST_CHECK(res[off] == types[i]);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(res + off + 4, false) == (i < 4 ? 0 : 1));
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(res + off + 6, false) == sizes[i]);
        off += sizes[i];
    }
    /* CVQ 索引优先（偶数冲突），command_num/ok_num 含当前 */
    len = build_elem(data, 2, (1ULL << 32));
    HS_VIRTIO_TEST_CHECK(get_cmd(data, len, 64, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK && used == 25 && rlen == 24);
    HS_VIRTIO_TEST_CHECK(res[0] == 32 && hs_common_virtio_decode_u16(res + 4, false) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u64(res + 8, false) == 2);  /* command_num */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u64(res + 16, false) == 2); /* ok_num */
    /* 容量截断完整 reply 边界 */
    len = build_elem(data, 0, (1ULL<<0)|(1ULL<<1));
    HS_VIRTIO_TEST_CHECK(get_cmd(data, len, 1 + 56 + 20, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK && used == 1 + 56 && rlen == 56);
    HS_VIRTIO_TEST_CHECK(res[0] == 0 && hs_common_virtio_decode_u16(res + 6, false) == 56);
    /* 错误原子性：未知类型 / 类型与队列不匹配 / 长度错误 */
    len = build_elem(data, 0, (1ULL<<4));
    HS_VIRTIO_TEST_CHECK(get_cmd(data, len, 64, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    len = build_elem(data, 0, (1ULL<<16));
    HS_VIRTIO_TEST_CHECK(get_cmd(data, len, 64, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    len = build_elem(data, 3, (1ULL<<16));
    HS_VIRTIO_TEST_CHECK(get_cmd(data, len, 64, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    HS_VIRTIO_TEST_CHECK(get_cmd(data, 0, 64, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    HS_VIRTIO_TEST_CHECK(get_cmd(data, 17, 64, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    hs_common_virtio_net_deinit(&g_dev);
    /* 未协商特性类型整条 ERR */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_DEVICE_STATS,
             HS_COMMON_VIRTIO_NET_F_GUEST_CSUM});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_DEVICE_STATS}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    len = build_elem(data, 0, (1ULL<<1));
    HS_VIRTIO_TEST_CHECK(get_cmd(data, len, 64, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
