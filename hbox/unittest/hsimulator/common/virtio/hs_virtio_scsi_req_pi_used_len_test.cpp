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

static bool run(void)
{
    hs_common_virtio_scsi_backend_config_t cfg;
    hs_scsi_default_config(&cfg); cfg.supports_t10_pi = 1;
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_scsi_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(setup_queues());
    /* pi_bytesin 很大 wlen 不足 -> used=wlen 不越界 */
    uint32_t rlen = hs_scsi_make_req(&g_env.mem, 0x30000, 0, 1, 32, true, 0, 4096, 0);
    hs_scsi_submit_req(&g_dev, &g_env, 2, 0x30000, rlen, 0x10000, 200);
    uint32_t sense_len, residual; uint16_t qual; uint8_t status, response;
    hs_scsi_parse_resp(&g_env.mem, 0x10000, &sense_len, &residual, &qual, &status, &response);
    HS_VIRTIO_TEST_CHECK(response == HS_COMMON_VIRTIO_SCSI_S_FAILURE && sense_len == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 0) == 200);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000 + 199] == 0);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000 + 200] == 0);
    /* 正常路径 used=need+data_in_len 钳制 <=wlen，超限改聊 */
    hs_common_virtio_scsi_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_scsi_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(setup_queues());
    rlen = hs_scsi_make_req(&g_env.mem, 0x30400, 0, 2, 32, true, 0, 32, 0);
    g_mock.result.response = 0; g_mock.result.data_in_len = 1000;
    g_mock.write_datain = 1; g_mock.datain_fill = 0x40;
    hs_scsi_submit_req(&g_dev, &g_env, 2, 0x30400, rlen, 0x10400, 12 + 96 + 32 + 16);
    hs_scsi_parse_resp(&g_env.mem, 0x10400, &sense_len, &residual, &qual, &status, &response);
    HS_VIRTIO_TEST_CHECK(response == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 0) == 12 + 96 + 32 + 16);
    /* wlen < need 但 >=12 -> used=wlen；wlen<12 -> used0 */
    hs_scsi_make_req(&g_env.mem, 0x30800, 0, 3, 32, true, 0, 32, 0);
    hs_scsi_submit_req(&g_dev, &g_env, 2, 0x30800, rlen, 0x10800, 100);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 1) == 100);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10800 + 11] == HS_COMMON_VIRTIO_SCSI_S_FAILURE);
    hs_scsi_publish_next(&g_env.mem, 2, 0x30c00, rlen, 0x10c00, 8);
    uint8_t canary[8]; memset(canary, 0xEE, sizeof(canary));
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10c00, canary, 8);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 2) == 0);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10c00] == 0xEE);
    /* B5：PI 大 pi_bytesin 溢出（base_need+pi_bytesin 保持 u64）早退且不越界 */
    const uint32_t huge_pi[2] = { 0xfffffff8u, 0xffffffffu };
    for(uint32_t k = 0; k < 2; k++)
    {
        uint32_t rlen3 = hs_scsi_make_req(&g_env.mem, 0x31000, 0, 4, 32, true,
                0, huge_pi[k], 0);
        uint32_t sub_calls = g_mock.submit_calls;
        uint16_t used_before = hs_vt_q_used_idx(&g_env.mem, 2);
        uint8_t canary[8]; memset(canary, 0x5A, sizeof(canary));
        hs_virtio_test_mem_store_bytes(&g_env.mem, 0x11200, canary, sizeof(canary));
        hs_scsi_submit_req(&g_dev, &g_env, 2, 0x31000, rlen3, 0x11000, 512);
        hs_scsi_parse_resp(&g_env.mem, 0x11000, &sense_len, &residual, &qual,
                &status, &response);
        HS_VIRTIO_TEST_CHECK(response == HS_COMMON_VIRTIO_SCSI_S_FAILURE);
        HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == used_before + 1);
        HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, used_before) == 512);
        HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == sub_calls);
        HS_VIRTIO_TEST_CHECK(memcmp(canary, g_env.mem.buf + 0x11200, 8) == 0);
    }
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
