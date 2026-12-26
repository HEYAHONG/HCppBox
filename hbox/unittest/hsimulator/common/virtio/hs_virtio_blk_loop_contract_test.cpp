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
static void build_cmd(hs_virtio_test_mem_t *m, uint64_t addr, uint32_t type,
        uint32_t flags, uint64_t sector)
{
    hs_blk_build_hdr(m, addr, type, flags, sector);
}
static void build_out(const hs_common_virtio_blk_backend_config_t *cfg,
        uint32_t flags, uint32_t in_len)
{
    (void)cfg;
    build_cmd(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_OUT, flags, 0);
    memset(g_env.mem.buf + 0x8000 + 16, 0x55, 512);
    uint32_t out_len = 16 + 512;
    (void)in_len;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_default());
    /* 活跃 loop 应用挂起期间缓存配置并通知 */
    hs_common_virtio_device_lock(&g_dev.base);
    g_dev.base.flags.suspended = 1;
    hs_common_virtio_device_unlock(&g_dev.base);
    hs_common_virtio_blk_set_capacity(&g_dev, 0x300);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_capacity_valid == 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_u64_cfg(&g_dev, 0) == 0x100);
    hs_common_virtio_device_lock(&g_dev.base);
    g_dev.base.flags.suspended = 0;
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_blk_u64_cfg(&g_dev, 0) == 0x300);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_capacity_valid == 0);
    /* suspend_pending drain：queue_pop/peek ERR_STATE，不 pop/不改配置 */
    build_cmd(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 0);
    memset(g_env.mem.buf + 0x8010, 0x11, 512);
    hs_blk_publish_next(&g_env.mem, 0, 0x8000, 16 + 512, 0x10000, 1);
    g_dev.pending_capacity = 0x400;
    g_dev.pending_capacity_valid = 1;
    g_dev.base.flags.suspend_pending = 1;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_blk_u64_cfg(&g_dev, 0) == 0x300);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_capacity_valid == 1);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&g_dev.base, 0);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) ==
            HS_COMMON_VIRTIO_ERR_STATE);
    hs_common_virtio_queue_cursor_t cur;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_begin_locked(q, &cur) ==
            HS_COMMON_VIRTIO_ERR_STATE);
    hs_common_virtio_device_unlock(&g_dev.base);
    /* drain 仍可完成已提交 pending 请求 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    /* 先退出 drain，提交队列中已发布请求为 pending */
    g_dev.base.flags.suspend_pending = 0;
    g_dev.base.flags.suspended = 0;
    g_dev.base.status |= HS_COMMON_VIRTIO_STATUS_DRIVER_OK;
    hs_vt_notify(&g_dev.base, 0);
    g_dev.base.flags.suspend_pending = 1;
    g_mock.poll_ready = 1; g_mock.poll_result = HS_COMMON_VIRTIO_BLK_BACKEND_OK;
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) >= 1);
    /* 恢复后活跃 loop 应用缓存配置 */
    g_dev.base.flags.suspend_pending = 0;
    g_dev.base.flags.suspended = 0;
    g_dev.base.status |= HS_COMMON_VIRTIO_STATUS_DRIVER_OK;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_blk_u64_cfg(&g_dev, 0) == 0x400);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_capacity_valid == 0);
    /* suspended/reset pending 核心不调用 loop；直接调用 ops->loop 返回 OK */
    g_dev.base.flags.suspended = 1;
    HS_VIRTIO_TEST_CHECK(g_dev.ops.loop(&g_dev, &g_dev.base) == HS_COMMON_VIRTIO_OK);
    g_dev.base.flags.suspended = 0;
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
