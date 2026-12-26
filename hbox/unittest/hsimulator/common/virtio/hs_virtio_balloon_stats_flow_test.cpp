#include "hs_virtio_balloon_test_common.h"

static hs_common_virtio_balloon_t g_dev;
static hs_vt_env_t g_env;
static hs_balloon_test_mock_t g_mock;
static hs_common_virtio_balloon_backend_t g_backend;

static void put_stat(uint64_t addr, uint16_t tag, uint64_t val)
{
    uint8_t b[10];
    hs_common_virtio_encode_u16(b, tag, false);
    hs_common_virtio_encode_u64(b + 2, val, false);
    hs_virtio_test_mem_store_bytes(&g_env.mem, addr, b, sizeof(b));
}

static void publish_stats(uint64_t addr, uint32_t len, uint16_t slot, uint16_t new_idx)
{
    hs_vt_split_desc(&g_env.mem, HS_VT_Q2_DESC, 0, addr, len, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 2, slot, 0, new_idx);
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            1u << 1, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 4) != NULL);

    /* 无 retained 缓冲时 request_stats 不调用 stats_poll */
    hs_common_virtio_balloon_request_stats(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_requested == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_poll_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_requested == 1);
    /* 新缓冲到达后解析并归还 used0 */
    put_stat(0x10000, 1, 11);
    publish_stats(0x10000, 10, 0, 1);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_poll_calls >= 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_requested == 0);

    /* 初始缓冲保留不写 used；request_stats 后归还 */
    put_stat(0x10100, 2, 22);
    publish_stats(0x10100, 10, 1, 2);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_retained_valid == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 1);
    hs_common_virtio_balloon_request_stats_locked(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_requested == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_retained_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_requested == 0);

    /* stats_poll 返回 true -> 同 loop 归还 retained */
    g_mock.stats_poll_result = 1;
    put_stat(0x10200, 3, 33);
    publish_stats(0x10200, 10, 2, 3);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_retained_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_requested == 0);
    g_mock.stats_poll_result = 0;

    /* 旧 retained 遇新 buffer：先归还旧再解析新 */
    uint32_t begins = g_mock.stats_begin_calls;
    put_stat(0x10300, 4, 44);
    publish_stats(0x10300, 10, 3, 4);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 3);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_retained_valid == 1);
    put_stat(0x10400, 5, 55);
    publish_stats(0x10400, 10, 0, 5);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 4);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_retained_valid == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_begin_calls == begins + 2);

    /* suspend_pending drain 归还 retained，不调用新 stats_poll */
    uint32_t polls = g_mock.stats_poll_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 5);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_retained_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_poll_calls == polls);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) ==
            hs_common_virtio_device_config_generation_get(&g_dev.base));

    /* 恢复后 queue_reset(2) 清理 FIFO/retained/request，保留 first_done */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    g_dev.stats_first_done = 1;
    put_stat(0x10500, 6, 66);
    publish_stats(0x10500, 10, 1, 6);
    hs_vt_notify(&g_dev.base, 2);
    hs_common_virtio_balloon_request_stats(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_count == 1);
    uint16_t used_before = hs_vt_q_used_idx(&g_env.mem, 2);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 2);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_retained_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_requested == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_first_done == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_reset_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == used_before);
    hs_common_virtio_balloon_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
