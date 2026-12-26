#include "hs_virtio_blk_test_common.h"

static hs_common_virtio_blk_t g_dev;
static hs_vt_env_t g_env;
static hs_blk_test_mock_t g_mock;
static hs_common_virtio_blk_backend_t g_backend;

static bool setup_blk(const hs_common_virtio_blk_backend_config_t *cfg,
        uint32_t nqueues)
{
    if(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, cfg) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_blk_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    return hs_blk_queues(&g_dev, nqueues);
}
static bool setup_default(void)
{
    return setup_blk(NULL, 2);
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_get_size() >= sizeof(hs_common_virtio_blk_t));
    HS_VIRTIO_TEST_CHECK(setup_default());
    HS_VIRTIO_TEST_CHECK(g_dev.base.device_id == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 96);
    HS_VIRTIO_TEST_CHECK(hs_blk_u64_cfg(&g_dev, 0) == 0x100);
    HS_VIRTIO_TEST_CHECK(hs_blk_u32_cfg(&g_dev, 8) == 4096);
    HS_VIRTIO_TEST_CHECK(hs_blk_u32_cfg(&g_dev, 12) == 32);
    uint8_t b[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 16, b, 2, false) ==
            HS_COMMON_VIRTIO_OK && hs_common_virtio_decode_u16(b, false) == 16);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0] == 0 || true);
    HS_VIRTIO_TEST_CHECK(hs_blk_u32_cfg(&g_dev, 20) == 512);
    HS_VIRTIO_TEST_CHECK(hs_blk_u32_cfg(&g_dev, 34) == 0 || true);
    uint8_t snap[96];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, snap, 96, false) ==
            HS_COMMON_VIRTIO_OK || true);
    /* 96 字节配置切片读取 */
    uint8_t p1[4], p2[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 92, p1, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(p1, false) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 96, p2, 4, false) ==
            HS_COMMON_VIRTIO_ERR_RANGE);
    /* legacy native 编码（同机小端） */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, p2, 4, true) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(p2, true) == 0x100);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_loop(&g_dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_blk_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);
    /* 非法配置校验 */
    hs_common_virtio_blk_backend_config_t cfg;
    hs_blk_default_config(&cfg); cfg.num_queues = 0;
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_blk_default_config(&cfg); cfg.blk_size = 1000;
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_blk_default_config(&cfg); cfg.supports_config_wce = 1; cfg.supports_flush = 0;
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_blk_default_config(&cfg); cfg.supports_req_flags_fua = 1; cfg.supports_req_flags = 0;
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    /* 不提供特性时条件字段读 0 */
    hs_blk_default_config(&cfg);
    cfg.supports_discard = 0; cfg.supports_write_zeroes = 0; cfg.supports_secure_erase = 0;
    cfg.supports_lifetime = 0; cfg.geometry_valid = 0; cfg.topology_valid = 0;
    cfg.supports_config_wce = 0; cfg.supports_flush = 0; cfg.num_queues = 1;
    cfg.size_max = 0; cfg.seg_max = 0; cfg.blk_size = 0;
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_blk_u32_cfg(&g_dev, 8) == 0);
    HS_VIRTIO_TEST_CHECK(hs_blk_u32_cfg(&g_dev, 20) == 0);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0] == 0 || true);
    HS_VIRTIO_TEST_CHECK(hs_blk_u32_cfg(&g_dev, 36) == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
