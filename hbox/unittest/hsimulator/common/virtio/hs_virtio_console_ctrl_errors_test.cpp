#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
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
    uint8_t shortb[3] = {0,0,1};
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10000, shortb, 3);
    uint32_t slot, next, uslot;
    hs_console_q_slot_next(&g_dev, 3, &slot, &next, &uslot);
    hs_vt_split_desc(&g_env.mem, hs_vt_q_base(3,0), 0, 0x10000, 3, 0, 0);
    hs_vt_split_publish(&g_env.mem, hs_vt_q_base(3,1), hs_vt_q_base(3,2), slot, 0, (uint16_t)next);
    hs_vt_notify(&g_dev.base, 3);
    HS_VIRTIO_TEST_CHECK(g_dev.driver_device_ready == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, hs_vt_q_base(3,2), uslot) == 0);
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_PORT_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].guest_ready == 0);
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.port_open_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 9,
            HS_COMMON_VIRTIO_CONSOLE_PORT_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.port_ready_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, false) == 0);
    uint32_t id, ev, val, plen; uint8_t pay[128];
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 8);
    HS_VIRTIO_TEST_CHECK(id == 0 && ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD);
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_PORT_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 8);
    HS_VIRTIO_TEST_CHECK(ev == HS_COMMON_VIRTIO_CONSOLE_CONSOLE_PORT);
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 1);
    uint64_t addr = 0x12000;
    hs_console_publish(NULL, &g_dev, 2, 0, addr, 8, true, 0, 0);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 2) == 3);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 2) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 16, &id, &ev, &val, pay, &plen, false) == 13);
    HS_VIRTIO_TEST_CHECK(ev == HS_COMMON_VIRTIO_CONSOLE_PORT_NAME && plen == 5);
    HS_VIRTIO_TEST_CHECK(memcmp(pay, "ttyS0", 5) == 0);
    g_dev.events_count = HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN;
    g_dev.events_head = 0;
    memset(g_dev.events, 0, sizeof(g_dev.events));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_console_port_open_event(&g_dev, 0, true));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].host_open == 0);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_console_resize_event(&g_dev, 0, 111, 22));
    HS_VIRTIO_TEST_CHECK(g_dev.cols == 80 && g_dev.rows == 24);
    g_dev.events_count = 0;
    hs_common_virtio_console_deinit(&g_dev);
    hs_console_test_backend_prepare(&g_mock, &g_backend, 0, 2, 0, 0);
    hs_console_test_config_port(&g_mock, 1, true, false, false, "p1", 2);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_console_port_add_event(&g_dev, 2, true, "x", 1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_console_port_remove_event(&g_dev, 1));
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
