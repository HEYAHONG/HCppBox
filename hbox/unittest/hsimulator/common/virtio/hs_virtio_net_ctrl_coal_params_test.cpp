#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static bool ctrl_x(uint8_t cls, uint8_t cmd, const uint8_t *data, uint32_t len,
        uint32_t writable, uint8_t *ack, uint8_t *res, uint32_t *rlen, uint32_t *used)
{
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 4, cls, cmd,
            data, len, writable, ack, res, rlen, used));
    return true;
}
static bool coal_set_default(bool tx, uint32_t mp, uint32_t mu)
{
    uint8_t d[8]; hs_common_virtio_encode_u32(d, mp, false);
    hs_common_virtio_encode_u32(d + 4, mu, false);
    uint8_t ack, res[16]; uint32_t rlen, used;
    HS_VIRTIO_TEST_CHECK(ctrl_x(6, tx ? 0 : 1, d, 8, 16, &ack, res, &rlen, &used));
    return ack == HS_COMMON_VIRTIO_NET_OK;
}
static bool coal_vq_set(uint16_t vq, uint32_t mp, uint32_t mu, uint8_t *ack)
{
    uint8_t d[12]; memset(d, 0, sizeof(d));
    hs_common_virtio_encode_u16(d, vq, false);
    hs_common_virtio_encode_u32(d + 4, mp, false);
    hs_common_virtio_encode_u32(d + 8, mu, false);
    uint8_t res[16]; uint32_t rlen, used;
    HS_VIRTIO_TEST_CHECK(ctrl_x(6, 2, d, 12, 16, ack, res, &rlen, &used));
    return true;
}
static bool coal_vq_get(uint16_t vq, uint32_t dlen, uint32_t writable,
        uint8_t *ack, uint32_t *mp, uint32_t *mu, uint32_t *used)
{
    uint8_t d[12]; memset(d, 0, sizeof(d));
    hs_common_virtio_encode_u16(d, vq, false);
    uint8_t res[16]; uint32_t rlen;
    HS_VIRTIO_TEST_CHECK(ctrl_x(6, 3, d, dlen, writable, ack, res, &rlen, used));
    if(*ack == HS_COMMON_VIRTIO_NET_OK && res != NULL)
    {
        *mp = hs_common_virtio_decode_u32(res, false);
        *mu = hs_common_virtio_decode_u32(res + 4, false);
    }
    return true;
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 2,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_MQ,
             HS_COMMON_VIRTIO_NET_F_NOTF_COAL, HS_COMMON_VIRTIO_NET_F_VQ_NOTF_COAL});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_MQ, HS_COMMON_VIRTIO_NET_F_NOTF_COAL,
            HS_COMMON_VIRTIO_NET_F_VQ_NOTF_COAL, HS_COMMON_VIRTIO_F_RING_RESET}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 4, 4));
    uint8_t ack = 0xff, res[16]; uint32_t rlen=0, used=0, mp=0xdead, mu=0xdead;
    /* 控制队列索引先判 */
    HS_VIRTIO_TEST_CHECK(coal_vq_get(4, 4, 16, &ack, &mp, &mu, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    /* 禁用队列错误 */
    HS_VIRTIO_TEST_CHECK(coal_vq_get(2, 4, 16, &ack, &mp, &mu, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    /* VQ_GET 4/12 字节可读，结果 8 字节，used=9 */
    HS_VIRTIO_TEST_CHECK(coal_vq_get(1, 4, 16, &ack, &mp, &mu, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK && used == 9 && mp == 0 && mu == 0);
    HS_VIRTIO_TEST_CHECK(coal_vq_get(1, 12, 16, &ack, &mp, &mu, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK && used == 9 && mp == 0 && mu == 0);
    HS_VIRTIO_TEST_CHECK(coal_vq_get(1, 4, 8, &ack, &mp, &mu, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    /* VQ_SET/GET */
    HS_VIRTIO_TEST_CHECK(coal_vq_set(1, 9, 90, &ack)); HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK(coal_vq_get(1, 4, 16, &ack, &mp, &mu, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK && mp == 9 && mu == 90);
    HS_VIRTIO_TEST_CHECK(coal_vq_set(0, 7, 70, &ack)); HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK(coal_vq_set(3, 1, 1, &ack)); HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    HS_VIRTIO_TEST_CHECK(coal_vq_set(2, 1, 1, &ack)); HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    /* 启用双队列后 TX_SET 覆盖全部 tx 队列 */
    uint8_t pairs[2]; hs_common_virtio_encode_u16(pairs, 2, false);
    HS_VIRTIO_TEST_CHECK(ctrl_x(4, 0, pairs, 2, 16, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK(coal_set_default(true, 2, 5));
    HS_VIRTIO_TEST_CHECK(coal_vq_get(1, 4, 16, &ack, &mp, &mu, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK && mp == 2 && mu == 5);
    HS_VIRTIO_TEST_CHECK(coal_vq_get(3, 4, 16, &ack, &mp, &mu, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK && mp == 2 && mu == 5);
    HS_VIRTIO_TEST_CHECK(coal_set_default(false, 3, 6));
    HS_VIRTIO_TEST_CHECK(coal_vq_get(0, 4, 16, &ack, &mp, &mu, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK && mp == 3 && mu == 6);
    HS_VIRTIO_TEST_CHECK(coal_vq_get(2, 4, 16, &ack, &mp, &mu, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK && mp == 3 && mu == 6);
    /* 队列 reset 恢复方向 default */
    HS_VIRTIO_TEST_CHECK(coal_vq_set(1, 99, 99, &ack));
    hs_vt_mmio_queue_reset(&g_dev.mmio, 1);
    HS_VIRTIO_TEST_CHECK(coal_vq_get(1, 4, 16, &ack, &mp, &mu, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK && mp == 2 && mu == 5);
    hs_common_virtio_net_deinit(&g_dev);

    /* RSS enabled masks 范围 */
    uint16_t table[1] = {1};
    uint8_t rssdata[64]; uint8_t *p = rssdata;
    hs_common_virtio_encode_u32(p, 1, false); p += 4;
    hs_common_virtio_encode_u16(p, 0, false); p += 2;
    hs_common_virtio_encode_u16(p, 1, false); p += 2;
    hs_common_virtio_encode_u16(p, table[0], false); p += 2;
    hs_common_virtio_encode_u16(p, 1, false); p += 2;
    *p++ = 1; *p++ = 0x11;
    uint32_t rsslen = (uint32_t)(p - rssdata);
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 2,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_RSS,
             HS_COMMON_VIRTIO_NET_F_NOTF_COAL, HS_COMMON_VIRTIO_NET_F_VQ_NOTF_COAL});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_RSS, HS_COMMON_VIRTIO_NET_F_NOTF_COAL,
            HS_COMMON_VIRTIO_NET_F_VQ_NOTF_COAL}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 4, 4));
    HS_VIRTIO_TEST_CHECK(ctrl_x(4, 1, rssdata, rsslen, 16, &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    /* tx 仅 bit0 启用，q3 ERR；rx mask=bit1，q0 ERR、q2 OK */
    HS_VIRTIO_TEST_CHECK(coal_vq_set(3, 1, 1, &ack)); HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    HS_VIRTIO_TEST_CHECK(coal_vq_set(2, 1, 1, &ack)); HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK(coal_vq_get(0, 4, 16, &ack, &mp, &mu, &used)); HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
