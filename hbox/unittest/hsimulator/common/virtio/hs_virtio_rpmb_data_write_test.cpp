#include "hs_virtio_rpmb_test_common.h"

static hs_common_virtio_rpmb_t g_dev;
static hs_vt_env_t g_env;
static hs_rpmb_test_mock_t g_mock;
static hs_common_virtio_rpmb_backend_t g_backend;
static const uint8_t g_key[32] = { 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,
        17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32 };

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
    /* 无密钥 -> NO_AUTH_KEY */
    hs_rpmb_build_data_write(&g_env.mem, 0x8000, 1, 0x10, 3, 0x40, true);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8000, 1024, 0x10000, 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10000 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_NO_AUTH_KEY);
    HS_VIRTIO_TEST_CHECK(g_mock.data_write_calls == 0);
    HS_VIRTIO_TEST_CHECK(setup_key());
    /* 成功 2 帧写 + RESULT_READ，MAC 覆盖两写帧 */
    hs_rpmb_build_data_write(&g_env.mem, 0x8400, 2, 0x20, 0, 0x55, true);
    uint8_t mac[32];
    uint8_t st[32];
    hs_rpmb_mac_state_begin(g_key, st);
    for(uint32_t i = 0; i < 2; i++)
        hs_rpmb_mac_state_update(st, g_env.mem.buf + 0x8400 + i * 512u + 228u, 284u);
    memcpy(mac, st, 32);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x8400 + 512u + 196, mac, 32);
    uint8_t lmac[32];
    /* 置前帧 key_mac 0 */
    memset(lmac, 0, 32);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x8400 + 196, lmac, 32);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8400, 3 * 512, 0x10400, 512);
    const uint8_t *resp = g_env.mem.buf + 0x10400;
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 508) == HS_COMMON_VIRTIO_RPMB_RES_OK);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 510) == HS_COMMON_VIRTIO_RPMB_RESP_DATA_WRITE);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get32be(resp + 500) == 1);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 504) == 0x20);
    HS_VIRTIO_TEST_CHECK(g_mock.counter == 1 && g_mock.data_write_calls == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.data[0x20][0] == 0x55);
    HS_VIRTIO_TEST_CHECK(g_mock.data[0x21][0] == 0x56);
    uint8_t resp_mac[32];
    hs_rpmb_mac_frames(&g_mock, &g_env.mem, 0x10400, 1, resp_mac);
    HS_VIRTIO_TEST_CHECK(memcmp(resp + 196, resp_mac, 32) == 0);
    /* 头字段不一致 -> GENERAL_FAILURE 不执行 */
    hs_rpmb_build_data_write(&g_env.mem, 0x8800, 2, 0x30, 1, 0x66, true);
    hs_rpmb_frame_set(&g_env.mem, 0x8800 + 512u, HS_COMMON_VIRTIO_RPMB_REQ_DATA_WRITE,
            0x31, 2, 1, NULL, NULL);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8800, 3 * 512, 0x10800, 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10800 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE);
    HS_VIRTIO_TEST_CHECK(g_mock.counter == 1);
    /* 前帧 key_mac 非 0 -> AUTH_FAILURE */
    hs_rpmb_build_data_write(&g_env.mem, 0x8c00, 2, 0x30, 1, 0x66, true);
    uint8_t nz[32];
    memset(nz, 0x11, sizeof(nz));
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x8c00 + 196, nz, 32);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8c00, 3 * 512, 0x10c00, 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10c00 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_AUTH_FAILURE);
    /* COUNT_FAILURE */
    hs_rpmb_build_data_write(&g_env.mem, 0x8000, 1, 0x10, 0, 0x40, true);
    hs_rpmb_sign_data_write(&g_mock, &g_env.mem, 0x8000, 1);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8000, 2 * 512, 0x10000, 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10000 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_COUNT_FAILURE);
    /* 超 max_wr_cnt */
    g_mock.cfg.max_wr_cnt = 1; g_dev.config.max_wr_cnt = 1;
    hs_rpmb_build_data_write(&g_env.mem, 0x8400, 2, 0x10, 1, 0x40, true);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8400, 3 * 512, 0x10400, 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10400 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE);
    g_mock.cfg.max_wr_cnt = 0; g_dev.config.max_wr_cnt = 0;
    /* 地址越界 ADDR_FAILURE */
    hs_rpmb_build_data_write(&g_env.mem, 0x8800, 1, 0x200, 1, 0x40, true);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8800, 2 * 512, 0x10800, 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10800 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_ADDR_FAILURE);
    /* 写失败 WRITE_FAILURE 计数不增 */
    g_mock.write_fail = 1;
    hs_rpmb_build_data_write(&g_env.mem, 0x8c00, 1, 0x10, 1, 0x40, true);
    hs_rpmb_sign_data_write(&g_mock, &g_env.mem, 0x8c00, 1);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8c00, 2 * 512, 0x10c00, 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10c00 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_WRITE_FAILURE);
    HS_VIRTIO_TEST_CHECK(g_mock.counter == 1);
    g_mock.write_fail = 0;
    /* 无 RESULT_READ used0 仍执行 */
    hs_rpmb_build_data_write(&g_env.mem, 0x8000, 1, 0x10, 1, 0x40, false);
    hs_rpmb_sign_data_write(&g_mock, &g_env.mem, 0x8000, 1);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8000, 512, 0x10000, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 9) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.counter == 2);
    /* B4：N=0 有 RESULT_READ -> 单帧 GENERAL_FAILURE, used=512, 不执行/不加计数 */
    uint32_t write_calls = g_mock.data_write_calls;
    uint16_t used_idx = hs_vt_q_used_idx(&g_env.mem, 0);
    hs_rpmb_frame_set(&g_env.mem, 0x9000, HS_COMMON_VIRTIO_RPMB_REQ_DATA_WRITE,
            0x10, 0, 2, NULL, NULL);
    hs_rpmb_frame_set(&g_env.mem, 0x9200, HS_COMMON_VIRTIO_RPMB_REQ_RESULT_READ,
            0, 1, 0, NULL, NULL);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x9000, 2 * 512, 0x14000, 512);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == used_idx + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, used_idx) == 512);
    resp = g_env.mem.buf + 0x14000;
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 510) ==
            HS_COMMON_VIRTIO_RPMB_RESP_DATA_WRITE);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 504) == 0x10);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 506) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.counter == 2 && g_mock.data_write_calls == write_calls);
    /* N=0 无 RESULT_READ -> used=0 不执行 */
    used_idx = hs_vt_q_used_idx(&g_env.mem, 0);
    hs_rpmb_frame_set(&g_env.mem, 0x9400, HS_COMMON_VIRTIO_RPMB_REQ_DATA_WRITE,
            0x10, 0, 2, NULL, NULL);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x9400, 512, 0x14400, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == used_idx + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, used_idx) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.counter == 2 && g_mock.data_write_calls == write_calls);
    /* N=0 尾帧 block_count!=1 -> 单帧 GENERAL_FAILURE used=512 */
    used_idx = hs_vt_q_used_idx(&g_env.mem, 0);
    hs_rpmb_frame_set(&g_env.mem, 0x9800, HS_COMMON_VIRTIO_RPMB_REQ_DATA_WRITE,
            0x10, 0, 2, NULL, NULL);
    hs_rpmb_frame_set(&g_env.mem, 0x9a00, HS_COMMON_VIRTIO_RPMB_REQ_RESULT_READ,
            0, 2, 0, NULL, NULL);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x9800, 2 * 512, 0x14800, 512);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, used_idx) == 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x14800 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE);
    HS_VIRTIO_TEST_CHECK(g_mock.counter == 2 && g_mock.data_write_calls == write_calls);
    /* N=0 有 RESULT_READ 无密钥 -> NO_AUTH_KEY 优先 */
    g_mock.key_present = 0;
    used_idx = hs_vt_q_used_idx(&g_env.mem, 0);
    hs_rpmb_frame_set(&g_env.mem, 0x9c00, HS_COMMON_VIRTIO_RPMB_REQ_DATA_WRITE,
            0x10, 0, 2, NULL, NULL);
    hs_rpmb_frame_set(&g_env.mem, 0x9e00, HS_COMMON_VIRTIO_RPMB_REQ_RESULT_READ,
            0, 1, 0, NULL, NULL);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x9c00, 2 * 512, 0x14c00, 512);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, used_idx) == 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x14c00 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_NO_AUTH_KEY);
    g_mock.key_present = 1;
    hs_common_virtio_rpmb_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
