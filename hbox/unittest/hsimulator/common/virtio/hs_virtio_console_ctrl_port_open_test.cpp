#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static bool recv_add(void)
{
    uint32_t id=0, ev=0, val=0, plen=0; uint8_t pay[128];
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 8);
    HS_VIRTIO_TEST_CHECK(id == 0 && ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD);
    return true;
}
static bool run(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT, 1, 80, 24);
    hs_console_test_config_port(&g_mock, 0, true, true, false, "ttyS0", 5);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(recv_add());
    /* 驱动 PORT_OPEN -> guest_open + 后端通知 */
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].guest_open == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.port_open_calls == 1 && g_mock.last_open_port == 0 &&
            g_mock.last_open_value == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN, 0, false) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].guest_open == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.port_open_calls == 2 && g_mock.last_open_value == 0);
    /* 未知/非法 id 忽略 */
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 9,
            HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.port_open_calls == 2);
    /* PORT_READY 后 host open 事件入队 */
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_PORT_READY, 1, false) == 0);
    uint32_t id, ev, val, plen; uint8_t pay[128];
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 8);
    HS_VIRTIO_TEST_CHECK(ev == HS_COMMON_VIRTIO_CONSOLE_CONSOLE_PORT);
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 13);
    HS_VIRTIO_TEST_CHECK(ev == HS_COMMON_VIRTIO_CONSOLE_PORT_NAME);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_open_event(&g_dev, 0, true));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].host_open == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 8);
    HS_VIRTIO_TEST_CHECK(id == 0 && ev == HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN && val == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_open_event(&g_dev, 0, false));
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 8);
    HS_VIRTIO_TEST_CHECK(ev == HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN && val == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.port_open_calls == 2); /* host 事件不回调后端 */
    hs_common_virtio_console_deinit(&g_dev);
    /* 未 added 端口忽略 */
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT, 2, 80, 24);
    hs_console_test_config_port(&g_mock, 1, true, false, false, "p1", 2);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 1,
            HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.port_open_calls == 0 && g_dev.ports[1].guest_open == 0);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
