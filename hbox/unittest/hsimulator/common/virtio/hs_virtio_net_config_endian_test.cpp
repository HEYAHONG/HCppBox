#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev;
static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock;
static hs_common_virtio_net_backend_t g_backend;
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_STATUS,
             HS_COMMON_VIRTIO_NET_F_MTU, HS_COMMON_VIRTIO_NET_F_CTRL_MAC_ADDR});
    g_backend.params.mtu = 0x1234;
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    uint8_t b[2];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 10, b, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b[0] == 0x34 && b[1] == 0x12);
    /* 现代 mac 写忽略 */
    uint8_t mac[4] = {0xde,0xad,0xbe,0xef};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, mac, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, b, 1, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b[0] == 0x02);
    hs_common_virtio_net_deinit(&g_dev);

    /* legacy native 与 mac 逐字节提交 */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_STATUS,
             HS_COMMON_VIRTIO_NET_F_MTU});
    g_backend.params.mtu = 0x1234;
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *host = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    uint32_t gen0 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint8_t one = 0x44;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, &one, 1, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, b, 1, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b[0] == 0x02); /* 未齐套前保持旧值 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0);
    for(uint8_t i = 1; i < 6; i++)
    {
        uint8_t ch = (uint8_t)(0x44 + i);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, i, &ch, 1, true) == HS_COMMON_VIRTIO_OK);
    }
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, b, 1, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b[0] == 0x44);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0 + 1u);
    HS_VIRTIO_TEST_CHECK(g_mock.mac_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_mac[0] == 0x44);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 10, b, 2, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(b, true) == 0x1234);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 6, b, 2, true) == HS_COMMON_VIRTIO_OK);
    /* legacy 最大配置长度不超过12 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) <= 12);
    hs_common_virtio_net_deinit(&g_dev);

    /* legacy CTRL_MAC_ADDR 协商后写忽略 */
    hs_vt_env_init(&g_env);
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
             HS_COMMON_VIRTIO_NET_F_CTRL_MAC_ADDR});
    hs_common_virtio_net_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, g_env, HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_init(&g_dev, &g_backend, &rt) == HS_COMMON_VIRTIO_OK);
    uint32_t w0 = (1u<<HS_COMMON_VIRTIO_NET_F_MAC)|(1u<<HS_COMMON_VIRTIO_NET_F_CTRL_VQ)|(1u<<HS_COMMON_VIRTIO_NET_F_CTRL_MAC_ADDR);
    hs_vt_legacy_guest_features(&g_dev.base, w0);
    uint8_t m6[6] = {1,2,3,4,5,6};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, m6, 4, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 4, m6+4, 2, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, b, 1, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b[0] == 0x02);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
