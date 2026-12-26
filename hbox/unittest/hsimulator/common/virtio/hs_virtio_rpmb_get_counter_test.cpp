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
    uint8_t nonce[16];
    for(uint32_t i = 0; i < 16; i++) nonce[i] = (uint8_t)(0x30 + i);
    /* 无密钥优先于 block_count!=1 */
    hs_rpmb_frame_set(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_RPMB_REQ_GET_WRITE_COUNTER,
            0, 2, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8000, 512, 0x10000, 512);
    const uint8_t *resp = g_env.mem.buf + 0x10000;
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 508) == HS_COMMON_VIRTIO_RPMB_RES_NO_AUTH_KEY);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 510) == HS_COMMON_VIRTIO_RPMB_RESP_GET_COUNTER);
    HS_VIRTIO_TEST_CHECK(memcmp(resp + 484, nonce, 16) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 512);
    /* 有密钥 block_count!=1 -> GENERAL_FAILURE */
    hs_rpmb_program_key_simple(&g_dev, &g_env, &g_mock, g_key);
    g_mock.counter = 0x11223344;
    hs_rpmb_frame_set(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_RPMB_REQ_GET_WRITE_COUNTER,
            0, 2, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8400, 512, 0x10400, 512);
    resp = g_env.mem.buf + 0x10400;
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 508) == HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE);
    /* 成功响应字段/MAC */
    hs_rpmb_frame_set(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_RPMB_REQ_GET_WRITE_COUNTER,
            0, 1, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8800, 512, 0x10800, 512);
    resp = g_env.mem.buf + 0x10800;
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 508) == HS_COMMON_VIRTIO_RPMB_RES_OK);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get32be(resp + 500) == 0x11223344);
    HS_VIRTIO_TEST_CHECK(memcmp(resp + 484, nonce, 16) == 0);
    uint8_t mac[32];
    hs_rpmb_mac_frames(&g_mock, &g_env.mem, 0x10800, 1, mac);
    HS_VIRTIO_TEST_CHECK(memcmp(resp + 196, mac, 32) == 0);
    HS_VIRTIO_TEST_CHECK(resp[0] == 0 && resp[228] == 0 && resp[504] == 0 && resp[506] == 0);
    hs_common_virtio_rpmb_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
