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
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    build_cmd(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 0);
    memset(g_env.mem.buf + 0x8010, 0x11, 512);
    hs_blk_publish_next(&g_env.mem, 0, 0x8000, 16 + 512, 0x10000, 1);
    hs_vt_notify(&g_dev.base, 0);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    uint8_t buf[64];
    /* 锁内直接调用 _locked 版本不二次加锁 */
    hs_common_virtio_device_lock(&g_dev.base);
    uint32_t depth = g_env.lock.depth;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_req_read_locked(&g_dev, token, 16, buf, 4));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_req_write_locked(&g_dev, token, 0, buf, 1));
    hs_common_virtio_blk_discard_write_zeroes_t seg;
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_blk_req_segment_locked(&g_dev, token, 0, &seg));
    hs_common_virtio_blk_req_complete_locked(&g_dev, token, ctx,
            HS_COMMON_VIRTIO_BLK_BACKEND_OK, 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == depth);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    /* 公共包装 lock→locked→unlock→irq_flush（irq 锁外） */
    uint32_t locks = g_env.lock.lock_calls;
    uint32_t unlocks = g_env.lock.unlock_calls;
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_blk_req_read(&g_dev, token, 0, buf, 4));
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == locks + 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_calls == unlocks + 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.irq_in_lock == 0);
    hs_common_virtio_blk_req_complete(&g_dev, token, ctx,
            HS_COMMON_VIRTIO_BLK_BACKEND_OK, 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == locks + 2);
    HS_VIRTIO_TEST_CHECK(g_env.irq.irq_in_lock == 0);
    /* 槽复用新请求，旧 ctx+token 不命中新链 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    build_cmd(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 2);
    hs_blk_publish_next(&g_env.mem, 0, 0x8400, 16 + 512, 0x10400, 1);
    hs_vt_notify(&g_dev.base, 0);
    uint64_t token2 = g_mock.pending_token;
    HS_VIRTIO_TEST_CHECK(token2 != token);
    /* 旧 ctx指针+旧 token 调用失败且不写新链 */
    uint32_t writes = g_env.mem.write_calls;
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_blk_req_write(&g_dev, token, 0, buf, 1));
    HS_VIRTIO_TEST_CHECK(g_env.mem.write_calls == writes);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_blk_req_complete_locked(&g_dev, token, ctx,
            HS_COMMON_VIRTIO_BLK_BACKEND_OK, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.pending_token_valid == 1);
    hs_common_virtio_device_unlock(&g_dev.base);
    /* poll 内调用 _locked helper 不再加锁 */
    g_mock.poll_ready = 1; g_mock.poll_result = HS_COMMON_VIRTIO_BLK_BACKEND_OK;
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 1) == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
