#include "hs_virtio_pmem_test_common.h"

static hs_common_virtio_pmem_t g_dev;
static hs_vt_env_t g_env;
static hs_pmem_test_mock_t g_mock;
static hs_common_virtio_pmem_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_pmem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, false, 0x1000ULL, 0x2000ULL) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);

    g_mock.flush_mode = HS_PMEM_MOCK_PENDING;
    hs_pmem_make_req(&g_env.mem, 0, 0, 1, 0, 0, 1, 0, 4, 4, 0x10000, 0x10100);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.flush_calls == 1);
    uint64_t token = g_mock.last_token;
    void *ctx = g_mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);

    /* 无效 token/ctx ignore，有效 locked 只记录 */
    hs_common_virtio_pmem_flush_complete_locked(&g_dev, ctx, token + 1, true);
    hs_common_virtio_pmem_flush_complete_locked(&g_dev, &g_env, token, true);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_pmem_flush_complete_locked(&g_dev, ctx, token, true);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    /* 队头阻塞：再入队第二请求不处理 */
    hs_pmem_make_req(&g_env.mem, 0, 0, 1, 0, 1, 2, 0, 4, 4, 0x10000, 0x10200);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x10100) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.flush_calls == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 1);

    /* 公共包装 ok=false -> ret=-1 */
    uint64_t token2 = g_mock.last_token;
    void *ctx2 = g_mock.last_ctx;
    uint32_t lock_before = g_env.lock.lock_calls;
    hs_common_virtio_pmem_flush_complete(&g_dev, ctx2, token2, false);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls >= lock_before + 2);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x10200) == 0xffffffffu);

    /* reset/queue_reset 取消异步 token，迟到 complete 忽略 */
    g_mock.flush_mode = HS_PMEM_MOCK_PENDING;
    hs_pmem_make_req(&g_env.mem, 0, 0, 1, 0, 2, 3, 0, 4, 4, 0x10000, 0x10300);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t token3 = g_mock.last_token;
    void *ctx3 = g_mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    hs_common_virtio_pmem_flush_complete(&g_dev, ctx3, token3, true);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    hs_common_virtio_pmem_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
