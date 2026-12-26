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
    uint64_t token = g_mock.last_token;
    void *ctx = g_mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL);

    hs_vt_mmio_queue_reset(&g_dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    uint8_t stale[4] = { 1, 2, 3, 4 };
    hs_common_virtio_entropy_complete(&g_dev, ctx, token, stale, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10000) == 0);

    hs_common_virtio_device_lock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset((void *)&g_dev, 1) == HS_COMMON_VIRTIO_ERR_QUEUE);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);

    /* 队列复位后重新收发正常 */
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_AVAIL + 2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_USED + 2, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    g_mock.mode = HS_ENTROPY_MOCK_OK;
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 1, 0x10100, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 0, 1, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 4);
    hs_common_virtio_entropy_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
