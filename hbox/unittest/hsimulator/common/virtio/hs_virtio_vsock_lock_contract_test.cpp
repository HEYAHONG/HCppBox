#include "hs_virtio_vsock_test_common.h"
static hs_common_virtio_vsock_t g_dev; static hs_vt_env_t g_env;
static hs_vsock_test_mock_t g_mock; static hs_common_virtio_vsock_backend_t g_backend;
static hs_virtio_test_lock_t *g_lock = NULL;
static uint32_t g_cb_calls = 0; static bool g_cb_bad_depth = false;
static void cb_enter(void)
{
    g_cb_calls++;
    if(g_lock == NULL || g_lock->depth != 1u) g_cb_bad_depth = true;
}
static hs_common_virtio_vsock_res_t lock_req(hs_common_virtio_vsock_t *dev,
        const hs_common_virtio_vsock_connect_req_t *req, uint64_t token, void *ctx,
        uint32_t *bid)
{
    cb_enter(); return hs_vsock_mock_request_connect(dev, req, token, ctx, bid);
}
static hs_common_virtio_vsock_res_t lock_tx(hs_common_virtio_vsock_t *dev, uint32_t bid, const uint8_t *d,
        size_t len, uint32_t flags, uint64_t token, void *ctx, size_t *consumed)
{
    cb_enter(); return hs_vsock_mock_tx_data(dev, bid, d, len, flags, token, ctx, consumed);
}
static void lock_cancel(hs_common_virtio_vsock_t *dev, uint64_t token, void *ctx)
{
    cb_enter(); hs_vsock_mock_cancel(dev, token, ctx);
}
static bool lock_poll(hs_common_virtio_vsock_t *dev, hs_common_virtio_vsock_completion_t *out)
{
    cb_enter(); return hs_vsock_mock_poll_completion(dev, out);
}
static void lock_connected(hs_common_virtio_vsock_t *dev, uint32_t bid)
{
    cb_enter(); hs_vsock_mock_connected(dev, bid);
}
static void lock_shutdown(hs_common_virtio_vsock_t *dev, uint32_t bid, uint32_t flags)
{
    cb_enter(); hs_vsock_mock_shutdown(dev, bid, flags);
}
static void lock_peer_rst(hs_common_virtio_vsock_t *dev, uint32_t bid)
{
    cb_enter(); hs_vsock_mock_peer_rst(dev, bid);
}
static void lock_credit(hs_common_virtio_vsock_t *dev, uint32_t bid, uint32_t alloc, uint32_t fwd)
{
    cb_enter(); hs_vsock_mock_credit_changed(dev, bid, alloc, fwd);
}
static void lock_closed(hs_common_virtio_vsock_t *dev, uint32_t bid)
{
    cb_enter(); hs_vsock_mock_closed(dev, bid);
}
static int lock_rx_poll(hs_common_virtio_vsock_t *dev, uint32_t bid, const uint8_t **data, size_t *len, uint32_t *flags)
{
    cb_enter(); return hs_vsock_mock_rx_poll(dev, bid, data, len, flags);
}
static void lock_rx_consume(hs_common_virtio_vsock_t *dev, uint32_t bid, size_t consumed)
{
    cb_enter(); hs_vsock_mock_rx_consume(dev, bid, consumed);
}
static uint64_t lock_time(hs_common_virtio_vsock_t *dev)
{
    cb_enter(); return hs_vsock_mock_time(dev);
}
static void lock_qreset(hs_common_virtio_vsock_t *dev, uint16_t q)
{
    cb_enter(); hs_vsock_mock_queue_reset(dev, q);
}
static void lock_stop(hs_common_virtio_vsock_t *dev)
{
    cb_enter(); hs_vsock_mock_stop(dev);
}
static void lock_reset(hs_common_virtio_vsock_t *dev)
{
    cb_enter(); hs_vsock_mock_reset(dev);
}
static bool run(void)
{
    g_lock = &g_env.lock;
    g_cb_calls = 0; g_cb_bad_depth = false;
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x7, 0x3, 3, 0);
    g_backend.request_connect = lock_req;
    g_backend.tx_data = lock_tx;
    g_backend.cancel = lock_cancel;
    g_backend.poll_completion = lock_poll;
    g_backend.connected = lock_connected;
    g_backend.shutdown = lock_shutdown;
    g_backend.peer_rst = lock_peer_rst;
    g_backend.credit_changed = lock_credit;
    g_backend.closed = lock_closed;
    g_backend.rx_poll = lock_rx_poll;
    g_backend.rx_consume = lock_rx_consume;
    g_backend.time_us = lock_time;
    g_backend.queue_reset = lock_qreset;
    g_backend.stop = lock_stop;
    g_backend.reset = lock_reset;
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_STREAM,
            HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET, HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM,
            HS_COMMON_VIRTIO_F_RING_RESET, HS_COMMON_VIRTIO_F_SUSPEND}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    uint32_t bid = g_dev.conns[0].backend_id;
    /* tx_data 回调锁内 */
    const uint8_t d4[4] = {1,2,3,4};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 4, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 256, 0, d4);
    /* rx_poll/rx_consume 回调锁内 */
    const uint8_t hr[4] = {9,8,7,6};
    hs_vsock_mock_add_rx(&g_mock, bid, hr, 4, 0);
    hs_vsock_publish_rx_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    /* PENDING tx_data -> poll_completion/cancel 锁内 */
    g_mock.tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 4, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 256, 0, d4);
    uint64_t tok = g_mock.tx_token; void *ctx = g_mock.tx_ctx;
    HS_VIRTIO_TEST_CHECK(tok != 0);
    hs_vt_mmio_write(&g_dev.mmio, 0x030u, 1u);
    hs_vt_mmio_write(&g_dev.mmio, 0x0c0u, 1u); /* queue_reset + cancel 锁内 */
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1 && g_mock.last_cancel_token == tok &&
            g_mock.last_cancel_ctx == ctx);
    /* 重设 tx 队列用于后续事件；shutdown_event/reset_event 触发后端通知 */
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    hs_virtio_test_mem_store_u16(&g_env.mem, hs_vt_q_base(1,1)+2, 0);
    /* guest SHUTDOWN 通知后端 shutdown */
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 0, 1, HS_COMMON_VIRTIO_VSOCK_OP_SHUTDOWN,
            1, 0, 0, NULL);
    HS_VIRTIO_TEST_CHECK(g_mock.shutdown_calls == 1);
    /* public event API 自锁/解锁/IRQ flush（配置改变通知） */
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    g_env.irq.calls = 0;
    g_env.irq.irq_in_lock = 0;
    uint32_t locks = g_env.lock.lock_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_cid_set(&g_dev, 5));
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls > locks);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == g_env.lock.unlock_calls);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_errors == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.irq_in_lock == 0);
    HS_VIRTIO_TEST_CHECK(g_env.irq.calls > 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) != 0);
    /* 其余公共事件 API 均保持锁契约 */
    hs_common_virtio_vsock_rx_event(&g_dev, bid);
    hs_common_virtio_vsock_tx_writable(&g_dev, bid);
    hs_common_virtio_vsock_credit_update_event(&g_dev, bid);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_shutdown_event(&g_dev, bid, 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_reset_event(&g_dev, bid));
    uint32_t hbid = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 300, 1, &hbid));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_transport_reset_event(&g_dev, 6));
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == g_env.lock.unlock_calls);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_errors == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.irq_in_lock == 0);
    /* 后端回调均在设备锁深度1内执行且未见嵌套 */
    HS_VIRTIO_TEST_CHECK(g_cb_calls > 0 && !g_cb_bad_depth);
    /* deinit 调用 stop 并保持无嵌套锁/解锁平衡 */
    hs_common_virtio_vsock_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.stop_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 0 && g_env.lock.nested_lock_errors == 0 &&
            g_env.lock.unlock_errors == 0);
    return true;
}
int main(void){ return run()?0:1; }
