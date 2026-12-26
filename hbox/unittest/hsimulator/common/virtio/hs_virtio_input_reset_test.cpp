#include "hs_virtio_input_test_common.h"
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
static hs_common_virtio_input_cfg_entry_t g_entries[2];
static uint8_t status_base(void)
{
    return HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER |
           HS_COMMON_VIRTIO_STATUS_FEATURES_OK | HS_COMMON_VIRTIO_STATUS_DRIVER_OK;
}
static bool init_dev(bool with_suspend)
{
    hs_input_test_prepare(&g_mock, &g_backend, g_entries, 2);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    if(with_suspend)
        HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {HS_COMMON_VIRTIO_F_SUSPEND}) ==
                HS_COMMON_VIRTIO_OK);
    else
        HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 1, 8));
    return true;
}
static bool read_name_check(void)
{
    uint8_t sel[2] = {HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 0};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, sel, 2,
            false) == HS_COMMON_VIRTIO_OK);
    uint8_t img[136];
    for(uint32_t off = 0; off < 136u; off += 4u)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, off,
                img + off, 4, false) == HS_COMMON_VIRTIO_OK);
    }
    HS_VIRTIO_TEST_CHECK(img[0] == HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME && img[2] == 3 &&
            memcmp(img + 8, "abc", 3) == 0);
    return true;
}
static bool run(void)
{
    hs_input_cfg_entry_init(&g_entries[0], HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 0, 3);
    memcpy(g_entries[0].data, "abc", 3);
    hs_input_cfg_entry_init(&g_entries[1], HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 1, 2);
    g_entries[1].data[0] = 0x11; g_entries[1].data[1] = 0x22;
    HS_VIRTIO_TEST_CHECK(init_dev(false));
    HS_VIRTIO_TEST_CHECK(read_name_check());
    /* 活跃回调、held 槽、闭合/未闭合序列、丢弃计数、select 视图 */
    const uint64_t a0 = HS_INPUT_TEST_EVENTQ_ADDR;
    hs_input_publish(&g_dev, 0, 0, a0, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.active_true_count == 1 && g_mock.last_active);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 1, 30, 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 2, 0, 5)); /* 未闭合开放序列 */
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 3 && g_dev.seq_open_count == 1);
    g_dev.dropped_count = 7;
    g_dev.drain_for_suspend = 1;
    g_dev.suspend_failed = 1;
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    /* reset 清全部设备状态；仅 core bump generation 一次 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    HS_VIRTIO_TEST_CHECK(g_dev.cfg_select == 0 && g_dev.cfg_subsel == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0 && g_dev.seq_count == 0 &&
            g_dev.seq_open_count == 0 && g_dev.dropped_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.active_cached == 0 && g_dev.drain_for_suspend == 0 &&
            g_dev.suspend_failed == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.active_false_count == 1 && !g_mock.last_active);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls == 1);
    uint8_t img[136];
    for(uint32_t off = 0; off < 136u; off += 4u)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, off,
                img + off, 4, false) == HS_COMMON_VIRTIO_OK);
    }
    HS_VIRTIO_TEST_CHECK(img[0] == 0 && img[1] == 0 && img[2] == 0);
    for(uint32_t i = 8; i < 136; i++) HS_VIRTIO_TEST_CHECK(img[i] == 0);
    /* 静态配置表保留：重新协商后可查询 */
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(read_name_check());
    hs_common_virtio_input_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.stop_calls == 1);
    /* deinit/reinit 成功 */
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_3) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(read_name_check());
    hs_common_virtio_input_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.stop_calls == 2);

    /* 挂起期间缓存事件在 reset 时清空 */
    HS_VIRTIO_TEST_CHECK(init_dev(true));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            (uint8_t)(status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND)) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 1, 30, 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 2 && g_dev.seq_open_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 0 && g_dev.seq_open_count == 0 &&
            g_dev.evt_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.cfg_select == 0 && g_dev.cfg_subsel == 0);
    hs_common_virtio_input_deinit(&g_dev);

    /* init 失败清理：不调用 stop/reset */
    hs_input_test_prepare(&g_mock, &g_backend, NULL, 0);
    hs_common_virtio_input_cfg_entry_t bad;
    hs_input_cfg_entry_init(&bad, 0x66, 0, 1);
    g_backend.params.entries = &bad;
    g_backend.params.entry_count = 1;
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(g_mock.stop_calls == 0 && g_mock.reset_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.base.flags.initialized == 0);
    return true;
}
int main(void){ return run()?0:1; }
