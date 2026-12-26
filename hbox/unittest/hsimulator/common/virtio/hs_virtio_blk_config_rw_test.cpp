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
static bool setup_default(void) { return setup_blk(NULL, 2); }

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_default());
    uint8_t b[1];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 32, b, 1, false) ==
            HS_COMMON_VIRTIO_OK && b[0] == 1);
    /* 写 0/1 与归一化，成功仅静默 bump generation，无 bit1 */
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint8_t v = 2;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 32, &v, 1, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.writeback == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_cache_mode == 1 && g_mock.set_cache_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    v = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 32, &v, 1, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.writeback == 0 && g_mock.last_cache_mode == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.set_cache_calls == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    /* 多字节跨界写覆盖 writeback 提取字节；只读字段忽略 */
    uint8_t v4[4] = {1, 0x99, 0x88, 0x77};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 32, v4, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.writeback == 1 && g_mock.set_cache_calls == 3);
    uint32_t gen2 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint8_t ro[4] = {9,9,9,9};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, ro, 4, false) !=
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen2);
    /* 后端失败保持旧值不递增 */
    g_mock.set_cache_fail = 1;
    v = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 32, &v, 1, false) !=
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.writeback == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen2);
    g_mock.set_cache_fail = 0;
    /* config bump 失败时回滚 writeback 与后端 cache mode */
    uint32_t gen_before = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_device_lock(&g_dev.base);
    g_dev.base.flags.resetting = 1;
    v = 0;
    bool wr_ok = g_dev.ops.config_write(&g_dev.base, 32, &v, 1, false);
    g_dev.base.flags.resetting = 0;
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(!wr_ok);
    HS_VIRTIO_TEST_CHECK(g_dev.writeback == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_cache_mode == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) ==
            gen_before);
    /* 越界/未对齐安全 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 96, v4, 4, false) ==
            HS_COMMON_VIRTIO_ERR_RANGE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 31, v4, 1, false) !=
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
