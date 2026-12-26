#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
             HS_COMMON_VIRTIO_NET_F_CTRL_RX});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_CTRL_RX}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 1, 8));
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    uint8_t hdr[32]; uint8_t payload[32]; memset(payload, 0x22, sizeof(payload));
    hs_net_make_tx_hdr(hdr, false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    uint32_t used = 0;
    HS_VIRTIO_TEST_CHECK(hs_net_publish_tx(&g_dev, &g_env.mem, 1, hdr, 12, payload, 32, &used));
    g_mock.tx_result = HS_COMMON_VIRTIO_NET_TX_PENDING;
    HS_VIRTIO_TEST_CHECK(hs_net_publish_tx(&g_dev, &g_env.mem, 1, hdr, 12, payload, 32, &used));
    HS_VIRTIO_TEST_CHECK(g_mock.last_token != 0);
    uint8_t buf[16];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_tx_read_locked(&g_dev, g_mock.last_token, 0, buf, 8));
    uint8_t one = 1, ack, res[8]; uint32_t rlen;
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 0, 0, &one, 1, 8,
            &ack, res, &rlen, &used));
    /* 公共事件 API 自锁/解锁/外层 IRQ flush，无嵌套 */
    uint32_t calls_before = g_env.lock.lock_calls;
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 3u);
    g_env.irq.calls = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_link_event(&g_dev, false));
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls > calls_before);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == g_env.lock.unlock_calls);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_errors == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.irq_in_lock == 0);
    HS_VIRTIO_TEST_CHECK(g_env.irq.calls > 0);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
