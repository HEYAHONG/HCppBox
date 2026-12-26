#include "hs_virtio_fs_test_common.h"

static hs_common_virtio_fs_t g_dev;
static hs_vt_env_t g_env;
static hs_fs_test_mock_t g_mock;
static hs_common_virtio_fs_backend_t g_backend;

static bool setup_default(void)
{
    if(hs_fs_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_fs_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_get_size() >= sizeof(hs_common_virtio_fs_t));
    HS_VIRTIO_TEST_CHECK(setup_default());
    HS_VIRTIO_TEST_CHECK(g_dev.base.device_id == 26);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 44);
    uint8_t tag[36];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, tag, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(memcmp(tag, "virt", 4) == 0);
    uint8_t nq[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 36, nq, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(nq, false) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 40, nq, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(nq, false) == 64);
    uint8_t w[4] = {1,2,3,4};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 36, w, 4, false) !=
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_fs_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);
    /* 参数校验：N=0 / >MAX / notify_buf_size<32 / 通知回调缺失 */
    hs_common_virtio_fs_backend_config_t cfg;
    hs_fs_default_config(&cfg, 0, false, 0);
    HS_VIRTIO_TEST_CHECK(hs_fs_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_fs_default_config(&cfg, HS_COMMON_VIRTIO_FS_MAX_REQUEST_QUEUES + 1, false, 0);
    HS_VIRTIO_TEST_CHECK(hs_fs_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_fs_default_config(&cfg, 1, true, 16);
    HS_VIRTIO_TEST_CHECK(hs_fs_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    /* 恰好 36 字节 tag 无 NUL 合法 */
    hs_fs_default_config(&cfg, 1, false, 0);
    memset(cfg.tag, 'A', 36);
    HS_VIRTIO_TEST_CHECK(hs_fs_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    uint8_t b[36];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, b, 4, false) ==
            HS_COMMON_VIRTIO_OK && b[0] == 'A');
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
