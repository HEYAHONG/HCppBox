#include "hs_virtio_can_test_common.h"

static hs_common_virtio_can_t g_dev;
static hs_vt_env_t g_env;
static hs_can_test_mock_t g_mock;
static hs_common_virtio_can_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            true, false, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 4) != NULL);
    hs_can_make_ctrl_chain(&g_env.mem, 0, 1, HS_COMMON_VIRTIO_CAN_CTRL_START,
            0x12000, 0x12100, 2, 1);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);

    /* 活动 Tx PENDING + Control STOP PENDING + busoff 缓存 */
    g_mock.tx_result = HS_CAN_MOCK_PENDING;
    hs_can_store_tx_head(&g_env.mem, 0x10000, 2, 0, 0, 0x55);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10100, 1);
    hs_can_make_tx_chain(&g_env.mem, 0, 1, 0x10000, 2, 0x10100, 0x10200, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t token_tx = g_mock.last_tx_token;
    void *ctx_tx = g_mock.last_tx_ctx;
    HS_VIRTIO_TEST_CHECK(token_tx != 0 && ctx_tx != NULL);
    /* 异步 complete 不直接写 guest/used/IRQ */
    hs_common_virtio_can_tx_complete_locked(&g_dev, ctx_tx, token_tx + 1, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    g_mock.stop_result = HS_CAN_MOCK_PENDING;
    hs_can_make_ctrl_chain(&g_env.mem, 1, 2, HS_COMMON_VIRTIO_CAN_CTRL_STOP,
            0x12000, 0x12110, 2, 1);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPING);
    uint64_t token_ctl = g_mock.last_stop_token;
    void *ctx_ctl = g_mock.last_stop_ctx;
    hs_common_virtio_can_notify_busoff(&g_dev);
    /* Rx 槽与 pending 帧 */
    g_mock.rx_frames[0].length = 4;
    g_mock.rx_lens[0] = 4;
    g_mock.rx_count = 1;
    g_mock.rx_index = 0;
    hs_can_make_rx_buf(&g_env.mem, 0, 1, 0x11000, 16);
    hs_vt_notify(&g_dev.base, 1);

    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    uint32_t gen0 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint32_t rises0 = g_env.irq.rises;
    uint32_t cancel0 = g_mock.cancel_calls;
    hs_common_virtio_device_reset(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED);
    HS_VIRTIO_TEST_CHECK(g_dev.status_busoff == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.busoff_pending == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_status_busoff_set == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_status_busoff_clear == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_count == 0 && g_dev.rx_count == 0 &&
            g_dev.control_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.tx_wait == 0 && g_dev.ctrl_wait == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_pending_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancel0 + 2);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0 + 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.rises == rises0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);
    /* 旧 complete 忽略 */
    hs_common_virtio_can_tx_complete(&g_dev, ctx_tx, token_tx, 0);
    hs_common_virtio_can_control_complete(&g_dev, ctx_ctl, token_ctl, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED);
    /* deinit 在途 PENDING token 时调用 backend cancel */
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 4) != NULL);
    g_mock.start_result = HS_CAN_MOCK_PENDING;
    hs_can_make_ctrl_chain(&g_env.mem, 0, 1, HS_COMMON_VIRTIO_CAN_CTRL_START,
            0x12000, 0x12100, 2, 1);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTING);
    uint32_t cancels = g_mock.cancel_calls;
    hs_common_virtio_can_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancels + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);

    /* 重置后重新可控 */
    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            true, false, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 4) != NULL);
    hs_can_make_ctrl_chain(&g_env.mem, 0, 1, HS_COMMON_VIRTIO_CAN_CTRL_START,
            0x12000, 0x12100, 2, 1);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    hs_common_virtio_can_deinit(&g_dev);

    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 1,
            true, false, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&g_dev.base) == 0);
    hs_common_virtio_can_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
