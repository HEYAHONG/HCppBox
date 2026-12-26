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
    g_mock.pending_at_call = 2;

    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x10000, 4, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 0, 0, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 1, 0x10100, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 1, 1, 2);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 2, 0x10200, 4, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 2, 2, 3);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 3, 0x10300, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 3, 3, 4);

    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.fill_calls == 2);
    uint64_t token = g_mock.last_token;
    void *ctx = g_mock.last_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);

    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_id(&g_env.mem, 0, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_id(&g_env.mem, 0, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 1) == 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_id(&g_env.mem, 0, 2) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 2) == 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) == 0);

    uint8_t data[4] = { 1, 2, 3, 4 };
    hs_common_virtio_entropy_complete(&g_dev, ctx, token, data, sizeof(data));
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_id(&g_env.mem, 0, 3) == 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 3) == 4);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10300) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10303) == 4);
    hs_common_virtio_entropy_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
