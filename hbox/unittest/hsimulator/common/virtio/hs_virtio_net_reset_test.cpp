#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_STATUS,
             HS_COMMON_VIRTIO_NET_F_MTU, HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX,
             HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_CTRL_RX,
             HS_COMMON_VIRTIO_NET_F_CTRL_MAC_ADDR});
    g_backend.params.mtu = 1400;
    g_backend.params.speed = 100;
    g_backend.params.duplex = 1;
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_STATUS, HS_COMMON_VIRTIO_NET_F_MTU,
            HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX, HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_CTRL_RX, HS_COMMON_VIRTIO_NET_F_CTRL_MAC_ADDR}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 1, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    uint8_t one = 1, ack, res[8]; uint32_t rlen, used;
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 0, 0, &one, 1, 8,
            &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK && g_dev.rx_mode_promisc == 1);
    uint8_t mac[6] = {0x02,1,2,3,4,5};
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 1, 1, mac, 6, 8,
            &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_link_event(&g_dev, false));
    hs_common_virtio_net_announce_event(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_speed_duplex_event(&g_dev, 1000, 0));
    g_mock.tx_result = HS_COMMON_VIRTIO_NET_TX_PENDING;
    uint8_t hdr[32]; uint8_t payload[32]; memset(payload, 0x55, sizeof(payload));
    hs_net_make_tx_hdr(hdr, false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uint32_t used_len = 0;
    HS_VIRTIO_TEST_CHECK(hs_net_publish_tx(&g_dev, &g_env.mem, 1, hdr, 12, payload, 32, &used_len));
    uint64_t token = g_mock.last_token; void *ctx = g_mock.last_ctx;
    uint32_t gen0 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_cancel_calls == 1 && g_mock.last_cancel_token == token && g_mock.last_cancel_ctx == ctx);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0 + 1u);
    /* 配置恢复初值, mtu 不变 */
    HS_VIRTIO_TEST_CHECK(g_dev.mac[0] == 0x02 && g_dev.mac[1] == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.link_up == 1 && g_dev.announce == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.speed == 100 && g_dev.duplex == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.mtu == 1400);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_mode_promisc == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.cvq_command_num == 0 && g_dev.cvq_ok_num == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.guest_offloads == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_link_valid == 0 && g_dev.pending_mac_valid == 0);
    /* deinit/reinit */
    hs_common_virtio_net_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.stop_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC}) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_net_deinit(&g_dev);
    /* init 失败不调用 deinit/stop */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 17,
            {HS_COMMON_VIRTIO_NET_F_MAC});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(g_mock.stop_calls == 0);
    return true;
}
int main(void){ return run()?0:1; }
