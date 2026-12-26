#include "hs_virtio_scsi_test_common.h"

static hs_common_virtio_scsi_t g_dev;
static hs_vt_env_t g_env;
static hs_scsi_test_mock_t g_mock;
static hs_common_virtio_scsi_backend_t g_backend;

static bool setup_default(void)
{
    if(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_scsi_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    return true;
}
static bool setup_queues(void)
{
    for(uint32_t q = 0; q < 4; q++)
        if(hs_vt_q_setup_split(&g_dev.base, q, 32) == NULL) return false;
    return true;
}
static void submit_tmf(uint32_t subtype, uint8_t target, uint64_t id, uint32_t in_len)
{
    hs_scsi_build_tmf(&g_env.mem, 0x30000, subtype, target, id);
    hs_scsi_submit_req(&g_dev, &g_env, 0, 0x30000, 24, 0x10000, in_len);
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_default());
    HS_VIRTIO_TEST_CHECK(setup_queues());
    uint32_t sl, resi; uint16_t qual; uint8_t st, resp;
    /* 可读<4 -> used0 不写 */
    hs_scsi_publish_next(&g_env.mem, 0, 0x30000, 2, 0x10000, 16);
    uint8_t fill[16]; memset(fill, 0xEE, sizeof(fill));
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x30000, fill, 2);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10000, fill, 16);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000] == 0xEE);
    /* TMF 可读<24 wlen>=1 -> FAILURE@0 used1 */
    hs_common_virtio_encode_u32(g_env.mem.buf + 0x30400, HS_COMMON_VIRTIO_SCSI_T_TMF, false);
    hs_scsi_publish_next(&g_env.mem, 0, 0x30400, 8, 0x10400, 4);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 1) == 1);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10400] == HS_COMMON_VIRTIO_SCSI_S_FAILURE);
    /* TMF wlen0 -> used0 */
    hs_common_virtio_encode_u32(g_env.mem.buf + 0x30800, HS_COMMON_VIRTIO_SCSI_T_TMF, false);
    hs_scsi_publish_next(&g_env.mem, 0, 0x30800, 8, 0x10800, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 2) == 0);
    /* AN 可读<16 wlen>=5 -> actual0, response FAILURE@4 used5 */
    hs_scsi_build_an(&g_env.mem, 0x30c00, HS_COMMON_VIRTIO_SCSI_T_AN_QUERY, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 0, 0x30c00, 8, 0x10c00, 8);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 3) == 5);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10c00 + 4] == HS_COMMON_VIRTIO_SCSI_S_FAILURE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(g_env.mem.buf + 0x10c00, false) == 0);
    /* AN rlen<16 wlen<5 -> used0 不写 */
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x31000, fill, 8);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x11000, fill, 4);
    hs_common_virtio_encode_u32(g_env.mem.buf + 0x31000, HS_COMMON_VIRTIO_SCSI_T_AN_QUERY, false);
    hs_scsi_publish_next(&g_env.mem, 0, 0x31000, 8, 0x11000, 4);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 4) == 0);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x11000] == 0xEE);
    /* 未知 type wlen>=1：清零 + 末字节 FAILURE used=wlen */
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x11400, fill, 8);
    hs_common_virtio_encode_u32(g_env.mem.buf + 0x31400, 99, false);
    hs_scsi_publish_next(&g_env.mem, 0, 0x31400, 4, 0x11400, 8);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 5) == 8);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x11400 + 7] == HS_COMMON_VIRTIO_SCSI_S_FAILURE);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x11400] == 0 && g_env.mem.buf[0x11400 + 2] == 0);
    /* 正常 TMF 多余字节不写；used=1 */
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x11800, fill, 8);
    hs_scsi_build_tmf(&g_env.mem, 0x31800, HS_COMMON_VIRTIO_SCSI_TMF_QUERY_TASK, 0, 1);
    hs_scsi_submit_req(&g_dev, &g_env, 0, 0x31800, 24, 0x11800, 8);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 6) == 1);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x11800 + 1] == 0xEE);
    /* 正常 AN 多余字节不写；used=5 */
    g_mock.an_supported = 0x10;
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x11c00, fill, 8);
    hs_scsi_build_an(&g_env.mem, 0x31c00, HS_COMMON_VIRTIO_SCSI_T_AN_QUERY, 0, 0x10);
    hs_scsi_submit_req(&g_dev, &g_env, 0, 0x31c00, 16, 0x11c00, 8);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 7) == 5);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x11c00 + 5] == 0xEE);
    (void)sl; (void)resi; (void)qual; (void)st; (void)resp;
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
