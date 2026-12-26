#include "hs_virtio_can_test_common.h"

static hs_common_virtio_can_t g_dev;
static hs_vt_env_t g_env;
static hs_can_test_mock_t g_mock;
static hs_common_virtio_can_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_get_size() >= sizeof(hs_common_virtio_can_t));
    hs_vt_env_init(&g_env);
    memset(&g_backend, 0, sizeof(g_backend));
    hs_common_virtio_can_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, g_env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_init(&g_dev, &g_backend, &rt) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            false, false, false, false) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            false, true, true, false) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);

    /* 缺失回调 */
    hs_vt_env_init(&g_env);
    memset(&g_mock, 0, sizeof(g_mock));
    memset(&g_backend, 0, sizeof(g_backend));
    g_backend.usr = &g_mock;
    hs_common_virtio_can_backend_set_supports_classic(&g_backend, true);
    g_backend.start = hs_can_mock_start;
    g_backend.stop = hs_can_mock_stop;
    g_backend.transmit = hs_can_mock_transmit;
    g_backend.receive = hs_can_mock_receive;
    g_backend.cancel = hs_can_mock_cancel;
    g_backend.reset = hs_can_mock_reset;
    g_backend.deinit = hs_can_mock_deinit;
    g_backend.transmit = NULL;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_init(&g_dev, &g_backend, &rt) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);

    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            true, true, true, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.base.device_id == 36);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.config_size_max == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.features_commit == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x008) == 36);
    uint8_t buf[2] = { 0xaa, 0xbb };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, buf, 2, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(buf[0] == 0 && buf[1] == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, buf, 2, true) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(buf[0] == 0 && buf[1] == 0);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint8_t wbuf[2] = { 1, 0 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, wbuf, 2, false) !=
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.config_write(&g_dev.base, 0, wbuf, 2, false) == false);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_backend_get_supports_classic(&g_backend));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_backend_get_supports_fd(&g_backend));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_backend_get_supports_rtr(&g_backend));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_backend_get_supports_late_tx_ack(&g_backend));
    hs_common_virtio_can_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);

    HS_VIRTIO_TEST_CHECK(hs_can_setup(&g_dev, &g_env, &g_mock, &g_backend, 1,
            true, false, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x004) == 1);
    hs_common_virtio_can_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
