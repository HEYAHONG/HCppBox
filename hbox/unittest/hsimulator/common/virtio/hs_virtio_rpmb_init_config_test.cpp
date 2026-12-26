#include "hs_virtio_rpmb_test_common.h"

static hs_common_virtio_rpmb_t g_dev;
static hs_vt_env_t g_env;
static hs_rpmb_test_mock_t g_mock;
static hs_common_virtio_rpmb_backend_t g_backend;
static const uint8_t g_key[32] = { 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,
        17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32 };

static bool setup_v2(void)
{
    if(hs_rpmb_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) != HS_COMMON_VIRTIO_OK) return false;
    return hs_rpmb_ready(&g_dev, &g_env);
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_get_size() >= sizeof(hs_common_virtio_rpmb_t));
    hs_rpmb_test_mock_t mock;
    hs_common_virtio_rpmb_backend_config_t canvas = {0,0,0};
    hs_common_virtio_rpmb_backend_t backend;
    memset(&backend, 0, sizeof(backend));
    backend.config = &canvas;
    hs_common_virtio_rpmb_runtime_t rt;
    hs_vt_env_t env;
    hs_vt_env_init(&env);
    HS_VT_ENV_RUNTIME_INIT(rt, env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_init(&g_dev, &backend, &rt) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    (void)mock;
    canvas.capacity = 0x81;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_init(&g_dev, &backend, &rt) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.base.device_id == 28);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 3);
    uint8_t b[3];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, b, 1, false) ==
            HS_COMMON_VIRTIO_OK && b[0] == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 1, b, 1, false) ==
            HS_COMMON_VIRTIO_OK && b[0] == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 2, b, 1, false) ==
            HS_COMMON_VIRTIO_OK && b[0] == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 3, b, 1, false) ==
            HS_COMMON_VIRTIO_ERR_RANGE);
    uint8_t w = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, &w, 1, false) !=
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_rpmb_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);
    return true;
}
int main(void) { return run() ? 0 : 1; }
