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
    /* block_count!=1 带尾帧 -> GENERAL_FAILURE 不编程 */
    hs_rpmb_frame_set(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_RPMB_REQ_PROGRAM_KEY,
            0, 2, 0, NULL, NULL);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x8000 + 196, g_key, 32);
    hs_rpmb_frame_set(&g_env.mem, 0x8200, HS_COMMON_VIRTIO_RPMB_REQ_RESULT_READ,
            0, 1, 0, NULL, NULL);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8000, 1024, 0x10000, 512);
    HS_VIRTIO_TEST_CHECK(g_mock.key_program_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10000 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE);
    /* 成功编程 + RESULT_READ */
    hs_rpmb_frame_set(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_RPMB_REQ_PROGRAM_KEY,
            0, 1, 0, NULL, NULL);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x8400 + 196, g_key, 32);
    hs_rpmb_frame_set(&g_env.mem, 0x8600, HS_COMMON_VIRTIO_RPMB_REQ_RESULT_READ,
            0, 1, 0, NULL, NULL);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8400, 1024, 0x10400, 512);
    HS_VIRTIO_TEST_CHECK(g_mock.key_program_calls == 1 && g_mock.key_present == 1);
    const uint8_t *resp = g_env.mem.buf + 0x10400;
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 508) == HS_COMMON_VIRTIO_RPMB_RES_OK);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 510) == HS_COMMON_VIRTIO_RPMB_RESP_PROGRAM_KEY);
    uint8_t mac[32];
    hs_rpmb_mac_frames(&g_mock, &g_env.mem, 0x10400, 1, mac);
    HS_VIRTIO_TEST_CHECK(memcmp(resp + 196, mac, 32) == 0);
    /* 已有密钥再编程 -> WRITE_FAILURE 不改密钥 */
    uint8_t key2[32];
    memset(key2, 0x77, sizeof(key2));
    hs_rpmb_frame_set(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_RPMB_REQ_PROGRAM_KEY,
            0, 1, 0, NULL, NULL);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x8800 + 196, key2, 32);
    hs_rpmb_frame_set(&g_env.mem, 0x8a00, HS_COMMON_VIRTIO_RPMB_REQ_RESULT_READ,
            0, 1, 0, NULL, NULL);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8800, 1024, 0x10800, 512);
    resp = g_env.mem.buf + 0x10800;
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 508) == HS_COMMON_VIRTIO_RPMB_RES_WRITE_FAILURE);
    HS_VIRTIO_TEST_CHECK(memcmp(g_mock.key, g_key, 32) == 0);
    /* 无 RESULT_READ 无响应 used0，仍执行 */
    hs_rpmb_frame_set(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_RPMB_REQ_PROGRAM_KEY,
            0, 1, 0, NULL, NULL);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8000, 512, 0x10000, 512);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 3) == 0);
    /* 尾帧 block_count!=1 -> 失败不执行 */
    g_mock.key_present = 0;
    hs_rpmb_frame_set(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_RPMB_REQ_PROGRAM_KEY,
            0, 1, 0, NULL, NULL);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x8c00 + 196, g_key, 32);
    hs_rpmb_frame_set(&g_env.mem, 0x8e00, HS_COMMON_VIRTIO_RPMB_REQ_RESULT_READ,
            0, 2, 0, NULL, NULL);
    uint32_t calls = g_mock.key_program_calls;
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8c00, 1024, 0x10c00, 512);
    HS_VIRTIO_TEST_CHECK(g_mock.key_program_calls == calls);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10c00 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE);
    hs_common_virtio_rpmb_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
