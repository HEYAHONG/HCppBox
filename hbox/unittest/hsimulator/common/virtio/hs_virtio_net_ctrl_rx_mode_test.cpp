#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static bool cmd(uint8_t cmd, const uint8_t *data, uint32_t len)
{
    uint8_t ack, res[8]; uint32_t rlen, used;
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 0, cmd, data, len, 8,
            &ack, res, &rlen, &used));
    return ack == HS_COMMON_VIRTIO_NET_OK && used == 1;
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_CTRL_RX,
             HS_COMMON_VIRTIO_NET_F_CTRL_RX_EXTRA});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_CTRL_RX, HS_COMMON_VIRTIO_NET_F_CTRL_RX_EXTRA}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    uint8_t one = 1, zero = 0, two = 2;
    uint8_t two_bytes[2] = {1, 1};
    HS_VIRTIO_TEST_CHECK(cmd(0, &one, 1)); HS_VIRTIO_TEST_CHECK(g_dev.rx_mode_promisc == 1);
    HS_VIRTIO_TEST_CHECK(cmd(1, &two, 1)); HS_VIRTIO_TEST_CHECK(g_dev.rx_mode_allmulti == 1);
    HS_VIRTIO_TEST_CHECK(cmd(2, &one, 1)); HS_VIRTIO_TEST_CHECK(g_dev.rx_mode_alluni == 1);
    HS_VIRTIO_TEST_CHECK(cmd(3, &one, 1)); HS_VIRTIO_TEST_CHECK(g_dev.rx_mode_nomulti == 1);
    HS_VIRTIO_TEST_CHECK(cmd(4, &one, 1)); HS_VIRTIO_TEST_CHECK(g_dev.rx_mode_nouni == 1);
    HS_VIRTIO_TEST_CHECK(cmd(5, &one, 1)); HS_VIRTIO_TEST_CHECK(g_dev.rx_mode_nobcast == 1);
    HS_VIRTIO_TEST_CHECK(cmd(0, &zero, 1)); HS_VIRTIO_TEST_CHECK(g_dev.rx_mode_promisc == 0);
    /* 非法长度/命令 ERR */
    HS_VIRTIO_TEST_CHECK(!cmd(0, &one, 0));
    HS_VIRTIO_TEST_CHECK(!cmd(0, two_bytes, 2));
    HS_VIRTIO_TEST_CHECK(!cmd(6, &one, 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_mode_promisc == 0 && g_dev.rx_mode_allmulti == 0 &&
            g_dev.rx_mode_alluni == 0 && g_dev.rx_mode_nomulti == 0 &&
            g_dev.rx_mode_nouni == 0 && g_dev.rx_mode_nobcast == 0);
    hs_common_virtio_net_deinit(&g_dev);
    /* 未协商 CTRL_RX_EXTRA：cmd3..5 ERR */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_CTRL_RX});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_CTRL_RX}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(cmd(0, &one, 1));
    HS_VIRTIO_TEST_CHECK(!cmd(3, &one, 1));
    HS_VIRTIO_TEST_CHECK(!cmd(5, &one, 1));
    hs_common_virtio_net_deinit(&g_dev);
    /* 未协商 CTRL_RX：全部 ERR */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(!cmd(0, &one, 1));
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
