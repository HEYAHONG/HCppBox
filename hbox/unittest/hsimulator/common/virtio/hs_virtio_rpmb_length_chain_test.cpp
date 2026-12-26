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
    HS_VIRTIO_TEST_CHECK(setup_key());
    /* 非 512 倍数/不足/非法 type 均 used0 不写 guest */
    hs_rpmb_frame_set(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_RPMB_REQ_GET_WRITE_COUNTER,
            0, 1, 0, NULL, NULL);
    uint8_t snapshot[512];
    memcpy(snapshot, g_env.mem.buf + 0x10000, 512);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8000, 256, 0x10000, 512);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(snapshot, g_env.mem.buf + 0x10000, 512) == 0);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8000, 512, 0x10000, 256);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 1) == 0);
    hs_rpmb_frame_set(&g_env.mem, 0x8400, 99, 0, 1, 0, NULL, NULL);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8400, 512, 0x10400, 512);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 2) == 0);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10400] == 0);
    /* DATA_WRITE 帧数不匹配 */
    hs_rpmb_build_data_write(&g_env.mem, 0x8800, 2, 0x10, 0, 0x33, false);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8800, 512, 0x10800, 512);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 3) == 0);
    /* PROGRAM_KEY 2 帧尾帧非 RESULT_READ */
    hs_rpmb_frame_set(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_RPMB_REQ_PROGRAM_KEY,
            0, 1, 0, NULL, NULL);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x8c00 + 196, g_key, 32);
    hs_rpmb_frame_set(&g_env.mem, 0x8e00, HS_COMMON_VIRTIO_RPMB_REQ_DATA_READ,
            0, 1, 0, NULL, NULL);
    hs_rpmb_submit_run(&g_dev, &g_env.mem, 0x8c00, 1024, 0x10c00, 512);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 4) == 0);
    /* 跨描述符流读取 helper */
    uint64_t desc = hs_vt_q_base(0, 0);
    uint32_t slot = hs_rpmb_test_slot_seq % 16u;
    uint32_t d = slot * 2u;
    hs_rpmb_test_slot_seq++;
    hs_rpmb_test_avail_idx++;
    hs_vt_split_desc(&g_env.mem, desc, d, 0x8400, 200, HS_COMMON_VIRTIO_DESC_F_NEXT, d + 1);
    hs_vt_split_desc(&g_env.mem, desc, d + 1, 0x8400 + 200, 312, HS_COMMON_VIRTIO_DESC_F_NEXT, d + 2);
    hs_vt_split_desc(&g_env.mem, desc, d + 2, 0x10400, 512, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, slot, (uint16_t)d, hs_rpmb_test_avail_idx);
    hs_vt_notify(&g_dev.base, 0);
    uint8_t tmp[8];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_req_frame_read(&g_dev, 0, 500, tmp, 8));
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(tmp + 8 - 2) == 1); /* req_resp @510 */
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(g_env.mem.buf + 0x10400 + 508) ==
            HS_COMMON_VIRTIO_RPMB_RES_OK);
    hs_common_virtio_rpmb_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
