#include "hs_virtio_rtc_test_common.h"

static hs_common_virtio_rtc_t g_dev;
static hs_vt_env_t g_env;
static hs_rtc_test_mock_t g_mock;
static hs_common_virtio_rtc_backend_t g_backend;
static uint16_t g_idx;

static bool send_read(uint16_t clock_id, uint8_t expect_status)
{
    hs_rtc_req_opt_t opt;
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = 0x0001u;
    opt.clock_id = clock_id;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = 16;
    opt.in_len = 16;
    hs_rtc_make_req(&g_env.mem, (uint16_t)(g_idx % 4u), (uint16_t)(g_idx + 1u), &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    g_idx++;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, opt.in_addr) ==
            expect_status);
    return true;
}

static bool run(void)
{
    g_idx = 0;
    hs_common_virtio_rtc_clock_info_t clocks[2];
    hs_rtc_set_clock(&clocks[0], HS_COMMON_VIRTIO_RTC_CLOCK_UTC, 0, 0, 0);
    hs_rtc_set_clock(&clocks[1], HS_COMMON_VIRTIO_RTC_CLOCK_MONOTONIC, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, 2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);

    g_mock.read_val[0] = 123456789u;
    HS_VIRTIO_TEST_CHECK(send_read(0, 0));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10108) == 123456789u);
    HS_VIRTIO_TEST_CHECK(g_mock.last_clock == 0);
    uint32_t calls = g_mock.read_calls;
    HS_VIRTIO_TEST_CHECK(send_read(5, HS_COMMON_VIRTIO_RTC_S_ENODEV));
    HS_VIRTIO_TEST_CHECK(g_mock.read_calls == calls);

    /* MONOTONIC 单调回退取上次值，允许相等 */
    g_mock.read_val[1] = 5000;
    HS_VIRTIO_TEST_CHECK(send_read(1, 0));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10108) == 5000);
    g_mock.read_val[1] = 4000;
    HS_VIRTIO_TEST_CHECK(send_read(1, 0));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10108) == 5000);
    g_mock.read_val[1] = 5000;
    HS_VIRTIO_TEST_CHECK(send_read(1, 0));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10108) == 5000);
    g_mock.read_val[1] = 6000;
    HS_VIRTIO_TEST_CHECK(send_read(1, 0));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10108) == 6000);

    /* 同钟多请求按 avail 顺序处理并 used FIFO */
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_AVAIL + 2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_USED + 2, 0);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    g_mock.read_val[0] = 100;
    uint8_t req1[16], req2[16];
    memset(req1, 0, sizeof(req1));
    hs_common_virtio_encode_u16(req1, 0x0001u, false);
    hs_common_virtio_encode_u16(req1 + 8, 0, false);
    memcpy(req2, req1, sizeof(req2));
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10000, req1, 16);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10020, req2, 16);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x10000, 16,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 1, 0x10100, 16,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 2, 0x10020, 16,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 3);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 3, 0x10200, 16,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 0, 0, 1);
    hs_vt_q_split_publish(&g_env.mem, 0, 1, 2, 2);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_id(&g_env.mem, 0, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_id(&g_env.mem, 0, 1) == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10108) == 100);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10208) == 100);

    /* 多描述符 out/in */
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_AVAIL + 2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_USED + 2, 0);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 8) != NULL);
    g_mock.read_val[0] = 777;
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10000, req1, 16);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x10000, 8,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 1, 0x10008, 8,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 2);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 2, 0x10100, 8,
            HS_COMMON_VIRTIO_DESC_F_WRITE | HS_COMMON_VIRTIO_DESC_F_NEXT, 3);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 3, 0x10108, 8,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 16);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10108) == 777);
    hs_common_virtio_rtc_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
