#include "hs_virtio_vsock_test_common.h"
static hs_common_virtio_vsock_t g_dev; static hs_vt_env_t g_env;
static hs_vsock_test_mock_t g_mock; static hs_common_virtio_vsock_backend_t g_backend;
static bool run(void)
{
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x1, 0x3, 3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.base.device_id == 19);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 8);
    uint8_t b[8];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, b, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(b, false) == 3);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 4, b, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(b, false) == 0);
    /* 写忽略 */
    uint8_t z[4] = {1,2,3,4};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, z, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, b, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(b, false) == 3);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 8, b, 1, false) == HS_COMMON_VIRTIO_ERR_RANGE);
    hs_common_virtio_vsock_deinit(&g_dev);
    /* 合法 cid 边界 */
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x1, 0x3, 0xfffffffeull, 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_3) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_vsock_deinit(&g_dev);
    /* 保留 CID 拒绝 */
    uint64_t bad_cids[] = {0,1,2,0xffffffffull,0xffffffffffffffffull,0x100000003ull};
    for(size_t i = 0; i < sizeof(bad_cids)/sizeof(bad_cids[0]); i++)
    {
        hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x1, 0x3, bad_cids[i], 0);
        HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
                HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    }
    /* transport v1 core 拒绝 */
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x1, 0x3, 3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1) == HS_COMMON_VIRTIO_ERR_NOT_SUPPORTED);
    /* params 特性位 >=3 或缺失 caps 拒绝 */
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x8, 0x3, 3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x2, 0x1, 3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    return true;
}
int main(void){ return run()?0:1; }
