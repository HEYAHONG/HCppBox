#include "hs_virtio_can_test_common.h"

static hs_common_virtio_can_t g_dev;
static hs_vt_env_t g_env;
static hs_can_test_mock_t g_mock;
static hs_common_virtio_can_backend_t g_backend;
static uint16_t g_ctrl_idx;

static void send_ctrl(uint16_t type, uint32_t *slot_out, uint64_t in_addr)
{
    if(slot_out) *slot_out = g_ctrl_idx % 4u;
    hs_can_make_ctrl_chain(&g_env.mem, (uint16_t)(g_ctrl_idx % 4u),
            (uint16_t)(g_ctrl_idx + 1u), type, 0x12000, in_addr, 2, 1);
    hs_vt_notify(&g_dev.base, 2);
    g_ctrl_idx++;
}

static bool run(void)
{
    g_ctrl_idx = 0;
    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            true, false, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 4) != NULL);

    /* START/STOP 同步及幂等 */
    uint32_t slot = 0;
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_START, &slot, 0x12100);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.start_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_start_token != 0 && g_mock.last_start_ctx != NULL);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12100) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 0) == 1);
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_START, NULL, 0x12110);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.start_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12110) == 0);
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_STOP, NULL, 0x12120);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.stop_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12120) == 0);
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_STOP, NULL, 0x12130);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.stop_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12130) == 0);

    /* 未知类型 NOT_OK；out<2；in_len0 不写/不执行 */
    send_ctrl(0x9999u, NULL, 0x12140);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12140) == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED);
    hs_can_make_ctrl_chain(&g_env.mem, 0, (uint16_t)(g_ctrl_idx + 1u),
            HS_COMMON_VIRTIO_CAN_CTRL_START, 0x12000, 0x12150, 1, 1);
    hs_vt_notify(&g_dev.base, 2);
    g_ctrl_idx++;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12150) == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED);
    hs_can_make_ctrl_chain(&g_env.mem, (uint16_t)(g_ctrl_idx % 4u),
            (uint16_t)(g_ctrl_idx + 1u), HS_COMMON_VIRTIO_CAN_CTRL_START,
            0x12000, 0x12160, 2, 0);
    hs_vt_notify(&g_dev.base, 2);
    g_ctrl_idx++;
    uint16_t used_before = hs_vt_q_used_idx(&g_env.mem, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, (g_ctrl_idx - 1u) % 4u) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.start_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED);
    (void)used_before;

    /* START 失败保持 STOPPED */
    g_mock.start_result = HS_CAN_MOCK_NOT_OK;
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_START, NULL, 0x12170);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12170) == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED);
    g_mock.start_result = HS_CAN_MOCK_OK;

    /* 异步 START：complete 只记录由 loop 迁移；Control FIFO 单 active 顺序 */
    g_mock.start_result = HS_CAN_MOCK_PENDING;
    g_mock.stop_result = HS_CAN_MOCK_OK;
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x12180, 0xaa);
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_START, NULL, 0x12180);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTING);
    uint64_t token = g_mock.last_start_token;
    void *ctx = g_mock.last_start_ctx;
    uint16_t used_pending = hs_vt_q_used_idx(&g_env.mem, 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12180) != 0);
    /* FIFO 后续 Control 被阻塞 */
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_STOP, NULL, 0x12190);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.stop_calls == 1);
    hs_common_virtio_can_control_complete_locked(&g_dev, ctx, token + 1, 0);
    hs_common_virtio_can_control_complete_locked(&g_dev, &g_env, token, 0);
    uint32_t lock_before = g_env.lock.lock_calls;
    hs_common_virtio_can_control_complete(&g_dev, ctx, token, 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls >= lock_before + 2);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTING);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == used_pending);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12180) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.stop_calls == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12190) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == used_pending + 2);

    /* START 成功清除 busoff 静默记录 generation 不置 IRQ */
    g_mock.start_result = HS_CAN_MOCK_OK;
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_START, NULL, 0x121a0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    hs_common_virtio_can_notify_busoff(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.status_busoff == 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) != 0);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x2);
    uint32_t gen1 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_START, NULL, 0x121b0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.status_busoff == 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen1 + 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x121b0) == 0);
    hs_common_virtio_can_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
