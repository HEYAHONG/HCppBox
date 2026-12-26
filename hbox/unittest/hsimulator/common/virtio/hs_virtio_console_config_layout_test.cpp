#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static bool run(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            (1u<<HS_COMMON_VIRTIO_CONSOLE_F_SIZE)|(1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT)|
            (1u<<HS_COMMON_VIRTIO_CONSOLE_F_EMERG_WRITE), 2, 80, 24);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.base.device_id == 3);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 12);
    uint8_t b[4];
    /* FEATURES_OK 前提供字段可读 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, b, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(b, false) == 80);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 2, b, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(b, false) == 24);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 4, b, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(b, false) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 8, b, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(b, false) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 12, b, 1, false) == HS_COMMON_VIRTIO_ERR_RANGE);
    /* 写字段忽略 */
    uint8_t z[4] = {1,2,3,4};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, z, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.cols == 80 && g_dev.rows == 24 && g_dev.max_nr_ports == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.config_size_get(&g_dev, &g_dev.base) == 12);
    hs_common_virtio_console_deinit(&g_dev);
    /* 未提供特性字段读0 */
    hs_console_test_backend_prepare(&g_mock, &g_backend, 0, 1, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 12);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, b, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b[0] == 0 && b[1] == 0 && b[2] == 0 && b[3] == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 4, b, 4, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b[0] == 0 && b[3] == 0);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
