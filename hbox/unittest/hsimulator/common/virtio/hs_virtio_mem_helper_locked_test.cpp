#include "hs_virtio_mem_test_common.h"

static hs_common_virtio_mem_t g_dev;
static hs_vt_env_t g_env;
static hs_mem_test_mock_t g_mock;
static hs_common_virtio_mem_backend_t g_backend;

static bool setup_ready(void)
{
    if(hs_mem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_mem_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_vt_q_setup_split(&g_dev.base, 0, 32) == NULL) return false;
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_ready());
    g_mock.set_result = HS_COMMON_VIRTIO_MEM_BACKEND_PENDING;
    hs_mem_req_store(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x100000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 0, 0x8000, 24, 0x9000, 10);
    hs_vt_notify(&g_dev.base, 0);
    hs_vt_loop(&g_dev.base);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    uint32_t locks = g_env.lock.lock_calls;
    /* 锁内直接调用，不二次加锁 */
    hs_common_virtio_device_lock(&g_dev.base);
    uint32_t depth = g_env.lock.depth;
    hs_common_virtio_mem_req_complete_locked(&g_dev, token, ctx,
            HS_COMMON_VIRTIO_MEM_BACKEND_ACK);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == depth);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == locks + 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == 0);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0x9000) == HS_COMMON_VIRTIO_MEM_RESP_ACK);
    /* 公共包装自锁+解锁+irq_flush（锁外 IRQ） */
    uint32_t u = g_env.lock.unlock_calls;
    hs_common_virtio_mem_req_complete(&g_dev, token, ctx,
            HS_COMMON_VIRTIO_MEM_BACKEND_ACK);
    HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_calls == u + 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.irq_in_lock == 0);
    /* 旧 token+ctx stale 忽略 */
    hs_common_virtio_mem_req_complete(&g_dev, token, ctx,
            HS_COMMON_VIRTIO_MEM_BACKEND_ERROR);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 40) == 0x1000);
    hs_common_virtio_mem_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
