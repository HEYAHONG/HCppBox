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
static void put_key_mac_frame(uint64_t addr, const uint8_t *data)
{
    hs_virtio_test_mem_store_bytes(&g_env.mem, addr, data, 32);
}

static void sign_write_frames(uint64_t base, uint32_t n)
{
    uint8_t st[32];
    hs_rpmb_mac_state_begin(g_mock.key, st);
    for(uint32_t i = 0; i < n; i++)
    {
        hs_rpmb_mac_state_update(st, g_env.mem.buf + base + i * 512u + 228u, 284u);
    }
    uint8_t z[32];
    memset(z, 0, 32);
    for(uint32_t i = 0; i + 1u < n; i++)
        put_key_mac_frame(base + i * 512u + 196, z);
    put_key_mac_frame(base + (n - 1u) * 512u + 196, st);
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_key());
    /* N=3 write MAC 覆盖 3 帧，最后一帧 key_mac */
    hs_rpmb_build_data_write(&g_env.mem, 0x8000, 3, 0x40, 0, 0x20, true);
    sign_write_frames(0x8000, 3);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8000, 4 * 512, 0x10000, 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10000 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.counter == 1 && g_mock.data_write_calls == 3);
    /* 仅最后一帧 MAC 被覆盖：改中间帧 MAC 保存但签名仍算相同 -> 前帧非0 AUTH_FAILURE */
    hs_rpmb_build_data_write(&g_env.mem, 0x8400, 3, 0x50, 1, 0x30, true);
    sign_write_frames(0x8400, 3);
    uint8_t nz[32]; memset(nz, 0x5a, sizeof(nz));
    put_key_mac_frame(0x8400 + 512 + 196, nz);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8400, 4 * 512, 0x10400, 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10400 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_AUTH_FAILURE);
    /* 尾随 RESULT_READ 不参与请求 MAC */
    hs_rpmb_build_data_write(&g_env.mem, 0x8800, 2, 0x60, 1, 0x44, true);
    sign_write_frames(0x8800, 2);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8800, 3 * 512, 0x10800, 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10800 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_OK);
    /* N=3 DATA_READ 响应跨帧 MAC 仅最后一帧 */
    for(uint32_t b = 0; b < 3; b++)
        for(uint32_t j = 0; j < 256; j++)
            g_mock.data[0x70 + b][j] = (uint8_t)(b + j);
    uint8_t nonce[16];
    for(uint32_t i = 0; i < 16; i++) nonce[i] = (uint8_t)i;
    hs_rpmb_frame_set(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_RPMB_REQ_DATA_READ,
            0x70, 3, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8c00, 512, 0x10c00, 3 * 512);
    const uint8_t *resp = g_env.mem.buf + 0x10c00;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 4) == 1536);
    uint8_t zeros[32]; memset(zeros, 0, 32);
    HS_VIRTIO_TEST_CHECK(memcmp(resp + 196, zeros, 32) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(resp + 512 + 196, zeros, 32) == 0);
    uint8_t mac[32];
    hs_rpmb_mac_frames(&g_mock, &g_env.mem, 0x10c00, 3, mac);
    HS_VIRTIO_TEST_CHECK(memcmp(resp + 1024 + 196, mac, 32) == 0);
    for(uint32_t f = 0; f < 3; f++)
    {
        HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + f * 512u + 504) == 0x70);
        HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + f * 512u + 506) == 3);
    }
    hs_common_virtio_rpmb_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
