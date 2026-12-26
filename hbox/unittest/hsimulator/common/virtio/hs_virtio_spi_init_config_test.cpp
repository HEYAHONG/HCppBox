#include "hs_virtio_spi_test_common.h"

static hs_common_virtio_spi_t g_dev;
static hs_vt_env_t g_env;
static hs_spi_test_mock_t g_mock;
static hs_common_virtio_spi_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_spi_get_size() >= sizeof(hs_common_virtio_spi_t));
    hs_vt_env_init(&g_env);
    memset(&g_backend, 0, sizeof(g_backend));
    hs_common_virtio_spi_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, g_env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_spi_init(&g_dev, &g_backend, &rt) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_common_virtio_spi_config_t bad = hs_spi_default_config();
    bad.cs_change_supported = 2;
    HS_VIRTIO_TEST_CHECK(hs_spi_setup(&g_dev, &g_env, &g_mock, &g_backend, 2, &bad) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    bad = hs_spi_default_config();
    bad.tx_nbits_supported = 0x08;
    HS_VIRTIO_TEST_CHECK(hs_spi_setup(&g_dev, &g_env, &g_mock, &g_backend, 2, &bad) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    bad = hs_spi_default_config();
    bad.mode_func_supported = 0x08;
    HS_VIRTIO_TEST_CHECK(hs_spi_setup(&g_dev, &g_env, &g_mock, &g_backend, 2, &bad) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    bad = hs_spi_default_config();
    bad.mode_func_supported = 0xff;
    HS_VIRTIO_TEST_CHECK(hs_spi_setup(&g_dev, &g_env, &g_mock, &g_backend, 2, &bad) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);

    HS_VIRTIO_TEST_CHECK(hs_spi_setup(&g_dev, &g_env, &g_mock, &g_backend, 2, NULL) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.base.device_id == 45);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.config_size_max == 32);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.features_commit == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 32);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x008) == 45);
    uint8_t buf[32];
    memset(buf, 0, sizeof(buf));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, buf, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(buf[0] == 2 && buf[1] == 1 && buf[2] == 7 && buf[3] == 7);
    uint8_t word[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 4, word, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(word, false) == 0x80008080u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 8, word, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(word, false) == 0x7fu);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 12, word, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(word, false) == 1000000u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 28, word, 4, true) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(word, true) == 1000u);
    uint8_t wbuf[4] = { 1, 2, 3, 4 };
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, wbuf, 4, false) !=
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.config_write(&g_dev.base, 0, wbuf, 4, false) == false);
    hs_common_virtio_spi_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_spi_setup(&g_dev, &g_env, &g_mock, &g_backend, 1, NULL) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x004) == 1);
    hs_common_virtio_spi_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
