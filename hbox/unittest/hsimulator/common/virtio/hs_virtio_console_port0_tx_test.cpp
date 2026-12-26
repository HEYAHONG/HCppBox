#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static bool init_dev(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend, 0, 1, 80, 24);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 1, 4));
    return true;
}
static void publish_tx(uint32_t desc_idx, uint64_t addr, uint32_t len)
{
    uint8_t tmp[512];
    for(uint32_t i = 0; i < len && i < sizeof(tmp); i++) tmp[i] = (uint8_t)('a' + (i % 26u));
    hs_virtio_test_mem_store_bytes(&g_env.mem, addr, tmp, len);
    hs_console_publish(&g_mock, &g_dev, 1, desc_idx, addr, len, false, 0, 0);
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev());
    /* 正常多缓冲 FIFO */
    publish_tx(0, 0x10000, 12);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1 && g_mock.tx_accept_total == 12);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_captured_len == 12 && g_mock.tx_captured[0] == 'a');
    /* 空缓冲直接完成 */
    uint32_t calls = g_mock.tx_calls;
    publish_tx(1, 0x10100, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == calls);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 1) == 2);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 1) == 0);
    /* 0 阻塞 + port_writable 重试 */
    g_mock.tx_calls = g_mock.tx_accept_total = g_mock.tx_captured_len = 0;
    g_mock.tx_return_mode = 1;
    uint8_t d2[16]; for(uint32_t i = 0; i < 16; i++) d2[i] = (uint8_t)i;
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10200, d2, 16);
    hs_console_publish(&g_mock, &g_dev, 1, 2, 0x10200, 16, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 1) == 2); /* 未完成 */
    /* loop 不新 pop：发布但未 notify 的缓冲 */
    uint8_t d3[8] = {9,8,7,6,5,4,3,2};
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10300, d3, 8);
    uint32_t slot = 0, next = 0, used_slot = 0;
    hs_console_q_slot_next(&g_dev, 1, &slot, &next, &used_slot);
    hs_vt_split_desc(&g_env.mem, hs_vt_q_base(1,0), 3, 0x10300, 8, 0, 0);
    hs_vt_split_publish(&g_env.mem, hs_vt_q_base(1,1), hs_vt_q_base(1,2), slot, 3, (uint16_t)next);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1); /* 被阻塞且不新 pop */
    g_mock.tx_return_mode = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_writable(&g_dev, 0));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_accept_total == 16);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 1) == 3);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 1) == 0);
    /* 部分接受后继续剩余，跨 chunk */
    g_mock.tx_calls = g_mock.tx_accept_total = g_mock.tx_captured_len = 0;
    publish_tx(0, 0x10400, 12);
    hs_vt_notify(&g_dev.base, 1); /* 先处理未 notify 的 d3(8B)以及新 12B? ring FIFO 当前 d3 held + new */
    uint32_t used_after = hs_console_used_idx(&g_dev, 1);
    HS_VIRTIO_TEST_CHECK(used_after >= 4);
    /* 清理后统一测试大包部分接受 */
    hs_common_virtio_console_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(init_dev());
    g_mock.tx_return_mode = 2;
    g_mock.tx_partial_bytes = 100;
    const uint32_t big_len = 300;
    uint8_t big[300]; for(uint32_t i = 0; i < big_len; i++) big[i] = (uint8_t)(i * 3u + 1u);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x11000, big, big_len);
    hs_console_publish(&g_mock, &g_dev, 1, 0, 0x11000, big_len, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_accept_total == 100);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 1) == 0);
    g_mock.tx_return_mode = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_port_writable(&g_dev, 0));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_accept_total == big_len);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_captured_len == big_len);
    HS_VIRTIO_TEST_CHECK(memcmp(g_mock.tx_captured, big, big_len) == 0);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 1) == 0);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
