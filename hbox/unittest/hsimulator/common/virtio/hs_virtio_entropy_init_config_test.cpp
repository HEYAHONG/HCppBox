#include "hs_virtio_entropy_test_common.h"

static hs_common_virtio_entropy_t g_dev;
static hs_vt_env_t g_env;
static hs_entropy_test_mock_t g_mock;
static hs_common_virtio_entropy_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_entropy_get_size() >= sizeof(hs_common_virtio_entropy_t));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_entropy_init(NULL, NULL, NULL) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);

    hs_vt_env_init(&g_env);
    memset(&g_backend, 0, sizeof(g_backend));
    hs_common_virtio_entropy_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, g_env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_entropy_init(&g_dev, &g_backend, &rt) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);

    HS_VIRTIO_TEST_CHECK(hs_entropy_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.base.device_id == 4);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.config_size_max == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.features_commit == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x008) == 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x004) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x100) == 0);
    uint8_t cbuf[4] = { 1, 2, 3, 4 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, cbuf, 4, false) !=
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(cbuf[0] == 0 && cbuf[3] == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, cbuf, 4, false) !=
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_entropy_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);

    HS_VIRTIO_TEST_CHECK(hs_entropy_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x004) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_transport_version_get(&g_dev.base) == 1);
    hs_common_virtio_entropy_deinit(&g_dev);

    HS_VIRTIO_TEST_CHECK(hs_entropy_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_3) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_entropy_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
