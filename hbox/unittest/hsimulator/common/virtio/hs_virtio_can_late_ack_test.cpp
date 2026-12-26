#include "hs_virtio_can_test_common.h"

static hs_common_virtio_can_t g_dev;
static hs_vt_env_t g_env;
static hs_can_test_mock_t g_mock;
static hs_common_virtio_can_backend_t g_backend;
static uint16_t g_tx_idx, g_ctrl_idx;

static void send_tx(void)
{
    hs_can_store_tx_head(&g_env.mem, 0x10000, 2, 0, 0, 0x111);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10100, 0xaa);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10101, 0xbb);
    hs_can_make_tx_chain(&g_env.mem, (uint16_t)(g_tx_idx % 4u),
            (uint16_t)(g_tx_idx + 1u), 0x10000, 2, 0x10100, 0x10200, 1);
    hs_vt_notify(&g_dev.base, 0);
    g_tx_idx++;
}

static void send_ctrl(uint16_t type)
{
    hs_can_make_ctrl_chain(&g_env.mem, (uint16_t)(g_ctrl_idx % 4u),
            (uint16_t)(g_ctrl_idx + 1u), type, 0x12000, 0x12100, 2, 1);
    hs_vt_notify(&g_dev.base, 2);
    g_ctrl_idx++;
}

static bool run(void)
{
    g_tx_idx = 0;
    g_ctrl_idx = 0;
    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            true, false, false, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC,
              HS_COMMON_VIRTIO_CAN_F_LATE_TX_ACK }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 4) != NULL);
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_START);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);

    /* LATE_TX_ACK 协商后 transmit OK 仍 WAIT_ACK，不写 used 直到完成 */
    g_mock.tx_result = HS_CAN_MOCK_OK;
    send_tx();
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    uint64_t token = g_mock.last_tx_token;
    void *ctx = g_mock.last_tx_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    /* 队头阻塞后续 Tx */
    send_tx();
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    /* locked 完成只记录，旧 token/ctx 忽略 */
    hs_common_virtio_can_tx_complete_locked(&g_dev, ctx, token + 1, 0);
    hs_common_virtio_can_tx_complete_locked(&g_dev, &g_env, token, 0);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_can_tx_complete_locked(&g_dev, ctx, token, 0);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 2);
    uint64_t token2 = g_mock.last_tx_token;
    void *ctx2 = g_mock.last_tx_ctx;
    /* 公共 complete 锁语义；未知 result 归一 NOT_OK */
    uint32_t lock_before = g_env.lock.lock_calls;
    hs_common_virtio_can_tx_complete(&g_dev, ctx2, token2, 7);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls >= lock_before + 2);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 1);

    /* STOP 成功取消 WAIT_ACK Tx 并调用 cancel */
    send_tx();
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t token3 = g_mock.last_tx_token;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    g_mock.stop_result = HS_CAN_MOCK_OK;
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_STOP);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED);
    /* 迟到 complete 忽略 */
    hs_common_virtio_can_tx_complete(&g_dev, ctx, token3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 3);
    hs_common_virtio_can_deinit(&g_dev);

    /* 未协商 LATE：PENDING 等待完成后 OK */
    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            true, false, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 4) != NULL);
    g_tx_idx = 0;
    g_ctrl_idx = 0;
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_START);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    g_mock.tx_result = HS_CAN_MOCK_PENDING;
    send_tx();
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    token = g_mock.last_tx_token;
    ctx = g_mock.last_tx_ctx;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    hs_common_virtio_can_tx_complete(&g_dev, ctx, token, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 0);
    hs_common_virtio_can_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
