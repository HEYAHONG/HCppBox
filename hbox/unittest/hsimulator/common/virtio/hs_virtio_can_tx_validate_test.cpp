#include "hs_virtio_can_test_common.h"

static hs_common_virtio_can_t g_dev;
static hs_vt_env_t g_env;
static hs_can_test_mock_t g_mock;
static hs_common_virtio_can_backend_t g_backend;
static uint16_t g_tx_idx;

static bool tx_send(uint16_t length, uint8_t dlc, uint32_t flags, uint32_t can_id,
        uint32_t sdu_len, uint32_t in_len, uint8_t expect_result,
        uint32_t expect_calls)
{
    hs_can_store_tx_head(&g_env.mem, 0x10000, length, dlc, flags, can_id);
    for(uint32_t i = 0; i < 64; i++)
    {
        hs_virtio_test_mem_store_u8(&g_env.mem, 0x10100 + i, (uint8_t)(i + 1));
    }
    hs_can_make_tx_chain(&g_env.mem, (uint16_t)(g_tx_idx % 4u),
            (uint16_t)(g_tx_idx + 1u), 0x10000, sdu_len, 0x10100, 0x10200, in_len);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    g_tx_idx++;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == g_tx_idx);
    uint32_t slot = (g_tx_idx - 1u) % 4u;
    if(in_len > 0)
    {
        HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, slot) == 1);
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) ==
                expect_result);
    }
    else
    {
        HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, slot) == 0);
    }
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == expect_calls);
    return true;
}

static bool run(void)
{
    g_tx_idx = 0;
    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            true, true, true, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC, HS_COMMON_VIRTIO_CAN_F_CAN_FD,
              HS_COMMON_VIRTIO_CAN_F_RTR_FRAMES }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 4) != NULL);

    /* 启动控制器 */
    hs_can_make_ctrl_chain(&g_env.mem, 0, 1, HS_COMMON_VIRTIO_CAN_CTRL_START,
            0x12000, 0x12100, 2, 1);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.start_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12100) == 0);

    /* 合法 classic 帧，padding/xl_priority 非0忽略，sdu 不修改 */
    hs_can_store_tx_head(&g_env.mem, 0x10000, 4, 0, 0, 0x123);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10005, 0x55);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10006, 0x34);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10007, 0x12);
    for(uint32_t i = 0; i < 4; i++)
    {
        hs_virtio_test_mem_store_u8(&g_env.mem, 0x10100 + i, (uint8_t)(i + 1));
    }
    hs_can_make_tx_chain(&g_env.mem, 0, 1, 0x10000, 4, 0x10100, 0x10200, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    g_tx_idx++;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == g_tx_idx);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_frame.length == 4);
    HS_VIRTIO_TEST_CHECK(g_mock.last_frame.can_id == 0x123);
    HS_VIRTIO_TEST_CHECK(g_mock.last_frame.padding == 0x55);
    HS_VIRTIO_TEST_CHECK(g_mock.last_frame.reserved_xl_priority == 0x1234);
    HS_VIRTIO_TEST_CHECK(g_mock.last_sdu[0] == 1 && g_mock.last_sdu[3] == 4);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10103) == 4);
    /* 合法扩展帧与 FD/RTR */
    HS_VIRTIO_TEST_CHECK(tx_send(0, 0, HS_COMMON_VIRTIO_CAN_FLAGS_EXTENDED,
            0x1FFFFFFFu, 0, 1, 0, 2));
    HS_VIRTIO_TEST_CHECK(tx_send(10, 0, HS_COMMON_VIRTIO_CAN_FLAGS_FD, 0x7FF,
            10, 1, 0, 3));
    HS_VIRTIO_TEST_CHECK(tx_send(8, 8, HS_COMMON_VIRTIO_CAN_FLAGS_RTR, 0x7FF,
            8, 1, 0, 4));
    HS_VIRTIO_TEST_CHECK(tx_send(8, 0, 0, 0x7FF, 8, 1, 0, 5));
    uint32_t calls = g_mock.tx_calls;
    /* 错误：msg_type 非 TX */
    hs_can_store_tx_head(&g_env.mem, 0x10000, 0, 0, 0, 0x10);
    hs_virtio_test_mem_store_u16(&g_env.mem, 0x10000, HS_COMMON_VIRTIO_CAN_MSG_RX);
    hs_can_make_tx_chain(&g_env.mem, g_tx_idx % 4u, g_tx_idx + 1u, 0x10000, 0, 0x10100,
            0x10200, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    g_tx_idx++;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == calls);
    /* out 不足 16 */
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x10000, 8,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 1, 0x10100, 0,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 2);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 2, 0x10200, 1,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, g_tx_idx % 4u, 0, g_tx_idx + 1u);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    g_tx_idx++;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == calls);
    /* out 不足 16+length */
    HS_VIRTIO_TEST_CHECK(tx_send(4, 0, 0, 0x10, 2, 1, 1, calls));
    /* 未定义 flags 位 */
    HS_VIRTIO_TEST_CHECK(tx_send(0, 0, 0x0001u, 0x10, 0, 1, 1, calls));
    /* can_id top3 非0 / standard 越界 */
    HS_VIRTIO_TEST_CHECK(tx_send(0, 0, 0, 0x80000000u, 0, 1, 1, calls));
    HS_VIRTIO_TEST_CHECK(tx_send(0, 0, 0, 0x800u, 0, 1, 1, calls));
    /* length 超限 / RTR+FD / RTR len>8 */
    HS_VIRTIO_TEST_CHECK(tx_send(9, 0, 0, 0x10, 9, 1, 1, calls));
    HS_VIRTIO_TEST_CHECK(tx_send(0, 0, HS_COMMON_VIRTIO_CAN_FLAGS_RTR |
            HS_COMMON_VIRTIO_CAN_FLAGS_FD, 0x10, 0, 1, 1, calls));
    HS_VIRTIO_TEST_CHECK(tx_send(9, 0, HS_COMMON_VIRTIO_CAN_FLAGS_RTR, 0x10,
            9, 1, 1, calls));
    /* DLC 策略 */
    HS_VIRTIO_TEST_CHECK(tx_send(8, 1, 0, 0x10, 8, 1, 1, calls));
    HS_VIRTIO_TEST_CHECK(tx_send(7, 1, 0, 0x10, 7, 1, 1, calls));
    HS_VIRTIO_TEST_CHECK(tx_send(10, 1, HS_COMMON_VIRTIO_CAN_FLAGS_FD, 0x10,
            10, 1, 1, calls));
    /* in_len==0 不调用后端 used0 */
    HS_VIRTIO_TEST_CHECK(tx_send(0, 0, 0, 0x10, 0, 0, 1, calls));
    /* 未协商 classic/fd/rtr 校验（另一设备） */
    hs_common_virtio_can_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            true, false, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 4) != NULL);
    g_tx_idx = 0;
    hs_can_make_ctrl_chain(&g_env.mem, 0, 1, HS_COMMON_VIRTIO_CAN_CTRL_START,
            0x12000, 0x12100, 2, 1);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(tx_send(0, 0, HS_COMMON_VIRTIO_CAN_FLAGS_FD, 0x10, 0, 1, 1, 0));
    HS_VIRTIO_TEST_CHECK(tx_send(0, 0, HS_COMMON_VIRTIO_CAN_FLAGS_RTR, 0x10, 0, 1, 1, 0));
    hs_common_virtio_can_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
