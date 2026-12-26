#include "hs_virtio_balloon_test_common.h"

static hs_common_virtio_balloon_t g_dev;
static hs_vt_env_t g_env;
static hs_balloon_test_mock_t g_mock;
static hs_common_virtio_balloon_backend_t g_backend;
static uint16_t g_idx;

static void put_stat(hs_virtio_test_mem_t *m, uint64_t addr, uint16_t tag,
        uint64_t val, bool legacy)
{
    uint8_t b[10];
    hs_common_virtio_encode_u16(b, tag, legacy);
    hs_common_virtio_encode_u64(b + 2, val, legacy);
    hs_virtio_test_mem_store_bytes(m, addr, b, sizeof(b));
}

static void publish_stats(uint64_t addr, uint32_t len, uint16_t slot, uint16_t new_idx,
        bool split)
{
    if(!split)
    {
        hs_vt_split_desc(&g_env.mem, HS_VT_Q2_DESC, 0, addr, len, 0, 0);
    }
    else
    {
        hs_vt_split_desc(&g_env.mem, HS_VT_Q2_DESC, 0, addr, 7,
                HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
        hs_vt_split_desc(&g_env.mem, HS_VT_Q2_DESC, 1, addr + 7, len - 7, 0, 0);
    }
    hs_vt_q_split_publish(&g_env.mem, 2, slot, 0, new_idx);
}

static bool run(void)
{
    g_idx = 0;
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            1u << 1, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 4) != NULL);

    /* 10B packed 项、未知 tag 忽略、尾部不足10忽略 */
    put_stat(&g_env.mem, 0x10000, 0, 0x1122334455667788ULL, false);
    put_stat(&g_env.mem, 0x1000a, 10, 0xaaULL, false);
    put_stat(&g_env.mem, 0x10014, 9, 0x55ULL, false);
    publish_stats(0x10000, 35, 0, 1, false);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_begin_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_begin_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_commit_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_tag_calls == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_tags[0] == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_vals[0] == 0x1122334455667788ULL);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_tags[1] == 9);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_vals[1] == 0x55ULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 0);
    /* 请求统计完成 retained used0 false */
    hs_common_virtio_balloon_request_stats(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_requested == 0);

    /* 重复 tag 顺序、未知忽略、多描述符链 */
    put_stat(&g_env.mem, 0x10100, 1, 0x11, false);
    put_stat(&g_env.mem, 0x1010a, 1, 0x22, false);
    put_stat(&g_env.mem, 0x10114, 11, 0x33, false);
    put_stat(&g_env.mem, 0x1011e, 7, 0x44, false);
    put_stat(&g_env.mem, 0x10128, 9, 0x55, false);
    publish_stats(0x10100, 50, 1, 2, true);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_begin_calls == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_tag_calls == 6);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_tags[2] == 1 && g_mock.stats_vals[2] == 0x11);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_tags[3] == 1 && g_mock.stats_vals[3] == 0x22);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_tags[4] == 7 && g_mock.stats_vals[4] == 0x44);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_tags[5] == 9 && g_mock.stats_vals[5] == 0x55);
    hs_common_virtio_balloon_request_stats(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 2);
    hs_common_virtio_balloon_deinit(&g_dev);

    /* legacy 首缓冲忽略，仅一次；后续 native 端序解析 */
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 1,
            1u << 1, false, false) == HS_COMMON_VIRTIO_OK);
    hs_vt_legacy_guest_features(&g_dev.base, 1u << HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ);
    hs_common_virtio_queue_t *q = hs_vt_queue_setup_legacy(&g_dev.base, 2, 4, 3, 0, 4096);
    HS_VIRTIO_TEST_CHECK(q != NULL);
    put_stat(&g_env.mem, 0x10200, 0, 0x77, true);
    put_stat(&g_env.mem, 0x1020a, 1, 0x88, true);
    hs_vt_split_desc(&g_env.mem, q->desc_addr, 0, 0x10200, 20, 0, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, q->driver_addr + 4, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, q->driver_addr + 2, 1);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_first_done == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_begin_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_tag_calls == 0);
    /* 第二缓冲 normal 解析 native */
    put_stat(&g_env.mem, 0x10200, 4, 0x123456789aULL, true);
    put_stat(&g_env.mem, 0x1020a, 5, 0xbcULL, true);
    hs_vt_split_desc(&g_env.mem, q->desc_addr, 0, 0x10200, 20, 0, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, q->driver_addr + 4, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, q->driver_addr + 2, 2);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, q->device_addr + 2) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, q->device_addr + 4 + 8) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.stats_retained_valid == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_begin_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_tag_calls == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_tags[0] == 4);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_vals[0] == 0x123456789aULL);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_tags[1] == 5);
    HS_VIRTIO_TEST_CHECK(g_mock.stats_vals[1] == 0xbcULL);
    hs_common_virtio_balloon_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
