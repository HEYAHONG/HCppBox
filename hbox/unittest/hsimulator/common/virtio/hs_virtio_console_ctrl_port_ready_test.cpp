#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static bool recv_add(uint32_t expect_id)
{
    uint32_t id=0, ev=0, val=0, plen=0; uint8_t pay[128];
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 8);
    HS_VIRTIO_TEST_CHECK(id == expect_id && ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD);
    return true;
}
static bool run(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT, 2, 80, 24);
    hs_console_test_config_port(&g_mock, 0, true, true, true, "ttyS0", 5);
    hs_console_test_config_port(&g_mock, 1, true, false, false, "p1", 2);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, false) == 0);
    uint32_t id=0, ev=0, val=0, plen=0; uint8_t pay[128];
    HS_VIRTIO_TEST_CHECK(recv_add(0));
    HS_VIRTIO_TEST_CHECK(recv_add(1));
    /* 未 added 的端口忽略 PORT_READY */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    /* 复位后重新协商，进行 port0 握手 */
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    hs_virtio_test_mem_store_u16(&g_env.mem, hs_vt_q_base(2,1)+2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, hs_vt_q_base(3,1)+2, 0);
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(recv_add(0));
    HS_VIRTIO_TEST_CHECK(recv_add(1));
    /* port1 尚未 added? 此处两次 ADD 后 port1 added=1；使用全新设备测试未 added 忽略 */
    hs_common_virtio_console_deinit(&g_dev);
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT, 2, 80, 24);
    hs_console_test_config_port(&g_mock, 0, true, true, true, "ttyS0", 5);
    hs_console_test_config_port(&g_mock, 1, true, false, false, "p1", 2);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 1,
            HS_COMMON_VIRTIO_CONSOLE_PORT_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 0 && g_dev.ports[1].guest_ready == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.port_ready_calls == 0);
    /* 进行 port0 握手 */
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(recv_add(0));
    HS_VIRTIO_TEST_CHECK(recv_add(1));
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_PORT_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].guest_ready == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.port_ready_calls == 1 && g_mock.last_ready_port == 0);
    /* CONSOLE_PORT(value=0) */
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 8);
    HS_VIRTIO_TEST_CHECK(id == 0 && ev == HS_COMMON_VIRTIO_CONSOLE_CONSOLE_PORT && val == 0);
    /* PORT_NAME */
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 13);
    HS_VIRTIO_TEST_CHECK(ev == HS_COMMON_VIRTIO_CONSOLE_PORT_NAME && plen == 5 && memcmp(pay, "ttyS0", 5) == 0);
    /* host_open=1 => PORT_OPEN(1) */
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 8);
    HS_VIRTIO_TEST_CHECK(id == 0 && ev == HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN && val == 1);
    /* 重复 PORT_READY 不重复产生事件 */
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_PORT_READY, 1, false) == 0);
    uint32_t used = hs_console_used_idx(&g_dev, 2);
    hs_console_publish(NULL, &g_dev, 2, 0, 0x12200, 128, true, 0, 0);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 2) == used);
    /* value=0 清 guest_ready */
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_PORT_READY, 0, false) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].guest_ready == 0);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
