#include "hs_virtio_vsock_test_common.h"
static hs_common_virtio_vsock_t g_dev; static hs_vt_env_t g_env;
static hs_vsock_test_mock_t g_mock; static hs_common_virtio_vsock_backend_t g_backend;
static hs_common_virtio_error_t fake_reset_error(hs_common_virtio_device_t *dev, uint32_t q)
{
    (void)dev; (void)q;
    return HS_COMMON_VIRTIO_ERR_IO;
}
static bool init_dev(void)
{
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x7, 0x3, 3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_STREAM,
            HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET, HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM,
            HS_COMMON_VIRTIO_F_RING_RESET}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 2, 4));
    return true;
}
static bool run(void)
{
    /* 返回 error_t；无效 index 错误；core 错误路径 full reset+needs_reset */
    HS_VIRTIO_TEST_CHECK(init_dev());
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset(&g_dev.base, 3) == HS_COMMON_VIRTIO_ERR_QUEUE);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    hs_common_virtio_error_t (*orig_reset)(hs_common_virtio_device_t *, uint32_t) = g_dev.ops.queue_reset;
    g_dev.ops.queue_reset = fake_reset_error;
    hs_vt_mmio_write(&g_dev.mmio, 0x030u, 0u);
    hs_vt_mmio_write(&g_dev.mmio, 0x0c0u, 1u);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) != 0);
    g_dev.ops.queue_reset = orig_reset;
    hs_common_virtio_vsock_deinit(&g_dev);

    /* rx reset 清 rx_pool/保留 ctrl_out/连接，清 rx pending，不写 used/IRQ，后端回调 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    uint32_t bid = g_dev.conns[0].backend_id;
    hs_common_virtio_vsock_credit_update_event(&g_dev, bid);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 1);
    hs_vsock_publish(&g_dev, 0, 0, HS_VSOCK_TEST_RX_ADDR, 256, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 1);
    g_dev.conns[0].rx_pending = 1;
    g_dev.conns[0].pend_rx_event = 1;
    uint32_t used_rx = hs_vsock_used_idx(&g_dev, 0);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    hs_vt_mmio_write(&g_dev.mmio, 0x030u, 0u);
    hs_vt_mmio_write(&g_dev.mmio, 0x0c0u, 1u);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].rx_pending == 0 && g_dev.conns[0].pend_rx_event == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 0) == used_rx);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.queue_reset_calls == 1 && g_mock.last_queue_reset == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.base.queues[1].flags.ready != 0 && g_dev.base.queues[2].flags.ready != 0);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* tx reset 取消 tx_pool/token/ctx；保留连接/已接受计数；清 tx_writable；不写 used/IRQ；迟到完成忽略 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    bid = g_dev.conns[0].backend_id;
    g_mock.tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    const uint8_t d4[4] = {1,2,3,4};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 4, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 256, 0, d4);
    uint64_t tok = g_mock.tx_token; void *ctx = g_mock.tx_ctx;
    HS_VIRTIO_TEST_CHECK(tok != 0 && g_dev.tx_count == 1);
    g_dev.conns[0].tx_writable = 1;
    g_dev.conns[0].pend_tx_writable_event = 1;
    uint32_t used_tx = hs_vsock_used_idx(&g_dev, 1);
    uint32_t guest_tx = g_dev.conns[0].guest_tx_cnt;
    uint32_t dev_fwd = g_dev.conns[0].dev_fwd_cnt;
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    hs_vt_mmio_write(&g_dev.mmio, 0x030u, 1u);
    hs_vt_mmio_write(&g_dev.mmio, 0x0c0u, 1u);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1 && g_mock.last_cancel_token == tok &&
            g_mock.last_cancel_ctx == ctx);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].guest_tx_cnt == guest_tx);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == dev_fwd);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].tx_writable == 0 &&
            g_dev.conns[0].pend_tx_writable_event == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == used_tx);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_queue_reset == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.base.queues[0].flags.ready != 0 && g_dev.base.queues[2].flags.ready != 0);
    hs_vsock_mock_add_comp(&g_mock, tok, ctx, 2, 0, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 1) == used_tx);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].dev_fwd_cnt == dev_fwd);
    /* REQUEST_PENDING 连接在 tx reset 时释放 */
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    hs_virtio_test_mem_store_u16(&g_env.mem, hs_vt_q_base(1,1)+2, 0);
    g_mock.req_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 205, 105, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_REQUEST,
            0, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[1].state == HS_COMMON_VIRTIO_VSOCK_CONN_REQUEST_PENDING);
    hs_vt_mmio_write(&g_dev.mmio, 0x030u, 1u);
    hs_vt_mmio_write(&g_dev.mmio, 0x0c0u, 1u);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[1].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_count == 0);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* event reset 清 event 槽与 pending event cache，不写 used/IRQ，不影响其他队列 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    hs_vsock_publish(&g_dev, 2, 0, HS_VSOCK_TEST_EVENT_ADDR, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(g_dev.event_count == 1);
    g_dev.transport_reset_pending = 1;
    g_dev.pending_transport_reset_valid = 1;
    g_dev.pending_transport_reset_cid = 9;
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    hs_vt_mmio_write(&g_dev.mmio, 0x030u, 2u);
    hs_vt_mmio_write(&g_dev.mmio, 0x0c0u, 1u);
    HS_VIRTIO_TEST_CHECK(g_dev.event_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.transport_reset_pending == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_transport_reset_valid == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 2) == 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_queue_reset == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.base.queues[0].flags.ready != 0 && g_dev.base.queues[1].flags.ready != 0);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
