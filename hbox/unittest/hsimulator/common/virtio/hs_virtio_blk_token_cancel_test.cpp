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
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL);
    /* cancel 使旧 token helper/complete 失效，不写 guest/used/IRQ */
    hs_vt_mmio_queue_reset(&g_dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1 && g_mock.last_token == token);
    uint8_t tmp[4];
    uint32_t writes = g_env.mem.write_calls;
    uint32_t u = hs_vt_q_used_idx(&g_env.mem, 0);
    uint32_t isr = hs_common_virtio_device_interrupt_status_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_blk_req_read(&g_dev, token, 0, tmp, 4));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_blk_req_write(&g_dev, token, 0, tmp, 1));
    hs_common_virtio_blk_req_complete(&g_dev, token, ctx,
            HS_COMMON_VIRTIO_BLK_BACKEND_OK, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == u);
    HS_VIRTIO_TEST_CHECK(g_env.mem.write_calls == writes);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == isr);
    /* 槽复用新 token 非 0 且不同 */
    hs_blk_test_reset_pub(0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 32) != NULL);
    g_mock.pending_token_valid = 0;
    build_cmd(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 2);
    hs_blk_publish_next(&g_env.mem, 0, 0x8400, 16 + 512, 0x10400, 1);
    hs_vt_notify(&g_dev.base, 0);
    uint64_t token2 = g_mock.pending_token;
    HS_VIRTIO_TEST_CHECK(token2 != 0 && token2 != token);
    /* 旧 token+ctx 迟到不破坏新槽 */
    hs_common_virtio_blk_req_complete(&g_dev, token, g_mock.pending_ctx,
            HS_COMMON_VIRTIO_BLK_BACKEND_OK, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.pending_token_valid == 1);
    /* reset 取消全部队列 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    build_cmd(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 4);
    hs_blk_publish_next(&g_env.mem, 1, 0x8800, 16 + 512, 0x10800, 1);
    hs_vt_notify(&g_dev.base, 1);
    uint32_t cancels = g_mock.cancel_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancels + 2);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
