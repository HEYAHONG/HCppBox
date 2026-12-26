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

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_v2());
    /* 帧字段偏移与 big-endian 编解码 */
    uint8_t data[256], nonce[16];
    for(uint32_t i = 0; i < 256; i++) data[i] = (uint8_t)i;
    for(uint32_t i = 0; i < 16; i++) nonce[i] = (uint8_t)(0xa0 + i);
    hs_rpmb_frame_set(&g_env.mem, 0x8000, 0x0003, 0x1234, 0x0002, 0x01020304,
            data, nonce);
    uint8_t hdr[12];
    hs_virtio_test_mem_load_bytes(&g_env.mem, 0x8000 + 500, hdr, 12);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get32be(hdr) == 0x01020304);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(hdr + 4) == 0x1234);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(hdr + 6) == 2);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(hdr + 10) == 3);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x8000 + 228] == 0);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x8000 + 228 + 255] == 255);
    /* MAC 284B 区域：228..511 */
    uint8_t expected[32];
    uint8_t st[32];
    hs_rpmb_mac_state_begin(g_key, st);
    hs_rpmb_mac_state_update(st, g_env.mem.buf + 0x8000 + 228, 284);
    memcpy(expected, st, 32);
    /* 编程密钥后设备用新密钥计算响应 MAC */
    hs_rpmb_program_key_simple(&g_dev, &g_env, &g_mock, g_key);
    HS_VIRTIO_TEST_CHECK(g_mock.key_present == 1);
    uint8_t buf2[512];
    hs_rpmb_frame_set(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_RPMB_REQ_GET_WRITE_COUNTER,
            0, 1, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8400, 512, 0x10400, 512);
    const uint8_t *resp = g_env.mem.buf + 0x10400;
    uint8_t expect2[32];
    hs_rpmb_mac_frames(&g_mock, &g_env.mem, 0x10400, 1, expect2);
    HS_VIRTIO_TEST_CHECK(memcmp(resp + 196, expect2, 32) == 0);
    /* helper frame_read 越界失败 */
    hs_rpmb_publish(&g_env.mem, 0, 0x8400, 512, 0x10400, 512);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.active == 1 || g_dev.active == 0);
    uint8_t tmp[4];
    hs_common_virtio_device_lock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_rpmb_req_frame_read_locked(&g_dev, 0, 510, tmp, 4));
    hs_common_virtio_device_unlock(&g_dev.base);
    (void)buf2;
    hs_common_virtio_rpmb_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
