#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static bool recv_ev(uint32_t *id, uint32_t *ev)
{
    uint32_t val = 0, plen = 0; uint8_t pay[128];
    uint32_t len = hs_console_ctrl_recv(&g_dev, 128, id, ev, &val, pay, &plen, false);
    return len != 0;
}
static bool init_dev(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            1u << HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT, 2, 80, 24);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev,
            {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, false) == 0);
    /* 无 ctrl rx 缓冲：ADD0 已排队；新增 port1 的 ADD 也排队 */
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_add_event(&g_dev, 1, true, "p1", 2));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].exists == 1 && g_dev.ports[1].added == 0 &&
            g_dev.ports[1].add_pending == 1 && g_dev.events_count == 2);
    /* 发送前移除 port1：取消已排队 ADD，不向 guest 发送不存在端口 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_remove_event(&g_dev, 1));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].exists == 0 && g_dev.ports[1].added == 0 &&
            g_dev.ports[1].add_pending == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 1);
    uint32_t id = 99, ev = 99;
    HS_VIRTIO_TEST_CHECK(recv_ev(&id, &ev));
    HS_VIRTIO_TEST_CHECK(id == 0 && ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD);
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 0 && g_dev.ports[1].added == 0);
    uint32_t used = hs_console_used_idx(&g_dev, 2);
    hs_console_publish(NULL, &g_dev, 2, 0, HS_CONSOLE_TEST_CTRL_RX_ADDR, 128, true, 0, 0);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 2) == used);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].added == 0);
    /* 移除后重插：ADD1 正常发送 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_add_event(&g_dev, 1, true, "p1b", 3));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].exists == 1 && g_dev.ports[1].added == 0);
    HS_VIRTIO_TEST_CHECK(recv_ev(&id, &ev));
    HS_VIRTIO_TEST_CHECK(id == 1 && ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].added == 1 && g_dev.ports[1].add_pending == 0);
    /* 已 added 移除排队 REMOVE(未发送)，发送前重插：保持 added 不重复 ADD，先发 REMOVE 后补 ADD */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_remove_event(&g_dev, 1));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].exists == 0 && g_dev.ports[1].added == 1 &&
            g_dev.ports[1].remove_pending == 1 && g_dev.events_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_add_event(&g_dev, 1, false, "p1c", 3));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].exists == 1 && g_dev.ports[1].added == 1 &&
            g_dev.ports[1].remove_pending == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 1);
    HS_VIRTIO_TEST_CHECK(recv_ev(&id, &ev));
    HS_VIRTIO_TEST_CHECK(id == 1 && ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_REMOVE);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].added == 0 && g_dev.ports[1].remove_pending == 0 &&
            g_dev.ports[1].exists == 1);
    /* 后续 loop 补发新 ADD；需缓冲继续接收 */
    HS_VIRTIO_TEST_CHECK(recv_ev(&id, &ev));
    HS_VIRTIO_TEST_CHECK(id == 1 && ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].exists == 1 && g_dev.ports[1].added == 1 &&
            g_dev.events_count == 0);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
