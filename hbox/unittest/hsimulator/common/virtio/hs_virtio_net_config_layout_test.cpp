#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev;
static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock;
static hs_common_virtio_net_backend_t g_backend;

static bool init_with(std::initializer_list<uint32_t> req, uint32_t expect_size)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 2, req);
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.base.device_id == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == expect_size);
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_with({HS_COMMON_VIRTIO_NET_F_MAC}, 6));
    HS_VIRTIO_TEST_CHECK(init_with({HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_STATUS}, 8));
    HS_VIRTIO_TEST_CHECK(init_with({HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_MTU}, 12));
    HS_VIRTIO_TEST_CHECK(init_with({HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX}, 17));
    HS_VIRTIO_TEST_CHECK(init_with({HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_RSS}, 24));
    HS_VIRTIO_TEST_CHECK(init_with({HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_HASH_REPORT}, 24));
    HS_VIRTIO_TEST_CHECK(init_with({HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_RSS,
            HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL}, 28));
    /* 全字段 28B 读取校验，FEATURES_OK 前可读 */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 2,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_STATUS,
             HS_COMMON_VIRTIO_NET_F_MQ, HS_COMMON_VIRTIO_NET_F_MTU,
             HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX, HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
             HS_COMMON_VIRTIO_NET_F_RSS, HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL});
    g_backend.params.mtu = 1400;
    g_backend.params.speed = 0x12345678u;
    g_backend.params.duplex = 0xff;
    g_backend.params.supported_hash_types = 0x55;
    g_backend.params.supported_tunnel_types = 0xaa;
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 28);
    uint8_t b[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, b, 1, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b[0] == 0x02);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 6, b, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(b, false) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 8, b, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(b, false) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 10, b, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(b, false) == 1400);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 12, b, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(b, false) == 0x12345678u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 16, b, 1, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b[0] == 0xff);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 17, b, 1, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b[0] == 40);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 18, b, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(b, false) == 128);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 20, b, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(b, false) == 0x55);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 24, b, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(b, false) == 0xaa);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 28, b, 1, false) == HS_COMMON_VIRTIO_ERR_RANGE);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
