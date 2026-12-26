#include "hs_virtio_balloon_test_common.h"

static hs_common_virtio_balloon_t g_dev;
static hs_vt_env_t g_env;
static hs_balloon_test_mock_t g_mock;
static hs_common_virtio_balloon_backend_t g_backend;

static uint32_t rd_cfg(uint32_t off)
{
    uint8_t b[4] = { 0, 0, 0, 0 };
    if(hs_common_virtio_device_config_read(&g_dev.base, off, b, 4, false) !=
       HS_COMMON_VIRTIO_OK)
    {
        return 0xffffffffu;
    }
    return hs_common_virtio_decode_u32(b, false);
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            0x3fu, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_host(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);

    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_set_num_pages(&g_dev, 5) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(rd_cfg(0) == 5);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) != 0);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x2);
    gen++;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_set_num_pages(&g_dev, 5) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_num_pages(&g_dev) == 5);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_set_num_pages(&g_dev, 6) ==
            HS_COMMON_VIRTIO_OK);
    gen++;
    HS_VIRTIO_TEST_CHECK(rd_cfg(0) == 6);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) != 0);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x2);

    /* hint_begin/stop/done 配置变化通知与 banned 状态 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 2) ==
            HS_COMMON_VIRTIO_OK);
    gen++;
    HS_VIRTIO_TEST_CHECK(rd_cfg(8) == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state ==
            HS_COMMON_VIRTIO_BALLOON_HINT_STATE_REQUESTED);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) != 0);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 2) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 3) ==
            HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_stop(&g_dev) ==
            HS_COMMON_VIRTIO_OK);
    gen++;
    HS_VIRTIO_TEST_CHECK(rd_cfg(8) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state == HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) != 0);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 2) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 4) ==
            HS_COMMON_VIRTIO_OK);
    gen++;
    HS_VIRTIO_TEST_CHECK(rd_cfg(8) == 4);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) != 0);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_done(&g_dev) ==
            HS_COMMON_VIRTIO_OK);
    gen++;
    HS_VIRTIO_TEST_CHECK(rd_cfg(8) == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_done_active == 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) != 0);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 4) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);

    /* 挂起期间公共 API 缓存配置事件，不改可见字段/不调 config_changed */
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_PENDING;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_set_num_pages(&g_dev, 9) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_hint_begin(&g_dev, 5) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_num_pages_valid == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_hint_op_valid == 1);
    HS_VIRTIO_TEST_CHECK(rd_cfg(0) == 6);
    HS_VIRTIO_TEST_CHECK(rd_cfg(8) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) == 0);
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(rd_cfg(0) == 6 && rd_cfg(8) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    /* 恢复后活跃 loop 应用缓存并通知 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(rd_cfg(0) == 6);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(rd_cfg(0) == 9);
    HS_VIRTIO_TEST_CHECK(rd_cfg(8) == 5);
    HS_VIRTIO_TEST_CHECK(g_dev.hint_state ==
            HS_COMMON_VIRTIO_BALLOON_HINT_STATE_REQUESTED);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_num_pages_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_hint_op_valid == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) != 0);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_set_num_pages(&g_dev, 9) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0x2) == 0);

    /* 复位 core 递增 generation 一次，设备不清零额外递增 */
    gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_device_reset(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(rd_cfg(0) == 0);
    HS_VIRTIO_TEST_CHECK(rd_cfg(4) == 0);
    HS_VIRTIO_TEST_CHECK(rd_cfg(8) == 0);
    HS_VIRTIO_TEST_CHECK(rd_cfg(12) == 0);
    hs_common_virtio_balloon_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
