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
    hs_mem_req_store(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x100000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 0, 0x8000, 24, 0x9000, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 40) == 0x1000);
    /* PENDING 活动请求 */
    g_mock.set_result = HS_COMMON_VIRTIO_MEM_BACKEND_PENDING;
    hs_mem_req_store(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x101000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 1, 0x8400, 24, 0x9400, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    hs_vt_loop(&g_dev.base);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.backend_operational == 0);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 40) == 0x1000);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 32) == 0x2000);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    /* 系统复位 token=0 ctx=NULL 同步 ACK */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_system_reset(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.system_reset_token == 0 && g_mock.system_reset_ctx == NULL);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 40) == 0);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 32) == 0);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 48) == 0);
    /* BUSY/PENDING -> ERR_IO 且保持不变量 */
    hs_common_virtio_device_lock(&g_dev.base);
    g_dev.base.flags.suspended = 1;
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_system_reset(&g_dev) == HS_COMMON_VIRTIO_ERR_STATE);
    hs_common_virtio_device_lock(&g_dev.base);
    g_dev.base.flags.suspended = 0;
    hs_common_virtio_device_unlock(&g_dev.base);
    g_mock.unplug_all_result = HS_COMMON_VIRTIO_MEM_BACKEND_PENDING;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_system_reset(&g_dev) == HS_COMMON_VIRTIO_ERR_IO);
    /* PERSISTENT_SUSPEND suspend/resume 不改状态/配置 */
    uint64_t u = hs_mem_cfg_u64(&g_dev, 32);
    uint64_t r = hs_mem_cfg_u64(&g_dev, 48);
    hs_common_virtio_mem_suspend(&g_dev);
    hs_common_virtio_mem_resume(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.suspend_calls == 1 && g_mock.resume_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 32) == u);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 48) == r);
    hs_common_virtio_mem_deinit(&g_dev);
    /* 系统复位与在途 PENDING 槽/挂起配置缓存组合：成功时取消失效并清除缓存 */
    HS_VIRTIO_TEST_CHECK(setup_ready());
    g_mock.set_result = HS_COMMON_VIRTIO_MEM_BACKEND_PENDING;
    g_mock.poll_ready = 0; g_mock.pending = 0;
    hs_mem_req_store(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x100000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 0, 0x8000, 24, 0x9000, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    uint64_t tok = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    HS_VIRTIO_TEST_CHECK(tok != 0);
    hs_common_virtio_device_lock(&g_dev.base);
    g_dev.base.flags.suspended = 1;
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_set_requested_size(&g_dev, 0x3000) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.pending_requested_valid == 1);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 48) == 0x2000);
    hs_common_virtio_device_lock(&g_dev.base);
    g_dev.base.flags.suspended = 0;
    hs_common_virtio_device_unlock(&g_dev.base);
    uint32_t gen_sr = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint32_t cancels = g_mock.cancel_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_system_reset(&g_dev) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancels + 1);
    HS_VIRTIO_TEST_CHECK(g_dev.active_ctx.state == 0 &&
            g_dev.active_ctx.done == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.req_done == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.pending_requested_valid == 0);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 40) == 0);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 48) == 0);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 32) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) ==
            gen_sr + 1);
    /* 迟到旧 token 完成忽略且后续 loop 不重放挂起配置 */
    hs_common_virtio_mem_req_complete(&g_dev, tok, ctx,
            HS_COMMON_VIRTIO_MEM_BACKEND_ACK);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 48) == 0);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 32) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) ==
            gen_sr + 1);
    hs_common_virtio_mem_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
