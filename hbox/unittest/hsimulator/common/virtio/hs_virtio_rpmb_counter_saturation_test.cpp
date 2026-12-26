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

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_v2());
    g_mock.counter = 0;
    hs_rpmb_program_key_simple(&g_dev, &g_env, &g_mock, g_key);
    g_mock.counter = 0xfffffffeu;
    hs_rpmb_build_data_write(&g_env.mem, 0x8000, 1, 0x05, 0xfffffffeu, 0x12, true);
    uint8_t st[32];
    hs_rpmb_mac_state_begin(g_mock.key, st);
    hs_rpmb_mac_state_update(st, g_env.mem.buf + 0x8000 + 228, 284);
    put_key_mac_frame(0x8000 + 196, st);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8000, 2 * 512, 0x10000, 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10000 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.counter == 0xffffffffu);
    /* 再写过期 */
    hs_rpmb_build_data_write(&g_env.mem, 0x8400, 1, 0x05, 0xffffffffu, 0x13, true);
    hs_rpmb_mac_state_begin(g_mock.key, st);
    hs_rpmb_mac_state_update(st, g_env.mem.buf + 0x8400 + 228, 284);
    put_key_mac_frame(0x8400 + 196, st);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8400, 2 * 512, 0x10400, 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10400 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_WRITE_COUNTER_EXPIRED);
    HS_VIRTIO_TEST_CHECK(g_mock.counter == 0xffffffffu);
    HS_VIRTIO_TEST_CHECK(g_mock.data_write_calls == 1);
    /* GET_COUNTER 返回上限 */
    uint8_t nonce[16] = {0};
    const uint8_t *resp;
    hs_rpmb_frame_set(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_RPMB_REQ_GET_WRITE_COUNTER,
            0, 1, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8800, 512, 0x10800, 512);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10800 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_OK);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get32be(g_env.mem.buf + 0x10800 + 500) == 0xffffffffu);
    /* 复用持久后端重建设备：密钥/计数/数据保持 */
    hs_common_virtio_rpmb_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);
    hs_common_virtio_rpmb_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, g_env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_init(&g_dev, &g_backend, &rt) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.key_present == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.counter == 0xffffffffu);
    HS_VIRTIO_TEST_CHECK(g_mock.data[0x05][0] == 0x12);
    HS_VIRTIO_TEST_CHECK(g_dev.auth_key_valid == 1);
    HS_VIRTIO_TEST_CHECK(memcmp(g_dev.auth_key, g_key, 32) == 0);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_ready(&g_dev, &g_env));
    hs_rpmb_frame_set(&g_env.mem, 0x9800, HS_COMMON_VIRTIO_RPMB_REQ_GET_WRITE_COUNTER,
            0, 1, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x9800, 512, 0x14000, 512);
    resp = g_env.mem.buf + 0x14000;
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_OK);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get32be(resp + 500) == 0xffffffffu);
    uint8_t exp[32];
    hs_rpmb_mac_one(&g_mock, resp, exp);
    HS_VIRTIO_TEST_CHECK(memcmp(resp + 196, exp, 32) == 0);
    hs_common_virtio_rpmb_deinit(&g_dev);
    /* B1：全 0 合法密钥也须正确缓存/重建校验 */
    uint8_t zkey[32];
    memset(zkey, 0, sizeof(zkey));
    HS_VIRTIO_TEST_CHECK(hs_rpmb_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_ready(&g_dev, &g_env));
    hs_rpmb_program_key_simple(&g_dev, &g_env, &g_mock, zkey);
    HS_VIRTIO_TEST_CHECK(g_mock.key_present == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.auth_key_valid == 1);
    for(uint32_t i = 0; i < 32; i++) HS_VIRTIO_TEST_CHECK(g_dev.auth_key[i] == 0);
    hs_common_virtio_rpmb_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_init(&g_dev, &g_backend, &rt) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.auth_key_valid == 1);
    for(uint32_t i = 0; i < 32; i++) HS_VIRTIO_TEST_CHECK(g_dev.auth_key[i] == 0);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_ready(&g_dev, &g_env));
    hs_rpmb_frame_set(&g_env.mem, 0x9c00, HS_COMMON_VIRTIO_RPMB_REQ_GET_WRITE_COUNTER,
            0, 1, 0, NULL, nonce);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x9c00, 512, 0x14400, 512);
    resp = g_env.mem.buf + 0x14400;
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(resp + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_OK);
    hs_rpmb_mac_one(&g_mock, resp, exp);
    HS_VIRTIO_TEST_CHECK(memcmp(resp + 196, exp, 32) == 0);
    hs_common_virtio_rpmb_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
