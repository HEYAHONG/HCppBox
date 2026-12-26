#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static uint8_t status_base(void)
{
    return HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER |
           HS_COMMON_VIRTIO_STATUS_FEATURES_OK | HS_COMMON_VIRTIO_STATUS_DRIVER_OK;
}
static bool recv_add(void)
{
    uint32_t id, ev, val, plen; uint8_t pay[128];
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 8);
    HS_VIRTIO_TEST_CHECK(ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD);
    return true;
}
static bool init_dev(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            (1u<<HS_COMMON_VIRTIO_CONSOLE_F_SIZE)|(1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT),
            2, 80, 24);
    hs_console_test_config_port(&g_mock, 0, true, true, false, "ttyS0", 5);
    hs_console_test_config_port(&g_mock, 1, true, false, false, "p1", 2);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {
            HS_COMMON_VIRTIO_CONSOLE_F_SIZE, HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT,
            HS_COMMON_VIRTIO_F_SUSPEND}) == HS_COMMON_VIRTIO_OK);
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 0, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 1, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(recv_add());
    HS_VIRTIO_TEST_CHECK(recv_add());
    /* 阻塞 TX + held RX + held CTRL RX */
    g_mock.tx_return_mode = 1;
    uint8_t payload[8] = {1,2,3,4,5,6,7,8};
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10000, payload, 8);
    hs_console_publish(NULL, &g_dev, 1, 0, 0x10000, 8, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    uint64_t token = g_mock.last_token; void* ctx = g_mock.last_ctx;
    hs_console_publish(NULL, &g_dev, 0, 0, 0x11000, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    hs_console_publish(NULL, &g_dev, 2, 0, 0x12000, 128, true, 0, 0);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.suspend_ready(&g_dev, &g_dev.base, true) == HS_COMMON_VIRTIO_SUSPEND_PENDING);
    uint32_t used_rx_before = hs_console_used_idx(&g_dev, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_cancel_calls == 1 && g_mock.last_cancel_token == token &&
            g_mock.last_cancel_ctx == ctx);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 0) == used_rx_before + 1u);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 2) == 3);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 2) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    /* 挂起期间事件缓存：不改可见配置/端口状态/不回调后端/不递增 generation */
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 3u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_resize_event(&g_dev, 0, 120, 60));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_open_event(&g_dev, 1, true));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_remove_event(&g_dev, 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_input_event(&g_dev, 0));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_writable(&g_dev, 0));
    HS_VIRTIO_TEST_CHECK(g_dev.cols == 80 && g_dev.rows == 24);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].exists == 1 && g_dev.ports[1].host_open == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].rx_pending == 0 && g_dev.ports[0].tx_writable == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.port_removed_calls == 0 && g_dev.events_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].pend_resize && g_dev.ports[1].pend_remove &&
            g_dev.ports[1].pend_open && g_dev.ports[0].pend_input && g_dev.ports[0].pend_writable);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    /* 恢复并活跃 loop 应用缓存 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base, status_base()) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.cols == 120 && g_dev.rows == 60);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) != 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].exists == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.port_removed_calls == 1 && g_mock.last_removed_port == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].rx_pending == 1 && g_dev.ports[0].tx_writable == 0);
    HS_VIRTIO_TEST_CHECK(!g_dev.ports[0].pend_resize && !g_dev.ports[1].pend_remove &&
            !g_dev.ports[1].pend_open && !g_dev.ports[0].pend_input && !g_dev.ports[0].pend_writable);
    uint32_t id, ev, val, plen; uint8_t pay[128];
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 8);
    HS_VIRTIO_TEST_CHECK(id == 1 && ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_REMOVE);
    hs_common_virtio_console_deinit(&g_dev);

    /* suspend 失败 core 顺序 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    g_dev.suspend_failed = 1;
    uint32_t g1 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 3u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspend_pending(&g_dev.base));
    uint8_t st = hs_common_virtio_device_status_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK((st & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    HS_VIRTIO_TEST_CHECK((st & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) != 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == g1 + 1u);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) != 0);
    hs_common_virtio_console_deinit(&g_dev);
    /* resume 失败 core 顺序 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    g_dev.suspend_failed = 1;
    uint32_t g2 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 3u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base, status_base()) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_resume_pending(&g_dev.base));
    st = hs_common_virtio_device_status_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK((st & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    HS_VIRTIO_TEST_CHECK((st & HS_COMMON_VIRTIO_STATUS_SUSPEND) != 0);
    HS_VIRTIO_TEST_CHECK((st & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == g2);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
