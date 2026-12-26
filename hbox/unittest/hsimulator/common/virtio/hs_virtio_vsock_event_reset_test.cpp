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
            HS_COMMON_VIRTIO_F_SUSPEND, HS_COMMON_VIRTIO_F_RING_RESET}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 2, 4));
    return true;
}
static bool run(void)
{
    uint8_t idbuf[4];
    /* event 投递 {le32 0}/used4；transport_reset 校验 cid/清连接取消 token/发事件 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    uint32_t bid = g_dev.conns[0].backend_id;
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_vsock_publish_event_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_dev.event_count == 1 && hs_vsock_used_idx(&g_dev, 2) == 0);
    /* 连接上有 PENDING tx token 要以 cancel 清理 */
    g_mock.tx_mode = HS_COMMON_VIRTIO_VSOCK_RES_PENDING;
    const uint8_t d4[4] = {1,2,3,4};
    hs_vsock_publish_tx_packet(&g_dev, 3, 2, 200, 100, 4, 1, HS_COMMON_VIRTIO_VSOCK_OP_RW,
            0, 256, 0, d4);
    uint64_t tok = g_mock.tx_token; void *ctx = g_mock.tx_ctx;
    HS_VIRTIO_TEST_CHECK(tok != 0 && ctx != NULL);
    /* 非法 cid 拒绝且状态保持 */
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_vsock_transport_reset_event(&g_dev, 0));
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_ESTABLISHED);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_transport_reset_event(&g_dev, 5));
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == 5);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_FREE);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1 && g_mock.last_cancel_token == tok &&
            g_mock.last_cancel_ctx == ctx);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls >= 1);
    HS_VIRTIO_TEST_CHECK(g_dev.transport_reset_pending == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.transport_reset_pending == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 2) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 2) == 4);
    hs_virtio_test_mem_load_bytes(&g_env.mem, HS_VSOCK_TEST_EVENT_ADDR, idbuf, 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(idbuf, false) == 0);
    /* 再次发送新事件 */
    hs_vsock_publish(&g_dev, 2, 1, HS_VSOCK_TEST_EVENT_ADDR + 64u, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_transport_reset_event(&g_dev, 5)); /* 重复合并 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_transport_reset_event(&g_dev, 5));
    HS_VIRTIO_TEST_CHECK(g_dev.transport_reset_pending == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.event_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 2) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 2) == 4);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* event 容量<4 跳过 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    hs_vsock_publish(&g_dev, 2, 0, HS_VSOCK_TEST_EVENT_ADDR, 3, true, 0, 0);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(g_dev.event_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 2) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vsock_last_used_len(&g_dev, 2) == 0);
    /* event queue_reset 清 held/pending 不补发旧事件 */
    hs_vsock_publish(&g_dev, 2, 1, HS_VSOCK_TEST_EVENT_ADDR, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(g_dev.event_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_transport_reset_event(&g_dev, 6));
    HS_VIRTIO_TEST_CHECK(g_dev.transport_reset_pending == 1);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 2);
    HS_VIRTIO_TEST_CHECK(g_dev.event_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.transport_reset_pending == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_transport_reset_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_queue_reset == 2);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 2) == 1); /* 未写旧事件 */
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 2) == 1);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 挂起期间 transport reset 缓存，恢复后应用并发事件 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    uint32_t sg = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint32_t resets = g_mock.reset_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_transport_reset_event(&g_dev, 8));
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_transport_reset_valid == 1 &&
            g_dev.pending_transport_reset_cid == 8);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls == resets);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == sg);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base, status_base()) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.guest_cid == 8);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_transport_reset_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.transport_reset_pending == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls == resets + 1u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == sg + 1u);
    hs_vsock_publish_event_buf(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_used_idx(&g_dev, 2) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == sg + 1u);
    hs_virtio_test_mem_load_bytes(&g_env.mem, HS_VSOCK_TEST_EVENT_ADDR, idbuf, 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(idbuf, false) == 0);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
