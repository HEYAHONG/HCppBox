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
    /* PENDING 无副作用 */
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 40) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    /* queue_reset 取消并清槽，不写 used */
    hs_vt_mmio_queue_reset(&g_dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 40) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    /* 旧 token 迟到 complete 忽略 */
    hs_common_virtio_mem_req_complete(&g_dev, token, ctx,
            HS_COMMON_VIRTIO_MEM_BACKEND_ACK);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 40) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    /* reset 取消并保留块状态 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls >= 1);
    hs_common_virtio_mem_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
