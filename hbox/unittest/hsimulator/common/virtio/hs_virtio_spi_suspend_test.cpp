#include "hs_virtio_spi_test_common.h"

static hs_common_virtio_spi_t g_dev;
static hs_vt_env_t g_env;
static hs_spi_test_mock_t g_mock;
static hs_common_virtio_spi_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_spi_setup(&g_dev, &g_env, &g_mock, &g_backend, 2, NULL) ==
            HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *host =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(host, HS_COMMON_VIRTIO_F_SUSPEND));
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);

    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_PENDING;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));

    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_FAILED;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) != HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    hs_common_virtio_device_reset(&g_dev.base);

    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    g_mock.suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    g_mock.mode = HS_SPI_MOCK_PENDING;
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 0, 1000000, 0, 0, 0, 0);
    hs_spi_make_chain(&g_env.mem, 0, 1, 0x10000, 0x10100, 0, 0x10300, 4, 0x10400);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t token = g_mock.last_token;
    hs_common_virtio_spi_req_ctx_t *ctx = g_mock.last_ctx;
    uint32_t gen = g_mock.last_generation;
    const hs_common_virtio_spi_buf_t *rx = g_mock.last_rx;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    /* drain 阶段不 pop，写满 rx 并公共 complete 仅记录 */
    uint8_t data[4] = { 5, 6, 7, 8 };
    HS_VIRTIO_TEST_CHECK(rx->write(ctx, token, gen, 0, data, 4));
    hs_common_virtio_spi_complete(&g_dev, ctx, token,
            HS_COMMON_VIRTIO_SPI_BACKEND_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10400) == 0);
    hs_common_virtio_spi_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
