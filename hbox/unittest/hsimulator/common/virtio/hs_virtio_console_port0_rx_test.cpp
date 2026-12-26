#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static bool init_dev(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend, 0, 1, 80, 24);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 0, 4));
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev());
    const uint8_t data[6] = {1,2,3,4,5,6};
    uint8_t rd[64];
    /* 无槽不 poll/不丢 */
    hs_console_add_rx(&g_mock, 0, data, 6);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_total == 0);
    /* 预取 held 槽后 loop 写入 */
    hs_console_publish(&g_mock, &g_dev, 0, 0, 0x11000, 64, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_poll_calls >= 1);
    HS_VIRTIO_TEST_CHECK(g_mock.rx_consume_total == 6);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 0) == 6);
    hs_virtio_test_mem_load_bytes(&g_env.mem, 0x11000, rd, 6);
    HS_VIRTIO_TEST_CHECK(memcmp(rd, data, 6) == 0);
    /* 跨槽部分消费 */
    hs_console_add_rx(&g_mock, 0, data, 6);
    hs_console_publish(&g_mock, &g_dev, 0, 1, 0x11100, 3, true, 0, 0);
    hs_console_publish(&g_mock, &g_dev, 0, 2, 0x11200, 8, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 0) == 3);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&g_dev.base, 0);
    uint32_t used_len_prev2 = hs_vt_split_used_len(&g_env.mem, hs_vt_q_base(0,2), (hs_console_used_idx(&g_dev,0)-2)%q->size);
    uint32_t used_len_prev1 = hs_vt_split_used_len(&g_env.mem, hs_vt_q_base(0,2), (hs_console_used_idx(&g_dev,0)-1)%q->size);
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(used_len_prev2 == 3);
    HS_VIRTIO_TEST_CHECK(used_len_prev1 == 3);
    hs_virtio_test_mem_load_bytes(&g_env.mem, 0x11100, rd, 3);
    HS_VIRTIO_TEST_CHECK(rd[0] == 1 && rd[2] == 3);
    hs_virtio_test_mem_load_bytes(&g_env.mem, 0x11200, rd, 3);
    HS_VIRTIO_TEST_CHECK(rd[0] == 4 && rd[2] == 6);
    hs_common_virtio_console_deinit(&g_dev);

    /* 空 writable 链 invalid 跳过 used0 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    hs_console_publish(&g_mock, &g_dev, 0, 0, 0x11000, 0, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 0) == 0);
    /* 无数据时 poll 返回0，buffer 保留供后续数据 */
    hs_console_publish(&g_mock, &g_dev, 0, 1, 0x11100, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 0) == 1);
    hs_console_add_rx(&g_mock, 0, data, 6);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 0) == 6);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
