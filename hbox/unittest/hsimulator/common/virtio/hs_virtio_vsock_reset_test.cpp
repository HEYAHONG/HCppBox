#include "hs_virtio_vsock_test_common.h"
static hs_common_virtio_vsock_t g_dev; static hs_vt_env_t g_env;
static hs_vsock_test_mock_t g_mock; static hs_common_virtio_vsock_backend_t g_backend;
static bool init_dev(void)
{
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x7, 0x3, 3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_STREAM,
            HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET, HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM,
            HS_COMMON_VIRTIO_F_RING_RESET, HS_COMMON_VIRTIO_F_SUSPEND}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 2, 4));
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    uint32_t bid = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 300, 400, 1, &bid));
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 1);
    hs_vsock_publish(&g_dev, 0, 0, HS_VSOCK_TEST_RX_ADDR, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    hs_vsock_publish(&g_dev, 2, 0, HS_VSOCK_TEST_EVENT_ADDR, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 2);
    g_mock.tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    const uint8_t d4[4] = {1,2,3,4};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 4, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 256, 0, d4);
    uint64_t tok = g_mock.tx_token; void *ctx = g_mock.tx_ctx;
    HS_VIRTIO_TEST_CHECK(tok != 0 && ctx != NULL && g_dev.tx_count == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 1 && g_dev.event_count == 1);
    g_dev.transport_reset_pending = 1;
    g_dev.pending_cid_set_valid = 1;
    g_dev.pending_cid_set_value = 7;
    g_dev.pending_transport_reset_valid = 1;
    g_dev.pending_transport_reset_cid = 8;
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    /* device reset: 清全部状态/取消 token/保留 cid；仅 core bump generation */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == 3);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1 && g_mock.last_cancel_token == tok &&
            g_mock.last_cancel_ctx == ctx);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_count == 0 && g_dev.rx_count == 0 &&
            g_dev.event_count == 0 && g_dev.ctrl_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.transport_reset_pending == 0);
    HS_VIRTIO_TEST_CHECK(!g_dev.pending_cid_set_valid && !g_dev.pending_transport_reset_valid);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_cid_set_value == 0 &&
            g_dev.pending_transport_reset_cid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.drain_for_suspend == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == 0);
    /* reset 后未重新协商前动态规则为无特性隐含 STREAM */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_cid_set(&g_dev, 3)); /* no-op 值相同 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &bid));
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_HOST_CONNECTING);
    /* deinit 调 stop */
    hs_common_virtio_vsock_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.stop_calls == 1);
    /* reinit 成功（v3） */
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_3) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    HS_VIRTIO_TEST_CHECK(g_dev.base.queues[0].role == HS_COMMON_VIRTIO_VSOCK_ROLE_RX);
    hs_common_virtio_vsock_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.stop_calls == 2);
    /* init 失败清理：清理前不调用 stop */
    hs_common_virtio_vsock_backend_t bad;
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x7, 0x3, 3, 0);
    bad = g_backend;
    bad.params.guest_cid = 0;
    uint32_t stops_before = g_mock.stop_calls;
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &bad,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(g_mock.stop_calls == stops_before);
    return true;
}
int main(void){ return run()?0:1; }
