#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_STATUS,
             HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_STATUS, HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX,
            HS_COMMON_VIRTIO_F_SUSPEND}) == HS_COMMON_VIRTIO_OK);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 3u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_link_event(&g_dev, false));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) != 0);
    gen++;
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 2u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_link_event(&g_dev, false));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    uint32_t g2 = gen;
    hs_common_virtio_net_announce_event(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    gen++;
    hs_common_virtio_net_announce_event(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    uint8_t mac[6] = {0x02,0x10,0x20,0x30,0x40,0x50};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_mac_event(&g_dev, mac));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    gen++;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_mac_event(&g_dev, mac));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_speed_duplex_event(&g_dev, 1234, 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    gen++;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_speed_duplex_event(&g_dev, 1234, 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    (void)g2;
    /* 设备 reset 由 core 只递增一次 */
    uint32_t before_reset = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == before_reset + 1u);
    hs_common_virtio_net_deinit(&g_dev);
    /* 挂起/挂起 pending 期间 config_changed/bump 返回 ERR_STATE，事件保持缓存 */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_STATUS});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_STATUS, HS_COMMON_VIRTIO_F_SUSPEND}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER |
            HS_COMMON_VIRTIO_STATUS_FEATURES_OK | HS_COMMON_VIRTIO_STATUS_DRIVER_OK |
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    uint32_t sg = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_link_event(&g_dev, false));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == sg);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_link_valid == 1);
    hs_common_virtio_device_lock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_bump_locked(&g_dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_changed_locked(&g_dev.base, true) == HS_COMMON_VIRTIO_ERR_STATE);
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == sg);
    hs_common_virtio_net_deinit(&g_dev);
    /* legacy mac 写静默 bump 不置 IRQ */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_STATUS});
    hs_vt_env_init(&g_env);
    hs_common_virtio_net_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, g_env, HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_init(&g_dev, &g_backend, &rt) == HS_COMMON_VIRTIO_OK);
    hs_vt_legacy_guest_features(&g_dev.base, (1u<<HS_COMMON_VIRTIO_NET_F_MAC));
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 3u);
    uint32_t lg = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint8_t m[6] = {0x02,0x01,0x02,0x03,0x04,0x05};
    for(uint8_t i = 0; i < 6; i++)
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, i,
                &m[i], 1, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == lg + 1u);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
