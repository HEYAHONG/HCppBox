#include "hs_virtio_can_test_common.h"

static hs_common_virtio_can_t g_dev;
static hs_vt_env_t g_env;
static hs_can_test_mock_t g_mock;
static hs_common_virtio_can_backend_t g_backend;
static uint16_t g_q1;

static void set_frame(uint32_t idx, uint16_t length, uint32_t flags, uint32_t can_id,
        uint8_t dlc, const uint8_t *data)
{
    memset(&g_mock.rx_frames[idx], 0, sizeof(g_mock.rx_frames[idx]));
    g_mock.rx_frames[idx].length = length;
    g_mock.rx_frames[idx].flags = flags;
    g_mock.rx_frames[idx].can_id = can_id;
    g_mock.rx_frames[idx].reserved_classic_dlc = dlc;
    g_mock.rx_lens[idx] = length;
    if(length > 0 && data != NULL) memcpy(g_mock.rx_datas[idx], data, length);
}

static void push_buf(uint64_t addr, uint32_t len)
{
    hs_can_make_rx_buf(&g_env.mem, (uint16_t)(g_q1 % 4u), (uint16_t)(g_q1 + 1u),
            addr, len);
    hs_vt_notify(&g_dev.base, 1);
    g_q1++;
}

static bool run(void)
{
    g_q1 = 0;
    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            true, true, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC, HS_COMMON_VIRTIO_CAN_F_CAN_FD }) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 4) != NULL);

    uint8_t d1[4] = { 0x11, 0x22, 0x33, 0x44 };
    set_frame(0, 4, 0, 0x123, 0, d1);
    g_mock.rx_count = 1;
    g_mock.rx_index = 0;
    /* STOPPED 不交付、不消费 receive */
    push_buf(0x11000, 32);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);
    /* 启动后活跃 loop 交付已排队缓冲 */
    hs_can_make_ctrl_chain(&g_env.mem, 0, 1, HS_COMMON_VIRTIO_CAN_CTRL_START,
            0x12000, 0x12100, 2, 1);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 0) == 20);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x11000) == 0x0101);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x11002) == 4);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11005) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x11006) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x11008) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x1100c) == 0x123);
    for(uint32_t i = 0; i < 4; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11010 + i) == d1[i]);
    }
    /* 无可用缓冲不调用 consume receive */
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_calls == 1);

    /* 头缓冲 <16：used0 归还，不调用 receive，帧仍待取 */
    uint8_t d2[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    set_frame(1, 8, 0, 0x321, 0, d2);
    g_mock.rx_count = 2;
    g_mock.rx_index = 1;
    push_buf(0x11100, 8);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 1) == 0);

    /* 缓冲容量不足：先取帧为 pending，槽 used0 归还，保留帧 */
    push_buf(0x11200, 16);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_calls == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_pending_valid == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 2) == 0);
    /* 后续足够缓冲交付 pending，不再 receive */
    push_buf(0x11300, 24);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_calls == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_pending_valid == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 3) == 24);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x1130c) == 0x321);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11310) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11317) == 8);

    /* 两帧两缓冲 FIFO 交付 */
    uint8_t d3[2] = { 0xaa, 0xbb };
    uint8_t d4[2] = { 0xcc, 0xdd };
    set_frame(0, 2, 0, 0x10, 0, d3);
    set_frame(1, 2, 0, 0x11, 0, d4);
    g_mock.rx_count = 2;
    g_mock.rx_index = 0;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 0, 0x11400, 32,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 1, 0x11500, 32,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 1, (uint16_t)(g_q1 % 4u), 0,
            (uint16_t)(g_q1 + 1u));
    g_q1++;
    hs_vt_q_split_publish(&g_env.mem, 1, (uint16_t)(g_q1 % 4u), 1,
            (uint16_t)(g_q1 + 1u));
    g_q1++;
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_calls == 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 6);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x1140c) == 0x10);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11410) == 0xaa);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x1150c) == 0x11);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11511) == 0xdd);

    /* 非法帧过滤丢弃，下一合法帧交付 */
    uint8_t d5[2] = { 0x77, 0x88 };
    set_frame(0, 2, 0x0001u, 0x20, 0, d3);
    set_frame(1, 2, 0, 0x21, 0, d5);
    g_mock.rx_count = 2;
    g_mock.rx_index = 0;
    push_buf(0x11600, 32);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_calls == 6);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 7);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x1160c) == 0x21);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11610) == 0x77);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11611) == 0x88);

    /* 多描述符 in 缓冲/ANY_LAYOUT */
    uint8_t d6[4] = { 9, 8, 7, 6 };
    set_frame(0, 4, 0, 0x456, 0, d6);
    g_mock.rx_count = 1;
    g_mock.rx_index = 0;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 0, 0x11700, 8,
            HS_COMMON_VIRTIO_DESC_F_WRITE | HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 1, 0x11708, 24,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 1, (uint16_t)(g_q1 % 4u), 0,
            (uint16_t)(g_q1 + 1u));
    g_q1++;
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 8);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 3) == 20);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x11700) == 0x0101);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x1170c) == 0x456);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11710) == 9);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11713) == 6);
    hs_common_virtio_can_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
