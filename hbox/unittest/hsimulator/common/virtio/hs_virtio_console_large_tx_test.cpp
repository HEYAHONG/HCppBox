#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static bool run(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend, 0, 1, 80, 24);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 1, 4));
    const uint32_t big_len = 70000u;
    uint64_t addr = 0x10000u;
    for(uint32_t i = 0; i < big_len; i++)
        hs_virtio_test_mem_buf[addr + i] = (uint8_t)(i * 3u + 1u);
    hs_console_publish(&g_mock, &g_dev, 1, 0, addr, big_len, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    /* notify 单次受 guard 限制，但未阻塞槽保留 */
    HS_VIRTIO_TEST_CHECK(g_mock.tx_accept_total == 65536u);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].tx_count == 1 &&
            g_dev.ports[0].tx_blocked == 0);
    /* 活跃 loop 持续推进未阻塞槽直至 complete */
    for(uint32_t i = 0; i < 3u; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    }
    HS_VIRTIO_TEST_CHECK(g_mock.tx_accept_total == big_len);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].tx_count == 0 &&
            g_dev.ports[0].tx_blocked == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 274);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_captured_len == HS_CONSOLE_TEST_CAP);
    HS_VIRTIO_TEST_CHECK(memcmp(g_mock.tx_captured, &hs_virtio_test_mem_buf[0x10000],
            HS_CONSOLE_TEST_CAP) == 0);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
