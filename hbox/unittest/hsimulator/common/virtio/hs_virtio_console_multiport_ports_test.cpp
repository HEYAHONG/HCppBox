#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static bool recv_add(uint32_t expect_id)
{
    uint32_t id, ev, val, plen; uint8_t pay[128];
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 8);
    HS_VIRTIO_TEST_CHECK(id == expect_id && ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD);
    return true;
}
static bool run(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT, 3, 80, 24);
    hs_console_test_config_port(&g_mock, 0, true, true, true, "ttyS0", 5);
    hs_console_test_config_port(&g_mock, 1, true, false, false, "vport1", 6);
    hs_console_test_config_port(&g_mock, 2, true, false, false, "p2", 2);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.max_nr_ports == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].name_len == 6 && memcmp(g_dev.ports[1].name, "vport1", 6) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[2].is_console == 0 && g_dev.ports[0].is_console == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 0, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 1, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 4, 4));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 4) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 5) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 6) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 7) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 8) == 0);
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(recv_add(0));
    HS_VIRTIO_TEST_CHECK(recv_add(1));
    HS_VIRTIO_TEST_CHECK(recv_add(2));
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].added && g_dev.ports[1].added && g_dev.ports[2].added);
    const uint8_t p0tx[3] = {'a','b','c'};
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10000, p0tx, 3);
    hs_console_publish(NULL, &g_dev, 1, 0, 0x10000, 3, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1 && g_mock.last_tx_port == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_captured_len == 3 && memcmp(g_mock.tx_captured, "abc", 3) == 0);
    const uint8_t r0[2] = {'r','0'};
    hs_console_add_rx(&g_mock, 0, r0, 2);
    hs_console_publish(NULL, &g_dev, 0, 0, 0x11000, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 0) == 2);
    uint8_t rd[8]; hs_virtio_test_mem_load_bytes(&g_env.mem, 0x11000, rd, 2);
    HS_VIRTIO_TEST_CHECK(memcmp(rd, r0, 2) == 0);
    const uint8_t r1[5] = {1,2,3,4,5};
    hs_console_add_rx(&g_mock, 1, r1, 5);
    hs_console_publish(NULL, &g_dev, 4, 0, 0x12000, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 4) == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 4) == 5);
    hs_virtio_test_mem_load_bytes(&g_env.mem, 0x12000, rd, 5);
    HS_VIRTIO_TEST_CHECK(memcmp(rd, r1, 5) == 0);
    hs_common_virtio_console_deinit(&g_dev);
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT, 1, 80, 24);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(recv_add(0));
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
