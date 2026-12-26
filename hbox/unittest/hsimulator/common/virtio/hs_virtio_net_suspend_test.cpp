#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static bool init_dev(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_STATUS,
             HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_STATUS, HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX,
            HS_COMMON_VIRTIO_F_SUSPEND}) == HS_COMMON_VIRTIO_OK);
    return true;
}
static uint8_t status_base(void)
{
    return HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER |
           HS_COMMON_VIRTIO_STATUS_FEATURES_OK | HS_COMMON_VIRTIO_STATUS_DRIVER_OK;
}
static bool run(void)
{
    /* 挂起 drain + 事件缓存 + 恢复应用 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 1, 8));
    g_mock.tx_result = HS_COMMON_VIRTIO_NET_TX_PENDING;
    uint8_t hdr[32]; uint8_t payload[32]; memset(payload, 0x11, sizeof(payload));
    hs_net_make_tx_hdr(hdr, false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uint32_t used = 0;
    HS_VIRTIO_TEST_CHECK(hs_net_publish_tx(&g_dev, &g_env.mem, 1, hdr, 12, payload, 32, &used));
    uint64_t token = g_mock.last_token; void *ctx = g_mock.last_ctx;
    hs_net_publish_rx(&g_env, 0, 0, 0x15000, 256, 0, 1);
    hs_vt_notify(&g_dev.base, 0); /* 预取 held */
    HS_VIRTIO_TEST_CHECK(g_dev.ops.suspend_ready(&g_dev, &g_dev.base, true) == HS_COMMON_VIRTIO_SUSPEND_PENDING);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base, status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_cancel_calls == 1 && g_mock.last_cancel_token == token && g_mock.last_cancel_ctx == ctx);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x3000) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, 0x3000, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_idx(&g_env.mem, 0x6000) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) & HS_COMMON_VIRTIO_STATUS_SUSPEND) != 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == 0);
    /* 挂起期间事件缓存不修改可见配置/不递增 generation/不置 IRQ */
    uint8_t mac[6] = {0x02,0xaa,0xbb,0xcc,0xdd,0xee};
    uint32_t gen0 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 2u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_link_event(&g_dev, false));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_mac_event(&g_dev, mac));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_speed_duplex_event(&g_dev, 777, 0));
    hs_common_virtio_net_announce_event(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0);
    HS_VIRTIO_TEST_CHECK(g_dev.link_up == 1 && g_dev.announce == 0 && g_dev.speed == 10000);
    HS_VIRTIO_TEST_CHECK(memcmp(g_dev.mac, g_backend.params.mac, 6) == 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_link_valid && g_dev.pending_mac_valid &&
            g_dev.pending_speed_valid && g_dev.pending_announce_valid);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0);
    /* 恢复：loop 完成后活跃 loop 应用缓存事件并 config_changed(notify=true) */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base, status_base()) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) != 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.link_up == 0 && g_dev.announce == 1 && g_dev.speed == 777 && g_dev.duplex == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(g_dev.mac, mac, 6) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) >= gen0 + 4u);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) != 0);
    HS_VIRTIO_TEST_CHECK(!g_dev.pending_link_valid && !g_dev.pending_mac_valid &&
            !g_dev.pending_speed_valid && !g_dev.pending_announce_valid);
    hs_common_virtio_net_deinit(&g_dev);

    /* suspend 失败：core 先清 pending 后 NEEDS_RESET+gen+++bit1，DRIVER_OK 仍1 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    g_dev.suspend_failed = 1;
    uint32_t gen1 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 2u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base, status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspend_pending(&g_dev.base));
    uint8_t st = hs_common_virtio_device_status_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK((st & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    HS_VIRTIO_TEST_CHECK((st & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) != 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen1 + 1u);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) != 0);
    hs_common_virtio_net_deinit(&g_dev);

    /* resume 失败：清 resume_pending 后 NEEDS_RESET，保持 SUSPEND/DRIVER_OK0，无 bit1/gen */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base, status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    g_dev.suspend_failed = 1;
    uint32_t gen2 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 2u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base, status_base()) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_resume_pending(&g_dev.base));
    st = hs_common_virtio_device_status_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK((st & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    HS_VIRTIO_TEST_CHECK((st & HS_COMMON_VIRTIO_STATUS_SUSPEND) != 0);
    HS_VIRTIO_TEST_CHECK((st & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen2);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
