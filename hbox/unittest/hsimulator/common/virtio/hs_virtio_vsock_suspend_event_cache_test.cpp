#include "hs_virtio_vsock_test_common.h"
static hs_common_virtio_vsock_t g_dev; static hs_vt_env_t g_env;
static hs_vsock_test_mock_t g_mock; static hs_common_virtio_vsock_backend_t g_backend;
static uint8_t status_base(void)
{
    return HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER |
           HS_COMMON_VIRTIO_STATUS_FEATURES_OK | HS_COMMON_VIRTIO_STATUS_DRIVER_OK;
}
static bool init_dev(void)
{
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x7, 0x3, 3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_STREAM,
            HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET, HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM,
            HS_COMMON_VIRTIO_F_SUSPEND}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 2, 4));
    return true;
}
static bool enter_suspend(void)
{
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    return true;
}
static bool resume_active(void)
{
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base()) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    return true;
}
static bool run(void)
{
    /* 挂起期间全部事件 API 缓存；不改可见状态/不回调/不 bump；host_connect false */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    uint32_t bid = g_dev.conns[0].backend_id;
    HS_VIRTIO_TEST_CHECK(enter_suspend());
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint32_t cid = g_dev.guest_cid;
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    g_env.irq.calls = 0;
    uint32_t ctrl = g_dev.ctrl_count;
    uint32_t resets = g_mock.reset_calls;
    uint32_t shutdowns = g_mock.shutdown_calls;
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_vsock_host_connect(&g_dev, 2, 111, 222, 1, NULL));
    hs_common_virtio_vsock_rx_event(&g_dev, bid);
    hs_common_virtio_vsock_tx_writable(&g_dev, bid);
    hs_common_virtio_vsock_credit_update_event(&g_dev, bid);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_shutdown_event(&g_dev, bid, 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_reset_event(&g_dev, bid));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_cid_set(&g_dev, 12));
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == cid);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_cid_set_valid == 1 && g_dev.pending_cid_set_value == 12);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].rx_pending == 0 && g_dev.conns[0].tx_writable == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].credit_update_pending == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_shutdown_flags == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].pend_rx_event && g_dev.conns[0].pend_tx_writable_event);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].pend_credit_update && g_dev.conns[0].pend_shutdown_valid &&
            g_dev.conns[0].pend_reset_valid);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].pend_shutdown_flags == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == ctrl);
    HS_VIRTIO_TEST_CHECK(g_mock.shutdown_calls == shutdowns);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 0 && g_mock.closed_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls == resets);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    HS_VIRTIO_TEST_CHECK(g_env.irq.calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == cid);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_cid_set_valid == 1);
    /* 恢复后活跃 loop 按序应用：先 cid_set/config_changed 一次，再连接事件 */
    HS_VIRTIO_TEST_CHECK(resume_active());
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == 12 && !g_dev.pending_cid_set_valid);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) != 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].rx_pending == 1 && g_dev.conns[0].tx_writable == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].credit_update_pending == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_shutdown_flags == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED);
    HS_VIRTIO_TEST_CHECK(!g_dev.conns[0].pend_rx_event && !g_dev.conns[0].pend_tx_writable_event &&
            !g_dev.conns[0].pend_credit_update && !g_dev.conns[0].pend_shutdown_valid &&
            !g_dev.conns[0].pend_reset_valid);
    HS_VIRTIO_TEST_CHECK(g_mock.shutdown_calls == shutdowns);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 1 && g_mock.closed_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 2); /* SHUTDOWN + RST */
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 挂起期间 transport_reset 缓存，恢复后应用 cleanup/config_changed 一次并发送事件 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    HS_VIRTIO_TEST_CHECK(enter_suspend());
    gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    resets = g_mock.reset_calls;
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    g_env.irq.calls = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_transport_reset_event(&g_dev, 11));
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == 3 && g_dev.pending_transport_reset_valid == 1 &&
            g_dev.pending_transport_reset_cid == 11);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls == resets);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(g_env.irq.calls == 0);
    HS_VIRTIO_TEST_CHECK(resume_active());
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == 11 && g_dev.transport_reset_pending == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls == resets + 1u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) != 0);
    hs_vsock_publish_event_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 2) == 1 &&
            hs_vsock_last_used_len(&g_dev, 2) == 4);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* reset 清挂起事件缓存/保留 cid */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(enter_suspend());
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_cid_set(&g_dev, 12));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_transport_reset_event(&g_dev, 13));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == 3);
    HS_VIRTIO_TEST_CHECK(!g_dev.pending_cid_set_valid && !g_dev.pending_transport_reset_valid);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_cid_set_value == 0 &&
            g_dev.pending_transport_reset_cid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.transport_reset_pending == 0);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* suspend FAILED core 顺序 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    g_dev.suspend_failed = 1;
    uint32_t g1 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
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
    hs_common_virtio_vsock_deinit(&g_dev);

    /* resume FAILED core 顺序 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(enter_suspend());
    g_dev.suspend_failed = 1;
    uint32_t g2 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base()) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_resume_pending(&g_dev.base));
    uint8_t st2 = hs_common_virtio_device_status_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK((st2 & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    HS_VIRTIO_TEST_CHECK((st2 & HS_COMMON_VIRTIO_STATUS_SUSPEND) != 0);
    HS_VIRTIO_TEST_CHECK((st2 & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == g2);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
