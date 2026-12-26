#include "hs_virtio_can_test_common.h"

static hs_common_virtio_can_t g_dev;
static hs_vt_env_t g_env;
static hs_can_test_mock_t g_mock;
static hs_common_virtio_can_backend_t g_backend;
static uint16_t g_tx_idx, g_ctrl_idx;

static void send_tx(uint64_t in_addr)
{
    hs_can_store_tx_head(&g_env.mem, 0x10000, 2, 0, 0, 0x321);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10100, 0x55);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10101, 0x66);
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
            true, false, false, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC,
              HS_COMMON_VIRTIO_CAN_F_LATE_TX_ACK }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 4) != NULL);
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_START, 0x12280);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);

    /* STOP 失败同步：保持 STARTED，不取消 pending Tx */
    g_mock.tx_result = HS_CAN_MOCK_OK;
    send_tx(0x10200);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    uint64_t token1 = g_mock.last_tx_token;
    void *ctx1 = g_mock.last_tx_ctx;
    g_mock.stop_result = HS_CAN_MOCK_NOT_OK;
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_STOP, 0x12200);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12200) == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    hs_common_virtio_can_tx_complete(&g_dev, ctx1, token1, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 0);

    /* STOP 异步失败：回退 STARTED，不取消 pending Tx；STOPPING 期间新 Tx NOT_OK */
    send_tx(0x10210);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    uint64_t token2 = g_mock.last_tx_token;
    void *ctx2 = g_mock.last_tx_ctx;
    g_mock.stop_result = HS_CAN_MOCK_PENDING;
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_STOP, 0x12210);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPING);
    uint16_t used_ctrl = hs_vt_q_used_idx(&g_env.mem, 2);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10220, 0xaa);
    send_tx(0x10220);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10220) == 0xaa);
    uint64_t token_ctl = g_mock.last_stop_token;
    void *ctx_ctl = g_mock.last_stop_ctx;
    hs_common_virtio_can_control_complete(&g_dev, ctx_ctl, token_ctl, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12210) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == used_ctrl + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 0);
    hs_common_virtio_can_tx_complete(&g_dev, ctx2, token2, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 3);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10210) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10220) == 1);

    /* STOP 成功同步：取消 pending Tx 为 NOT_OK，调用 cancel，STOPPED 后新 Tx NOT_OK */
    send_tx(0x10230);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 3);
    uint64_t token3 = g_mock.last_tx_token;
    void *ctx3 = g_mock.last_tx_ctx;
    g_mock.stop_result = HS_CAN_MOCK_OK;
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_STOP, 0x12220);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 4);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10230) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12220) == 0);
    hs_common_virtio_can_tx_complete(&g_dev, ctx3, token3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 4);
    uint32_t tx_calls = g_mock.tx_calls;
    send_tx(0x10240);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == tx_calls);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 5);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10240) == 1);

    /* STOP 成功异步：完成时才取消 pending Tx */
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_START, 0x12230);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    send_tx(0x10250);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 5);
    g_mock.stop_result = HS_CAN_MOCK_PENDING;
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_STOP, 0x12240);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPING);
    token_ctl = g_mock.last_stop_token;
    ctx_ctl = g_mock.last_stop_ctx;
    hs_common_virtio_can_control_complete(&g_dev, ctx_ctl, token_ctl, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 6);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10250) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12240) == 0);
    hs_common_virtio_can_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
