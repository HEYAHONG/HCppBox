#include "hs_virtio_vsock_test_common.h"
static hs_common_virtio_vsock_t g_dev; static hs_vt_env_t g_env;
static hs_vsock_test_mock_t g_mock; static hs_common_virtio_vsock_backend_t g_backend;
static uint8_t status_base(void)
{
    return HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER |
           HS_COMMON_VIRTIO_STATUS_FEATURES_OK | HS_COMMON_VIRTIO_STATUS_DRIVER_OK;
}
static bool init_dev(void)
{
    hs_vsock_test_backend_prepare(&g_mock, &g_backend, 0x7, 0x3, 3, 0);
    HS_VIRTIO_TEST_CHECK(hs_vsock_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_negotiate(&g_dev, {HS_COMMON_VIRTIO_VSOCK_F_STREAM,
            HS_COMMON_VIRTIO_VSOCK_F_SEQPACKET, HS_COMMON_VIRTIO_VSOCK_F_NO_IMPLIED_STREAM,
            HS_COMMON_VIRTIO_F_SUSPEND}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_vsock_setup_q(&g_dev, 1, 8));
    return true;
}
static bool run(void)
{
    /* 大时间基 > UINT32_MAX：不截断，1us 后不超时，恰达阈值才超时 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    g_mock.time_now = 0x100000000ULL;
    uint32_t bid = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &bid));
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].connect_start_us == 0x100000000ULL);
    g_mock.time_now = 0x100000001ULL;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_HOST_CONNECTING);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 0);
    g_mock.time_now = 0x100000000ULL +
            HS_COMMON_VIRTIO_VSOCK_CONNECT_TIMEOUT_US - 1u;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_HOST_CONNECTING);
    g_mock.time_now = 0x100000000ULL + HS_COMMON_VIRTIO_VSOCK_CONNECT_TIMEOUT_US;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 1 && g_mock.closed_calls == 1);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 接近 UINT64_MAX 的时间基不因 start+timeout 回绕误判 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    g_mock.time_now = UINT64_MAX - 100u;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_host_connect(&g_dev, 2, 100, 200, 1, &bid));
    g_mock.time_now = UINT64_MAX - 50u;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_HOST_CONNECTING);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 0);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 合法时间基 0 进入 CLOSING，超时在恰好 CONNECT/SHUTDOWN_TIMEOUT 触发 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    bid = g_dev.conns[0].backend_id;
    g_mock.time_now = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_shutdown_event(&g_dev, bid, 1));
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].closing_start_us == 0 &&
            g_dev.conns[0].closing_start_valid == 1);
    g_mock.time_now = HS_COMMON_VIRTIO_VSOCK_SHUTDOWN_TIMEOUT_US - 1u;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].closing_start_us == 0);
    g_mock.time_now = HS_COMMON_VIRTIO_VSOCK_SHUTDOWN_TIMEOUT_US;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].closing_start_us == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 1 && g_mock.closed_calls == 1);
    hs_common_virtio_vsock_deinit(&g_dev);

    /* 大时间基 CLOSING 同样按完整 u64 计算 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(hs_vsock_guest_connect(&g_dev, &g_mock, 2, 100, 200, 1, 7));
    bid = g_dev.conns[0].backend_id;
    g_mock.time_now = 0x200000000ULL;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_shutdown_event(&g_dev, bid, 1));
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].closing_start_us == 0x200000000ULL);
    g_mock.time_now = 0x200000000ULL + HS_COMMON_VIRTIO_VSOCK_SHUTDOWN_TIMEOUT_US - 1u;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_CLOSING);
    g_mock.time_now = 0x200000000ULL + HS_COMMON_VIRTIO_VSOCK_SHUTDOWN_TIMEOUT_US;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.conns[0].state == HS_COMMON_VIRTIO_VSOCK_CONN_RST_QUEUED);
    HS_VIRTIO_TEST_CHECK(g_mock.peer_rst_calls == 1 && g_mock.closed_calls == 1);
    hs_common_virtio_vsock_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
