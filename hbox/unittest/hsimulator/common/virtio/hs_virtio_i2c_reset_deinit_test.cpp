#include "hs_virtio_i2c_test_common.h"

static hs_common_virtio_i2c_t g_dev;
static hs_vt_env_t g_env;
static hs_i2c_test_mock_t g_mock;
static hs_common_virtio_i2c_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_i2c_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_I2C_F_ZERO_LENGTH_REQUEST }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    g_mock.mode = HS_I2C_MOCK_PENDING;
    hs_i2c_make_read_req(&g_env.mem, 0, 0, 1, 0x50,
            HS_COMMON_VIRTIO_I2C_FLAGS_M_RD, 5, 0x10000, 0x10300, 0x10400);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t token = g_mock.last_token;
    hs_common_virtio_i2c_req_ctx_t *ctx = g_mock.last_ctx;
    uint32_t gen0 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint32_t irq0 = g_env.irq.calls;
    hs_common_virtio_device_reset(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.group_failed == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0 + 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.calls == irq0);
    hs_common_virtio_i2c_complete(&g_dev, ctx, token, HS_COMMON_VIRTIO_I2C_MSG_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    /* deinit 在途 PENDING token 时调用 backend cancel */
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_I2C_F_ZERO_LENGTH_REQUEST }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    g_mock.mode = HS_I2C_MOCK_PENDING;
    hs_i2c_make_read_req(&g_env.mem, 0, 0, 1, 0x50,
            HS_COMMON_VIRTIO_I2C_FLAGS_M_RD, 5, 0x10000, 0x10300, 0x10400);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint32_t cancels = g_mock.cancel_calls;
    hs_common_virtio_i2c_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancels + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);

    HS_VIRTIO_TEST_CHECK(hs_i2c_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&g_dev.base) == 0);
    hs_common_virtio_i2c_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
