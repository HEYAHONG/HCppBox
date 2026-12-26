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
            HS_COMMON_VIRTIO_NET_F_STATUS, HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX}) == HS_COMMON_VIRTIO_OK);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint8_t b[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_link_event(&g_dev, false));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 6, b, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_decode_u16(b, false) & 1u) == 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) != 0);
    gen++;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_link_event(&g_dev, false));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    /* announce */
    hs_common_virtio_net_announce_event(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 6, b, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_decode_u16(b, false) & 2u) != 0);
    gen++;
    hs_common_virtio_net_announce_event(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    /* mac */
    uint8_t mac[6] = {0x02,0x11,0x22,0x33,0x44,0x55};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_mac_event(&g_dev, mac));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    HS_VIRTIO_TEST_CHECK(memcmp(g_dev.mac, mac, 6) == 0);
    gen++;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_mac_event(&g_dev, mac));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    uint8_t zero[6] = {0};
    uint8_t ff[6] = {0xff,0xff,0xff,0xff,0xff,0xff};
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_net_mac_event(&g_dev, zero));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_net_mac_event(&g_dev, ff));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_net_mac_event(&g_dev, NULL));
    /* speed/duplex */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_speed_duplex_event(&g_dev, 500, 0));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 12, b, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(b, false) == 500);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 16, b, 1, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b[0] == 0);
    gen++;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_speed_duplex_event(&g_dev, 500, 0));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_net_speed_duplex_event(&g_dev, 0x80000000u, 0));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_net_speed_duplex_event(&g_dev, 100, 2));
    /* speed drop stats 任意状态 */
    hs_common_virtio_net_speed_drop_event(&g_dev, 1, false, 3, 300);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[1].tx_packets_allowance_exceeded == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.qstate[1].tx_bytes_allowance_exceeded == 300);
    /* 锁配对/IRQ 解锁后刷新 */
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 2u);
    g_env.irq.calls = 0; g_env.irq.irq_in_lock = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_link_event(&g_dev, true));
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == 0 && g_env.lock.unlock_errors == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.irq_in_lock == 0);
    HS_VIRTIO_TEST_CHECK(g_env.irq.calls > 0);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
