#include "hs_virtio_balloon_test_common.h"

static hs_common_virtio_balloon_t g_dev;
static hs_vt_env_t g_env;
static hs_balloon_test_mock_t g_mock;
static hs_common_virtio_balloon_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_get_size() >=
            sizeof(hs_common_virtio_balloon_t));
    hs_vt_env_init(&g_env);
    memset(&g_backend, 0, sizeof(g_backend));
    hs_common_virtio_balloon_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, g_env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_init(&g_dev, &g_backend, &rt) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            0x40u, false, false) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            1u << 5, false, true) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            0u, true, false) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);

    /* 缺失回调校验 */
    hs_vt_env_init(&g_env);
    memset(&g_mock, 0, sizeof(g_mock));
    memset(&g_backend, 0, sizeof(g_backend));
    g_backend.usr = &g_mock;
    g_backend.feature_capabilities = (1u << 3);
    g_backend.inflate_pfn = hs_balloon_mock_inflate_pfn;
    g_backend.deflate_pfn = hs_balloon_mock_deflate_pfn;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_init(&g_dev, &g_backend, &rt) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    g_backend.hint_pages = hs_balloon_mock_hint;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_init(&g_dev, &g_backend, &rt) ==
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_balloon_deinit(&g_dev);
    g_backend.feature_capabilities = (1u << 1);
    g_backend.hint_pages = NULL;
    g_backend.stats_poll = hs_balloon_mock_stats_poll;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_init(&g_dev, &g_backend, &rt) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);

    /* config_size 随提供特性 8/12/16 */
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            0u, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 8);
    hs_common_virtio_balloon_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            1u << 3, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 12);
    hs_common_virtio_balloon_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            1u << 4, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 16);
    hs_common_virtio_balloon_deinit(&g_dev);

    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            0x3fu, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.base.device_id == 5);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.config_size_max == 16);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.features_commit == NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x008) == 5);
    uint8_t buf[4] = { 0xaa, 0xbb, 0xcc, 0xdd };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, buf, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(buf, false) == 0);
    uint8_t wbuf[4] = { 1, 2, 3, 4 };
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, wbuf, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, buf, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(buf, false) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    hs_common_virtio_balloon_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);

    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 1,
            0x1fu, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_mmio_read(&g_dev.mmio, 0x004) == 1);
    hs_common_virtio_balloon_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
