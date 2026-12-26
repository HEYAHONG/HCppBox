#include "hs_virtio_can_test_common.h"

static hs_common_virtio_can_t g_dev;
static hs_vt_env_t g_env;
static hs_can_test_mock_t g_mock;
static hs_common_virtio_can_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            true, false, false, false) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *host =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_SUSPEND));
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 4) != NULL);

    /* backend suspend 透传 PENDING/READY */
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_PENDING;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));

    /* 启动控制器 */
    hs_can_make_ctrl_chain(&g_env.mem, 0, 1, HS_COMMON_VIRTIO_CAN_CTRL_START,
            0x12000, 0x12100, 2, 1);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);

    /* pending Tx：suspend_pending 等待在途完成，完成 used 后挂起 */
    g_mock.tx_result = HS_CAN_MOCK_PENDING;
    hs_can_store_tx_head(&g_env.mem, 0x10000, 2, 0, 0, 0x11);
    hs_can_make_tx_chain(&g_env.mem, 0, 1, 0x10000, 2, 0x10100, 0x10200, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t token = g_mock.last_tx_token;
    void *ctx = g_mock.last_tx_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    hs_common_virtio_can_tx_complete(&g_dev, ctx, token, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));

    /* suspended 期间 busoff 仅 latch；恢复后活跃 loop 应用 */
    uint32_t gen0 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_can_notify_busoff(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_dev.busoff_pending == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.status_busoff == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STOPPED);
    HS_VIRTIO_TEST_CHECK(g_dev.status_busoff == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0 + 1);

    /* 重新启动后 queued Tx 在 suspend_pending drain 中 abort NOT_OK */
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    hs_can_make_ctrl_chain(&g_env.mem, 1, 2, HS_COMMON_VIRTIO_CAN_CTRL_START,
            0x12000, 0x12110, 2, 1);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    /* START 清除 busoff */
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    HS_VIRTIO_TEST_CHECK(g_dev.status_busoff == 0);
    g_mock.tx_result = HS_CAN_MOCK_PENDING;
    uint32_t tx_calls = g_mock.tx_calls;
    hs_can_store_tx_head(&g_env.mem, 0x10000, 2, 0, 0, 0x12);
    hs_can_make_tx_chain(&g_env.mem, 1, 2, 0x10000, 2, 0x10100, 0x10300, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10300) == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == tx_calls);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));

    /* rx_pending 缓存不阻塞挂起，恢复后交付 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    hs_can_make_ctrl_chain(&g_env.mem, 2, 3, HS_COMMON_VIRTIO_CAN_CTRL_START,
            0x12000, 0x12120, 2, 1);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.state == HS_COMMON_VIRTIO_CAN_STATE_STARTED);
    memset(&g_mock.rx_frames[0], 0, sizeof(g_mock.rx_frames[0]));
    g_mock.rx_frames[0].length = 4;
    g_mock.rx_lens[0] = 4;
    g_mock.rx_datas[0][0] = 0x77;
    g_mock.rx_count = 2;
    g_mock.rx_index = 0;
    uint32_t rx_calls = g_mock.rx_calls;
    /* 先交付第 1 帧；仅保留 1 帧 pending */
    hs_can_make_rx_buf(&g_env.mem, 0, 1, 0x11000, 32);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_pending_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_calls == rx_calls + 1);
    /* 第 2 帧用 16 字节缓冲：取帧后容量不足 -> pending 保留 */
    g_mock.rx_frames[1] = g_mock.rx_frames[0];
    g_mock.rx_lens[1] = 4;
    g_mock.rx_datas[1][0] = 0x88;
    hs_can_make_rx_buf(&g_env.mem, 1, 2, 0x11100, 16);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_pending_valid == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_calls == rx_calls + 2);
    /* 挂起不阻塞；rx_pending 保留 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(g_dev.rx_pending_valid == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    /* 恢复后新缓冲交付 pending，不调用 receive */
    hs_can_make_rx_buf(&g_env.mem, 2, 3, 0x11200, 32);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_pending_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_calls == rx_calls + 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11210) == 0x88);
    hs_common_virtio_can_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
