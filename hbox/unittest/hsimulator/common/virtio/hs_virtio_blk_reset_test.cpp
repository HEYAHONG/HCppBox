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

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_default());
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    build_cmd(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 0);
    memset(g_env.mem.buf + 0x8000 + 16, 0x11, 512);
    hs_blk_publish_next(&g_env.mem, 0, 0x8000, 16 + 512, 0x10000, 1);
    hs_vt_notify(&g_dev.base, 0);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    g_dev.writeback = 0; g_dev.zoned_hidden = 1;
    g_dev.capacity_sectors = 0x200;
    g_dev.pending_capacity_valid = 1; g_dev.pending_wz_valid = 1;
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint32_t cancels = g_mock.cancel_calls;
    uint32_t resets = g_mock.reset_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_virtio_test_mem_store_u16(&g_env.mem, hs_vt_q_base(0,2)+2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, hs_vt_q_base(1,2)+2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, hs_vt_q_base(0,1)+2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, hs_vt_q_base(1,1)+2, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancels + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_token == token);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls == resets + 1);
    HS_VIRTIO_TEST_CHECK(g_dev.writeback == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.zoned_hidden == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_capacity_valid == 0 && g_dev.pending_wz_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.capacity_sectors == 0x200);
    HS_VIRTIO_TEST_CHECK(hs_blk_u64_cfg(&g_dev, 0) == 0x200);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    /* 旧 token/helper 失效 */
    hs_common_virtio_blk_req_complete(&g_dev, token, ctx,
            HS_COMMON_VIRTIO_BLK_BACKEND_OK, 0);
    uint8_t tmp[4];
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_blk_req_read(&g_dev, token, 0, tmp, 4));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_blk_req_write(&g_dev, token, 0, tmp, 1));
    hs_common_virtio_blk_discard_write_zeroes_t seg;
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_blk_req_segment(&g_dev, token, 0, &seg));
    /* queue_reset 仅清该队列，不影响其他队列/配置/挂起缓存 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_features_negotiated_locked(&g_dev.base) == false);
    HS_VIRTIO_TEST_CHECK(hs_blk_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_blk_test_reset_pub_all();
    HS_VIRTIO_TEST_CHECK(hs_blk_queues(&g_dev, 2));
    g_dev.pending_capacity_valid = 1; g_dev.pending_capacity = 0x300;
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    build_cmd(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 0);
    memset(g_env.mem.buf + 0x8400 + 16, 0x22, 512);
    hs_blk_publish_next(&g_env.mem, 1, 0x8400, 16 + 512, 0x10400, 1);
    hs_vt_notify(&g_dev.base, 1);
    uint64_t q1tok = g_mock.pending_token;
    void *q1ctx = g_mock.pending_ctx;
    cancels = g_mock.cancel_calls;
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_queue_t *q1 =
            hs_common_virtio_device_queue_get_locked(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(q1 != NULL);
    (void)hs_common_virtio_queue_reset_with_hook_locked(&g_dev.base, q1);
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancels + 1 &&
            g_mock.last_token == q1tok);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_capacity_valid == 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_u64_cfg(&g_dev, 0) == 0x200);
    hs_common_virtio_blk_req_complete(&g_dev, q1tok, q1ctx,
            HS_COMMON_VIRTIO_BLK_BACKEND_OK, 0);
    /* 复位后重新收发 */
    g_mock.submit_mode = 0; g_mock.result = HS_COMMON_VIRTIO_BLK_BACKEND_OK;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 32) != NULL);
    build_cmd(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 8);
    memset(g_env.mem.buf + 0x8800 + 16, 0x33, 512);
    hs_blk_submit(&g_dev, &g_env, 1, 0x8800, 16 + 512, 0x10800, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10800, 1) == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
