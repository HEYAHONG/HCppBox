#include "hs_virtio_can_test_common.h"

static hs_common_virtio_can_t g_dev;
static hs_vt_env_t g_env;
static hs_can_test_mock_t g_mock;
static hs_common_virtio_can_backend_t g_backend;
static uint16_t g_tx_idx, g_ctrl_idx;

static void send_tx(uint64_t in_addr)
{
    hs_can_store_tx_head(&g_env.mem, 0x10000, 2, 0, 0, 0x111);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10100, 1);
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
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 4) != NULL);
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_START, 0x12200);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);

    /* 有 pending Tx 时 busoff：latch 后由 loop 取消 Tx NOT_OK 并通知配置变化 */
    g_mock.tx_result = HS_CAN_MOCK_PENDING;
    send_tx(0x10200);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t token = g_mock.last_tx_token;
    void *ctx = g_mock.last_tx_ctx;
    uint32_t gen0 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint32_t lock_before = g_env.lock.lock_calls;
    hs_common_virtio_can_notify_busoff(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls >= lock_before + 2);
    HS_VIRTIO_TEST_CHECK(g_dev.busoff_pending == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.status_busoff == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0);
    uint8_t sbuf[2] = { 0xaa, 0xbb };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, sbuf, 2, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(sbuf, false) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED);
    HS_VIRTIO_TEST_CHECK(g_dev.status_busoff == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.busoff_pending == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0 + 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) != 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, sbuf, 2, true) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(sbuf, true) == 1);

    /* STOPPED 下 busoff 忽略 */
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x2);
    uint32_t gen1 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_can_notify_busoff(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED);
    HS_VIRTIO_TEST_CHECK(g_dev.status_busoff == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) == 0);

    /* START 成功清 busoff 静默记录（仅 generation+1 不置 IRQ） */
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_START, 0x12210);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    HS_VIRTIO_TEST_CHECK(g_dev.status_busoff == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen1 + 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) == 0);

    /* STARTING 中 busoff：Control START 收尾 NOT_OK */
    g_mock.stop_result = HS_CAN_MOCK_OK;
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_STOP, 0x12220);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    g_mock.start_result = HS_CAN_MOCK_PENDING;
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_START, 0x12230);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTING);
    hs_common_virtio_can_notify_busoff_locked(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_dev.busoff_pending == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED);
    HS_VIRTIO_TEST_CHECK(g_dev.ctrl_wait == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12230) == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.status_busoff == 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) != 0);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);

    /* suspend_pending 期间 busoff 只缓存可见 status，恢复后活跃 loop 应用 */
    g_mock.start_result = HS_CAN_MOCK_OK;
    send_ctrl(HS_COMMON_VIRTIO_CAN_CTRL_START, 0x12240);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.status_busoff == 0);
    uint32_t gen2 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_can_notify_busoff(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(g_dev.status_busoff == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_status_busoff_set == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen2);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.status_busoff == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_status_busoff_set == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen2 + 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) != 0);
    (void)token;
    (void)ctx;
    hs_common_virtio_can_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
