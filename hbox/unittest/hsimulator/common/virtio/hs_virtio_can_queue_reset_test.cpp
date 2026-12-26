#include "hs_virtio_can_test_common.h"

static hs_common_virtio_can_t g_dev;
static hs_vt_env_t g_env;
static hs_can_test_mock_t g_mock;
static hs_common_virtio_can_backend_t g_backend;
static uint16_t g_tx_idx, g_ctrl_idx;

static void send_tx(uint64_t in_addr)
{
    hs_can_store_tx_head(&g_env.mem, 0x10000, 2, 0, 0, 0x123);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10100, 1);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10101, 2);
    hs_can_make_tx_chain(&g_env.mem, (uint16_t)(g_tx_idx % 4u),
            (uint16_t)(g_tx_idx + 1u), 0x10000, 2, 0x10100, in_addr, 1);
    hs_vt_notify(&g_dev.base, 0);
    g_tx_idx++;
}

static void send_ctrl(uint16_t type, uint64_t in_addr)
{
    hs_can_make_ctrl_chain(&g_env.mem, (uint16_t)(g_ctrl_idx % 4u),
            (uint16_t)(g_ctrl_idx + 1u), type, 0x12000, in_addr, 2, 1);
    hs_vt_notify(&g_dev.base, 2);
    g_ctrl_idx++;
}

static bool run(void)
{
    g_tx_idx = 0;
    g_ctrl_idx = 0;
    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            true, false, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 4) != NULL);
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_START, 0x12280);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);

    /* queue_reset(0) 取消 Tx 槽/token，调用 cancel；不改控制器/status/其他队列 */
    g_mock.tx_result = HS_CAN_MOCK_PENDING;
    send_tx(0x10200);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t token_tx = g_mock.last_tx_token;
    void *ctx_tx = g_mock.last_tx_ctx;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_count == 0 && g_dev.tx_wait == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    HS_VIRTIO_TEST_CHECK(g_dev.status_busoff == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    hs_common_virtio_can_tx_complete(&g_dev, ctx_tx, token_tx, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    /* 重新配置并正常收发 */
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_AVAIL + 2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_USED + 2, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    g_tx_idx = 0;
    g_mock.tx_result = HS_CAN_MOCK_OK;
    send_tx(0x10210);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10210) == 0);

    /* queue_reset(1) 清 Rx 槽与 rx_pending，不改状态 */
    hs_common_virtio_can_frame_t frame;
    memset(&frame, 0, sizeof(frame));
    frame.length = 4;
    g_mock.rx_frames[0] = frame;
    g_mock.rx_lens[0] = 4;
    g_mock.rx_datas[0][0] = 0x11;
    g_mock.rx_count = 1;
    g_mock.rx_index = 0;
    hs_can_make_rx_buf(&g_env.mem, 0, 1, 0x11000, 16);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_pending_valid == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 0) == 0);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 1);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_pending_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 1);

    /* queue_reset(2) 取消 Control wait；STOPPING->STARTED，保留 pending Tx */
    g_mock.tx_result = HS_CAN_MOCK_PENDING;
    send_tx(0x10220);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t token2 = g_mock.last_tx_token;
    void *ctx2 = g_mock.last_tx_ctx;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    g_mock.stop_result = HS_CAN_MOCK_PENDING;
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_STOP, 0x12200);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPING);
    uint64_t token_ctl = g_mock.last_stop_token;
    void *ctx_ctl = g_mock.last_stop_ctx;
    uint32_t cancel_before = g_mock.cancel_calls;
    uint16_t ctrl_used = hs_vt_q_used_idx(&g_env.mem, 2);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 2);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancel_before + 1);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_wait == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.control_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_status_busoff_clear == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == ctrl_used);
    /* 旧 Control complete 忽略，Tx 未被取消 */
    hs_common_virtio_can_control_complete(&g_dev, ctx_ctl, token_ctl, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    hs_common_virtio_can_tx_complete(&g_dev, ctx2, token2, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10220) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancel_before + 1);

    /* 重新配置 Control 队列后继续 */
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q2_AVAIL + 2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q2_USED + 2, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 4) != NULL);
    g_ctrl_idx = 0;
    /* STARTING->STOPPED 稳定化 */
    g_mock.stop_result = HS_CAN_MOCK_OK;
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_STOP, 0x12210);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED);
    g_mock.start_result = HS_CAN_MOCK_PENDING;
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_START, 0x12220);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTING);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 2);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_wait == 0);

    hs_common_virtio_device_lock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset((void *)&g_dev, 3) ==
            HS_COMMON_VIRTIO_ERR_QUEUE);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    hs_common_virtio_can_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
