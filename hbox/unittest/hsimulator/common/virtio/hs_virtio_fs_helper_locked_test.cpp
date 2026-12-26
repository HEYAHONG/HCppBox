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
    HS_VIRTIO_TEST_CHECK(setup_default());
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 16) != NULL);
    hs_fs_send_init(&g_dev, &g_env, 2, 0);
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_fs_build_header(&g_env.mem, 0x30000, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x301, 40);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30000, 40, 0x10000, 24);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    uint8_t buf[4];
    /* 锁内 helper 不二次加锁 */
    hs_common_virtio_device_lock(&g_dev.base);
    uint32_t depth = g_env.lock.depth;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_req_read_locked(&g_dev, token, 0, buf, 4));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_req_read_datain_locked(&g_dev, token, 0, buf, 0));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_req_write_payload_locked(&g_dev, token, 0, buf, 1));
    hs_common_virtio_fs_req_complete_locked(&g_dev, token, (void *)&g_mock,
            0, 0, false);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == depth);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == 0);
    /* notify_pending_locked 只置标志 */
    hs_common_virtio_fs_notify_pending_locked(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.notify_pending == 1);
    g_dev.flags.notify_pending = 0;
    uint16_t used_before = hs_vt_q_used_idx(&g_env.mem, 2);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == used_before + 1);
    /* 公共包装 lock/unlock/irq_flush 锁外 */
    uint32_t locks = g_env.lock.lock_calls;
    uint32_t unlocks = g_env.lock.unlock_calls;
    uint8_t dummy[2];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_req_read_datain(&g_dev, token, 0, dummy, 0) == false);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == locks + 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_calls == unlocks + 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.irq_in_lock == 0);
    hs_common_virtio_fs_notify_pending(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.notify_pending == 1);
    g_dev.flags.notify_pending = 0;
    hs_common_virtio_fs_req_complete(&g_dev, token, ctx, 0, 0, false);
    /* 槽复用新请求旧 token+ctx 不命中 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_fs_build_header(&g_env.mem, 0x30400, 0, HS_COMMON_VIRTIO_FS_FUSE_GETATTR, 0x302, 40);
    hs_fs_submit(&g_dev, &g_env, 2, 0x30400, 40, 0x10400, 16);
    uint64_t token2 = g_mock.pending_token;
    HS_VIRTIO_TEST_CHECK(token2 != token);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_fs_req_complete_locked(&g_dev, token, ctx, 0, 0, false);
    HS_VIRTIO_TEST_CHECK(g_mock.pending_token_valid == 1);
    hs_common_virtio_device_unlock(&g_dev.base);
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
