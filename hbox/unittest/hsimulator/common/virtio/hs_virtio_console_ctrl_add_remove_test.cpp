#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static bool recv_ev(uint32_t expect_id, uint32_t expect_ev)
{
    uint32_t id, ev, val, plen; uint8_t pay[128];
    uint32_t len = hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false);
    HS_VIRTIO_TEST_CHECK(len == 8);
    HS_VIRTIO_TEST_CHECK(id == expect_id && ev == expect_ev);
    return true;
}
static bool run(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT, 2, 80, 24);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 4, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(recv_ev(0, HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].added == 1 && g_dev.ports[1].exists == 0);
    /* 热插 port1 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_add_event(&g_dev, 1, true, "vport1", 6));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].exists == 1 && g_dev.ports[1].added == 0);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_console_port_add_event(&g_dev, 1, true, "x", 1));
    HS_VIRTIO_TEST_CHECK(recv_ev(1, HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].added == 1);
    /* port1 数据路径可用（RX q4） */
    const uint8_t dat[4] = {7,8,9,10};
    hs_console_add_rx(&g_mock, 1, dat, 4);
    hs_console_publish(NULL, &g_dev, 4, 0, 0x13000, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 4) == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 4) == 4);
    /* 移除 port1：先持有 RX 槽，remove 停数据并 complete0，发 REMOVE */
    hs_console_publish(NULL, &g_dev, 4, 1, 0x13100, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_remove_event(&g_dev, 1));
    HS_VIRTIO_TEST_CHECK(g_mock.port_removed_calls == 1 && g_mock.last_removed_port == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].exists == 0);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 4) == 2);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 4) == 0);
    HS_VIRTIO_TEST_CHECK(recv_ev(1, HS_COMMON_VIRTIO_CONSOLE_DEVICE_REMOVE));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].added == 0 && g_dev.ports[1].remove_pending == 0);
    /* 移除后队列不投递 */
    uint32_t polls = g_mock.rx_poll_calls;
    hs_console_add_rx(&g_mock, 1, dat, 4);
    hs_console_publish(NULL, &g_dev, 4, 2, 0x13200, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == polls);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 4) == 2);
    /* 热插重新 add */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_add_event(&g_dev, 1, false, "p1b", 3));
    HS_VIRTIO_TEST_CHECK(recv_ev(1, HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].added == 1);
    hs_console_add_rx(&g_mock, 1, dat, 4);
    hs_console_publish(NULL, &g_dev, 4, 3, 0x13300, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 4) == 3);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_console_port_remove_event(&g_dev, 0));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_console_port_remove_event(&g_dev, 2));
    hs_common_virtio_console_deinit(&g_dev);
    /* added==0 时 remove 不发 REMOVE 消息 */
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT, 2, 80, 24);
    hs_console_test_config_port(&g_mock, 1, true, false, false, "p1", 2);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_remove_event(&g_dev, 1));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].exists == 0 && g_dev.events_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_removed_port == 1);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_console_port_add_event(&g_dev, 2, true, "x", 1));
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
