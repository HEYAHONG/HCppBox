#include "hs_virtio_can_test_common.h"

static hs_common_virtio_can_t g_dev;
static hs_vt_env_t g_env;
static hs_can_test_mock_t g_mock;
static hs_common_virtio_can_backend_t g_backend;
static uint16_t g_tx_idx, g_ctrl_idx;

static void send_tx(uint32_t can_id, uint32_t in_len, uint32_t *out_slot)
{
    hs_can_store_tx_head(&g_env.mem, 0x10000, 2, 0, 0, can_id);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10100, 0x11);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10101, 0x22);
    if(out_slot) *out_slot = g_tx_idx % 4u;
    hs_can_make_tx_chain(&g_env.mem, (uint16_t)(g_tx_idx % 4u),
            (uint16_t)(g_tx_idx + 1u), 0x10000, 2, 0x10100, 0x10200, in_len);
    hs_vt_notify(&g_dev.base, 0);
    g_tx_idx++;
}

static void send_ctrl(uint16_t type, uint32_t *out_slot)
{
    if(out_slot) *out_slot = g_ctrl_idx % 4u;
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
            true, false, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 4) != NULL);

    /* STOPPED 下 Tx NOT_OK，不调用后端 */
    uint32_t slot = 0;
    send_tx(0x10, 1, &slot);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 1);

    /* START 后合法 Tx 提交后端，未协商 LATE 调度即 OK */
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_START, NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    HS_VIRTIO_TEST_CHECK(g_mock.start_calls == 1);
    send_tx(0x123, 1, &slot);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_frame.can_id == 0x123);
    HS_VIRTIO_TEST_CHECK(g_mock.last_sdu[0] == 0x11 && g_mock.last_sdu[1] == 0x22);
    HS_VIRTIO_TEST_CHECK(g_mock.last_tx_token != 0 && g_mock.last_tx_ctx != NULL);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 1) == 1);

    /* 后端 NOT_OK / in_len==0 */
    g_mock.tx_result = HS_CAN_MOCK_NOT_OK;
    send_tx(0x124, 1, &slot);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 1);
    g_mock.tx_result = HS_CAN_MOCK_OK;
    send_tx(0x125, 0, &slot);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 3) == 0);

    /* PENDING 等待 tx_complete，HOL 后续 Tx 不提交 */
    g_mock.tx_result = HS_CAN_MOCK_PENDING;
    send_tx(0x126, 1, &slot);
    uint16_t s1 = g_tx_idx - 1;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 3);
    uint64_t token = g_mock.last_tx_token;
    void *ctx = g_mock.last_tx_ctx;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 4);
    send_tx(0x127, 1, &slot);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 4);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 1);
    hs_common_virtio_can_tx_complete_locked(&g_dev, ctx, token + 1, 0);
    hs_common_virtio_can_tx_complete_locked(&g_dev, &g_env, token, 0);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_can_tx_complete_locked(&g_dev, ctx, token, 0);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 4);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 5);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 4);
    /* 后续请求也进入 PENDING，继续完成并检查 FIFO */
    HS_VIRTIO_TEST_CHECK(g_mock.last_tx_token != token);
    uint64_t token2 = g_mock.last_tx_token;
    void *ctx2 = g_mock.last_tx_ctx;
    hs_common_virtio_can_tx_complete(&g_dev, ctx2, token2, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 5);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 6);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) == 0);
    (void)s1;
    hs_common_virtio_can_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
