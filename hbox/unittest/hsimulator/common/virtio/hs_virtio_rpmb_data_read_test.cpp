#include "hs_virtio_rpmb_test_common.h"

static hs_common_virtio_rpmb_t g_dev;
static hs_vt_env_t g_env;
static hs_rpmb_test_mock_t g_mock;
static hs_common_virtio_rpmb_backend_t g_backend;
static const uint8_t g_key[32] = { 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,
        17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32 };
static uint32_t g_fail_read_at;
static uint32_t g_read_calls;
static bool hs_rpmb_test_fail_read(hs_common_virtio_rpmb_t *dev,
        uint16_t addr, uint8_t data[256])
{
    g_read_calls++;
    if(g_fail_read_at != 0 && g_read_calls == g_fail_read_at)
    {
        return false;
    }
    return hs_rpmb_mock_data_read_block(dev, addr, data);
}

static bool setup_v2(void)
{
    if(hs_rpmb_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) != HS_COMMON_VIRTIO_OK) return false;
    return hs_rpmb_ready(&g_dev, &g_env);
}
static bool setup_key(void)
{
    if(!setup_v2()) return false;
    hs_rpmb_program_key_simple(&g_dev, &g_env, &g_mock, g_key);
    return g_mock.key_present == 1;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_v2());
    uint8_t nonce[16];
    for(uint32_t i = 0; i < 16; i++) nonce[i] = (uint8_t)(0x50 + i);
    /* 无密钥 -> NO_AUTH_KEY 多帧 数据全0 */
    hs_rpmb_frame_set(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_RPMB_REQ_DATA_READ,
            0x10, 2, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8000, 512, 0x10000, 2 * 512);
    const uint8_t *resp = g_env.mem.buf + 0x10000;
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 508) == HS_COMMON_VIRTIO_RPMB_RES_NO_AUTH_KEY);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 1024);
    HS_VIRTIO_TEST_CHECK(resp[228] == 0 && resp[196] == 0 && resp[512 + 196] == 0);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 504) == 0x10);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 506) == 2);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 512 + 504) == 0x10);
    /* 编程密钥并写数据 */
    g_mock.key_present = 0;
    hs_rpmb_program_key_simple(&g_dev, &g_env, &g_mock, g_key);
    for(uint32_t b = 0; b < 3; b++)
        for(uint32_t j = 0; j < 256; j++)
            g_mock.data[0x20 + b][j] = (uint8_t)(b * 17 + j);
    g_mock.counter = 9;
    hs_rpmb_frame_set(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_RPMB_REQ_DATA_READ,
            0x20, 2, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8400, 512, 0x10400, 2 * 512);
    resp = g_env.mem.buf + 0x10400;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 2) == 1024);
    for(uint32_t f = 0; f < 2; f++)
    {
        const uint8_t *fr = resp + f * 512u;
        HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(fr + 508) == HS_COMMON_VIRTIO_RPMB_RES_OK);
        HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(fr + 510) == HS_COMMON_VIRTIO_RPMB_RESP_DATA_READ);
        HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(fr + 504) == 0x20);
        HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(fr + 506) == 2);
        HS_VIRTIO_TEST_CHECK(hs_rpmb_get32be(fr + 500) == 9);
        HS_VIRTIO_TEST_CHECK(memcmp(fr + 484, nonce, 16) == 0);
        for(uint32_t j = 0; j < 256; j++)
            HS_VIRTIO_TEST_CHECK(fr[228 + j] == g_mock.data[0x20 + f][j]);
    }
    uint8_t zeros[32];
    memset(zeros, 0, 32);
    HS_VIRTIO_TEST_CHECK(memcmp(resp + 196, zeros, 32) == 0);
    uint8_t mac[32];
    hs_rpmb_mac_frames(&g_mock, &g_env.mem, 0x10400, 2, mac);
    HS_VIRTIO_TEST_CHECK(memcmp(resp + 512 + 196, mac, 32) == 0);
    /* N=0 -> 单错误帧 used512 */
    hs_rpmb_frame_set(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_RPMB_REQ_DATA_READ,
            0x20, 0, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8800, 512, 0x10800, 512);
    resp = g_env.mem.buf + 0x10800;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 3) == 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 508) == HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 506) == 0);
    /* 超 max_rd_cnt */
    g_mock.cfg.max_rd_cnt = 1; g_dev.config.max_rd_cnt = 1;
    hs_rpmb_frame_set(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_RPMB_REQ_DATA_READ,
            0x20, 2, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8c00, 512, 0x10c00, 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10c00 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE);
    g_mock.cfg.max_rd_cnt = 0; g_dev.config.max_rd_cnt = 0;
    /* 地址越界：N=2 且可写足够（2 帧） */
    hs_rpmb_frame_set(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_RPMB_REQ_DATA_READ,
            0x1ff, 2, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8000, 512, 0x10000, 2 * 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10000 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_ADDR_FAILURE);
    /* 读失败不泄漏数据：单帧 N=1 READ_FAILURE data 0 */
    g_mock.fail_block = 0x21;
    hs_rpmb_frame_set(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_RPMB_REQ_DATA_READ,
            0x21, 1, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8400, 512, 0x10400, 512);
    resp = g_env.mem.buf + 0x10400;
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 508) == HS_COMMON_VIRTIO_RPMB_RES_READ_FAILURE);
    HS_VIRTIO_TEST_CHECK(resp[228] == 0);
    hs_rpmb_mac_one(&g_mock, resp, mac);
    HS_VIRTIO_TEST_CHECK(memcmp(resp + 196, mac, 32) == 0);
    g_mock.fail_block = 0;
    /* wlen<512 -> used0 不写 */
    hs_rpmb_frame_set(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_RPMB_REQ_DATA_READ,
            0x20, 1, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8800, 512, 0x10800, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 7) == 0);
    /* B2：N 合法但可写缓冲不足 -> 单帧 GENERAL_FAILURE（不可伪报 OK） */
    hs_rpmb_frame_set(&g_env.mem, 0x9000, HS_COMMON_VIRTIO_RPMB_REQ_DATA_READ,
            0x20, 2, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x9000, 512, 0x12000, 512);
    resp = g_env.mem.buf + 0x12000;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 8) == 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 506) == 0);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 504) == 0x20);
    HS_VIRTIO_TEST_CHECK(memcmp(resp + 484, nonce, 16) == 0);
    HS_VIRTIO_TEST_CHECK(resp[228] == 0);
    hs_rpmb_mac_one(&g_mock, resp, mac);
    HS_VIRTIO_TEST_CHECK(memcmp(resp + 196, mac, 32) == 0);
    hs_rpmb_frame_set(&g_env.mem, 0x9400, HS_COMMON_VIRTIO_RPMB_REQ_DATA_READ,
            0x20, 3, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x9400, 512, 0x12400, 1024);
    resp = g_env.mem.buf + 0x12400;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 9) == 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE);
    /* B3：读取在正式构造轮次失败（第 2 次后端读失败）不得混合成功/失败帧或泄漏数据 */
    g_dev.backend_copy.data_read_block = hs_rpmb_test_fail_read;
    g_fail_read_at = 2;
    g_read_calls = 0;
    hs_rpmb_frame_set(&g_env.mem, 0x9800, HS_COMMON_VIRTIO_RPMB_REQ_DATA_READ,
            0x20, 2, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x9800, 512, 0x14000, 2 * 512);
    resp = g_env.mem.buf + 0x14000;
    HS_VIRTIO_TEST_CHECK(g_read_calls == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 10) == 1024);
    for(uint32_t f = 0; f < 2; f++)
    {
        const uint8_t *fr = resp + f * 512u;
        HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(fr + 508) ==
                HS_COMMON_VIRTIO_RPMB_RES_READ_FAILURE);
        HS_VIRTIO_TEST_CHECK(fr[228] == 0);
    }
    HS_VIRTIO_TEST_CHECK(resp[196] == 0);
    hs_rpmb_mac_frames(&g_mock, &g_env.mem, 0x14000, 2, mac);
    HS_VIRTIO_TEST_CHECK(memcmp(resp + 512 + 196, mac, 32) == 0);
    g_fail_read_at = 0;
    g_dev.backend_copy.data_read_block = hs_rpmb_mock_data_read_block;
    hs_common_virtio_rpmb_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
