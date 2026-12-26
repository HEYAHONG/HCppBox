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
    /* 活跃 loop 消费背压 */
    hs_mem_req_store(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_MEM_REQ_STATE, 0x100000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 0, 0x8000, 24, 0x9000, 10);
    g_dev.flags.queue_pending = 1;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    /* suspend_pending loop 不 pop/不应用配置 */
    hs_mem_req_store(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_MEM_REQ_STATE, 0x100000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 1, 0x8400, 24, 0x9400, 10);
    g_dev.flags.queue_pending = 1;
    g_dev.pending_requested = 0x3000;
    g_dev.flags.pending_requested_valid = 1;
    g_dev.base.flags.suspend_pending = 1;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 48) == 0x2000);
    /* drain 阶段 queue_pop/peek 返回 ERR_STATE */
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&g_dev.base, 0);
    hs_common_virtio_chain_t chain;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) ==
            HS_COMMON_VIRTIO_ERR_STATE);
    hs_common_virtio_device_unlock(&g_dev.base);
    /* 恢复后活跃 loop 应用缓存配置 */
    g_dev.base.flags.suspend_pending = 0;
    g_dev.base.flags.suspended = 0;
    g_dev.base.status |= HS_COMMON_VIRTIO_STATUS_DRIVER_OK;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 48) == 0x3000);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    hs_common_virtio_mem_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
