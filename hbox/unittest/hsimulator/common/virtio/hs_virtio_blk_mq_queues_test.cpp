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
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) == HS_COMMON_VIRTIO_OK);
    /* 未协商 MQ：仅队列0 可用 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 0) ==
            HS_COMMON_VIRTIO_BLK_ROLE_REQUEST);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g_dev.base, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_count_max == 2);
    HS_VIRTIO_TEST_CHECK(hs_blk_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) ==
            HS_COMMON_VIRTIO_BLK_ROLE_REQUEST);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g_dev.base, 1) ==
            HS_COMMON_VIRTIO_BLK_QUEUE_SIZE_MAX);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 2) == 0);
    HS_VIRTIO_TEST_CHECK(hs_blk_queues(&g_dev, 2));
    /* queue_notify 动态角色：队列1 可用 */
    g_mock.result = HS_COMMON_VIRTIO_BLK_BACKEND_OK;
    hs_blk_build_hdr(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_IN, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 1, 0x8000, 16, 0x10000, 1 + 512);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 1);
    /* queue_reset 仅清对应队列 pending */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_virtio_test_mem_store_u16(&g_env.mem, hs_vt_q_base(0,2)+2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, hs_vt_q_base(1,2)+2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, hs_vt_q_base(0,1)+2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, hs_vt_q_base(1,1)+2, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_blk_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_blk_test_reset_pub_all();
    HS_VIRTIO_TEST_CHECK(hs_blk_queues(&g_dev, 2));
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_blk_build_hdr(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 0);
    memset(g_env.mem.buf + 0x8010, 0x22, 512);
    hs_blk_publish_next(&g_env.mem, 1, 0x8000, 16 + 512, 0x10000, 1);
    hs_vt_notify(&g_dev.base, 1);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    hs_vt_mmio_queue_reset(&g_dev.mmio, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1 && g_mock.last_token == token);
    hs_common_virtio_blk_req_complete(&g_dev, token, ctx,
            HS_COMMON_VIRTIO_BLK_BACKEND_OK, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
