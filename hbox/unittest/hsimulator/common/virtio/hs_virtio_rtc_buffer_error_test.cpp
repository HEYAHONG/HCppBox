#include "hs_virtio_rtc_test_common.h"

static hs_common_virtio_rtc_t g_dev;
static hs_vt_env_t g_env;
static hs_rtc_test_mock_t g_mock;
static hs_common_virtio_rtc_backend_t g_backend;
static uint16_t g_idx;

static bool send_raw(uint16_t msg_type, uint16_t clock_id, uint32_t out_len,
        uint32_t in_len, uint8_t expect_status, uint32_t expect_used)
{
    hs_rtc_req_opt_t opt;
    memset(&opt, 0, sizeof(opt));
    opt.msg_type = msg_type;
    opt.clock_id = clock_id;
    opt.out_addr = 0x10000;
    opt.in_addr = 0x10100;
    opt.out_len = out_len;
    opt.in_len = in_len;
    hs_virtio_test_mem_store_u8(&g_env.mem, opt.in_addr, 0xaa);
    hs_virtio_test_mem_store_u8(&g_env.mem, opt.in_addr + 20, 0xbb);
    hs_rtc_make_req(&g_env.mem, (uint16_t)(g_idx % 4u), (uint16_t)(g_idx + 1u), &opt);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    g_idx++;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == g_idx);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, (g_idx - 1u) % 4u) ==
            expect_used);
    if(expect_used > 0)
    {
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, opt.in_addr) ==
                expect_status);
    }
    return true;
}

static bool run(void)
{
    g_idx = 0;
    hs_common_virtio_rtc_clock_info_t clocks[1];
    hs_rtc_set_clock(&clocks[0], HS_COMMON_VIRTIO_RTC_CLOCK_UTC, 0, 1, 0);
    HS_VIRTIO_TEST_CHECK(hs_rtc_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            clocks, 1) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    g_mock.read_val[0] = 42;

    /* 额外空间忽略 + 保留字节全零 */
    HS_VIRTIO_TEST_CHECK(send_raw(0x0001u, 0, 24, 32, 0, 16));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u64(&g_env.mem, 0x10108) == 42);
    for(uint32_t k = 1; k < 8; k++)
    {
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100 + k) == 0);
    }
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10114) == 0xbb);
    uint32_t calls = g_mock.read_calls;

    /* out 不足请求大小 -> EINVAL head used8 */
    HS_VIRTIO_TEST_CHECK(send_raw(0x0001u, 0, 8, 16, HS_COMMON_VIRTIO_RTC_S_EINVAL, 8));
    HS_VIRTIO_TEST_CHECK(g_mock.read_calls == calls);
    /* out<8，in>=8 -> EINVAL head used8 */
    HS_VIRTIO_TEST_CHECK(send_raw(0x0001u, 0, 4, 8, HS_COMMON_VIRTIO_RTC_S_EINVAL, 8));
    /* in 1..7 -> 单字节 EINVAL used1 */
    HS_VIRTIO_TEST_CHECK(send_raw(0x0001u, 0, 16, 4, HS_COMMON_VIRTIO_RTC_S_EINVAL, 1));
    /* in 8 但小于完整响应 -> EINVAL head used8 */
    HS_VIRTIO_TEST_CHECK(send_raw(0x0001u, 0, 16, 8, HS_COMMON_VIRTIO_RTC_S_EINVAL, 8));
    /* in_len==0 不写 status，used0 has_write=false */
    HS_VIRTIO_TEST_CHECK(send_raw(0x0001u, 0, 16, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(g_mock.read_calls == calls);
    /* 未知 msg_type -> EOPNOTSUPP used8 */
    HS_VIRTIO_TEST_CHECK(send_raw(0x9999u, 0, 8, 16,
            HS_COMMON_VIRTIO_RTC_S_EOPNOTSUPP, 8));
    for(uint32_t k = 1; k < 8; k++)
    {
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100 + k) == 0);
    }
    /* 未知类型 + in<8 -> 缓冲优先 EINVAL used1 */
    HS_VIRTIO_TEST_CHECK(send_raw(0x9999u, 0, 8, 4, HS_COMMON_VIRTIO_RTC_S_EINVAL, 1));
    /* alarm 未协商 + 缓冲不足先命中缓冲 EINVAL */
    HS_VIRTIO_TEST_CHECK(send_raw(0x1003u, 0, 16, 4, HS_COMMON_VIRTIO_RTC_S_EINVAL, 1));
    HS_VIRTIO_TEST_CHECK(send_raw(0x1003u, 0, 16, 24, HS_COMMON_VIRTIO_RTC_S_ENODEV, 8));
    /* clock 无效但 in<8 仍先命中缓冲 EINVAL */
    HS_VIRTIO_TEST_CHECK(send_raw(0x0001u, 5, 16, 4, HS_COMMON_VIRTIO_RTC_S_EINVAL, 1));
    /* 正常 READ 时 alarm 请求无额外空间修改 */
    HS_VIRTIO_TEST_CHECK(send_raw(0x0001u, 0, 16, 16, 0, 16));
    HS_VIRTIO_TEST_CHECK(g_mock.read_calls == calls + 1);
    hs_common_virtio_rtc_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
