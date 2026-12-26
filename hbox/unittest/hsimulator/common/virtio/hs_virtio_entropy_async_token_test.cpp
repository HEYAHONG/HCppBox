#include "hs_virtio_entropy_test_common.h"

static hs_common_virtio_entropy_t g_dev;
static hs_vt_env_t g_env;
static hs_entropy_test_mock_t g_mock;
static hs_common_virtio_entropy_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_entropy_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    g_mock.mode = HS_ENTROPY_MOCK_PENDING;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x10000, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.fill_calls == 1);
    uint64_t token = g_mock.last_token;
    void *ctx = g_mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);

    uint8_t bad[4] = { 1, 2, 3, 4 };
    /* 非法 len、错 token、错 ctx 忽略 */
    hs_common_virtio_entropy_complete(&g_dev, ctx, token, bad, 0);
    hs_common_virtio_entropy_complete(&g_dev, ctx, token, bad,
            HS_COMMON_VIRTIO_ENTROPY_CHUNK_SIZE + 1);
    hs_common_virtio_entropy_complete(&g_dev, ctx, token + 100, bad, 4);
    hs_common_virtio_entropy_complete(&g_dev, &g_env, token, bad, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);

    /* 公共 complete 包装锁语义，完成后仍不写 used直到 loop */
    uint32_t lock_calls_before = g_env.lock.lock_calls;
    hs_common_virtio_entropy_complete(&g_dev, ctx, token, bad, sizeof(bad));
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls >= lock_calls_before + 2);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 4);
    for(uint32_t i = 0; i < 4; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10000 + i) ==
                bad[i]);
    }
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 1);

    /* stale：旧 ctx 指针 + 新请求复用同槽 + 旧 token */
    hs_vt_mmio_queue_reset(&g_dev.mmio, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_AVAIL + 2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_USED + 2, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    g_mock.mode = HS_ENTROPY_MOCK_PENDING;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 1, 0x10100, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 0, 1, 1);
    hs_vt_notify(&g_dev.base, 0);
    uint64_t token2 = g_mock.last_token;
    void *ctx2 = g_mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(token2 != 0 && token2 != token);
    HS_VIRTIO_TEST_CHECK(ctx2 == ctx);
    uint8_t stale[4] = { 9, 9, 9, 9 };
    hs_common_virtio_entropy_complete(&g_dev, ctx, token, stale, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    uint8_t good[4] = { 5, 6, 7, 8 };
    hs_common_virtio_entropy_complete(&g_dev, ctx2, token2, good, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 5);
    hs_common_virtio_entropy_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
