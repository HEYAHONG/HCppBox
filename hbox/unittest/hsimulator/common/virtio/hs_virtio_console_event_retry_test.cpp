#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static bool recv_ev(uint32_t *id, uint32_t *ev)
{
    uint32_t val = 0, plen = 0; uint8_t pay[128];
    return hs_console_ctrl_recv(&g_dev, 128, id, ev, &val, pay, &plen, false) != 0;
}
static bool init_dev(uint32_t max_ports)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            1u << HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT, max_ports, 80, 24);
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
    /* 队列满时 PORT_READY(1) 派生 CONSOLE_PORT/PORT_NAME 必须保留并在后续 loop 补发 */
    HS_VIRTIO_TEST_CHECK(init_dev(16));
    for(uint32_t p = 0; p < 16; p++)
        hs_console_test_config_port(&g_mock, p, true, true, false, "p", 1);
    hs_common_virtio_console_deinit(&g_dev);
    /* 重新 init 以使 config ports 生效 */
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev,
            {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, false) == 0);
    for(uint32_t p = 0; p < 16; p++)
    {
        uint32_t id = 99, ev = 99;
        HS_VIRTIO_TEST_CHECK(recv_ev(&id, &ev));
        HS_VIRTIO_TEST_CHECK(id == p && ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD);
    }
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 0);
    /* 12 PORT_READY => 24 事件；12 PORT_OPEN + 4 RESIZE => 满 40 */
    for(uint32_t p = 0; p < 12; p++)
    {
        HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, p,
                HS_COMMON_VIRTIO_CONSOLE_PORT_READY, 1, false) == 0);
    }
    for(uint32_t p = 0; p < 12; p++)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_open_event(&g_dev, p, true));
    }
    for(uint32_t p = 0; p < 4; p++)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_resize_event(&g_dev, p, 90, 25));
    }
    HS_VIRTIO_TEST_CHECK(g_dev.events_count ==
            HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN);
    /* 队列满：port12/13 PORT_READY 派生事件不能丢，仅置 guest_ready 待 loop 重试 */
    for(uint32_t p = 12; p < 14; p++)
    {
        HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, p,
                HS_COMMON_VIRTIO_CONSOLE_PORT_READY, 1, false) == 0);
        HS_VIRTIO_TEST_CHECK(g_dev.ports[p].guest_ready == 1);
        HS_VIRTIO_TEST_CHECK(g_dev.ports[p].console_sent == 0 &&
                g_dev.ports[p].name_sent == 0);
    }
    HS_VIRTIO_TEST_CHECK(g_dev.events_count ==
            HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN);
    bool seen_console[2] = {false, false};
    bool seen_name[2] = {false, false};
    uint32_t total = 0;
    while(g_dev.events_count > 0 && total < 100)
    {
        uint32_t id = 999, ev = 999;
        HS_VIRTIO_TEST_CHECK(recv_ev(&id, &ev));
        total++;
        if(id == 12 || id == 13)
        {
            uint32_t k = id - 12u;
            if(ev == HS_COMMON_VIRTIO_CONSOLE_CONSOLE_PORT) seen_console[k] = true;
            if(ev == HS_COMMON_VIRTIO_CONSOLE_PORT_NAME) seen_name[k] = true;
        }
    }
    HS_VIRTIO_TEST_CHECK(total == 44);
    HS_VIRTIO_TEST_CHECK(seen_console[0] && seen_console[1] &&
            seen_name[0] && seen_name[1]);
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[12].console_sent == 1 &&
            g_dev.ports[12].name_sent == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[13].console_sent == 1 &&
            g_dev.ports[13].name_sent == 1);
    hs_common_virtio_console_deinit(&g_dev);

    /* DEVICE_READY 队列满时 ADD 不丢，后续 loop 补发 */
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            1u << HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT, 16, 80, 24);
    for(uint32_t p = 0; p < 15; p++)
        hs_console_test_config_port(&g_mock, p, true, true, false, "p", 1);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev,
            {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, false) == 0);
    for(uint32_t p = 0; p < 15; p++)
    {
        uint32_t id = 99, ev = 99;
        HS_VIRTIO_TEST_CHECK(recv_ev(&id, &ev));
        HS_VIRTIO_TEST_CHECK(id == p && ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD);
    }
    for(uint32_t p = 0; p < 15; p++)
    {
        HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, p,
                HS_COMMON_VIRTIO_CONSOLE_PORT_READY, 1, false) == 0);
    }
    for(uint32_t p = 0; p < 10; p++)
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_open_event(&g_dev, p, true));
    HS_VIRTIO_TEST_CHECK(g_dev.events_count ==
            HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN);
    /* 驱动暂报 DEVICE_READY(0)，热插 port15 入 exists 但无 ADD；再报 READY(1) 时队列满 */
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 0, false) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.driver_device_ready == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_add_event(&g_dev, 15, true, "p15", 3));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[15].exists == 1 && g_dev.ports[15].added == 0 &&
            g_dev.ports[15].add_pending == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.events_count ==
            HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN);
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[15].exists == 1 && g_dev.ports[15].added == 0 &&
            g_dev.ports[15].add_pending == 0 &&
            g_dev.events_count == HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN);
    bool seen_add15 = false;
    total = 0;
    while(g_dev.events_count > 0 && total < 100)
    {
        uint32_t id = 999, ev = 999;
        HS_VIRTIO_TEST_CHECK(recv_ev(&id, &ev));
        total++;
        if(id == 15 && ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD)
            seen_add15 = true;
    }
    HS_VIRTIO_TEST_CHECK(seen_add15);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[15].added == 1 &&
            g_dev.ports[15].add_pending == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 0);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
