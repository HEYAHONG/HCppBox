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
    HS_VIRTIO_TEST_CHECK(setup_default());
    HS_VIRTIO_TEST_CHECK(setup_queues());
    /* 未协商 INOUT 双向 -> FAILURE(9)，清 [0,need) used=need，不调用后端 */
    uint32_t rlen = hs_scsi_make_req(&g_env.mem, 0x30000, 0, 1, 32, false, 0, 0, 64);
    g_mock.auto_data_in_len = 0;
    hs_scsi_submit_req(&g_dev, &g_env, 2, 0x30000, rlen, 0x10000, 12 + 96 + 32);
    uint32_t sense_len, residual; uint16_t qual; uint8_t status, response;
    hs_scsi_parse_resp(&g_env.mem, 0x10000, &sense_len, &residual, &qual, &status, &response);
    HS_VIRTIO_TEST_CHECK(response == HS_COMMON_VIRTIO_SCSI_S_FAILURE);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 0) == 12 + 96);
    hs_common_virtio_scsi_deinit(&g_dev);
    /* supports_inout=1 双向请求透传后端，残差/数据 */
    hs_common_virtio_scsi_backend_config_t cfg;
    hs_scsi_default_config(&cfg); cfg.supports_inout = 1;
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_scsi_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(setup_queues());
    g_mock.result.response = HS_COMMON_VIRTIO_SCSI_S_OK;
    g_mock.result.residual = 42;
    g_mock.result.data_in_len = 32;
    g_mock.write_datain = 1; g_mock.datain_fill = 0x30;
    g_mock.read_dataout_capture = 1;
    rlen = hs_scsi_make_req(&g_env.mem, 0x30400, 0, 2, 32, false, 0, 0, 64);
    for(uint32_t i = 0; i < 64; i++) g_env.mem.buf[0x30400 + 19 + 32 + i] = (uint8_t)(0x80 + i);
    hs_scsi_submit_req(&g_dev, &g_env, 2, 0x30400, rlen, 0x10400, 12 + 96 + 32);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.bidirectional == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.dataout_len == 64 &&
            g_mock.last_view.datain_len == 32);
    HS_VIRTIO_TEST_CHECK(g_mock.dataout_capture[0] == 0x80 &&
            g_mock.dataout_capture[63] == 0xBF);
    hs_scsi_parse_resp(&g_env.mem, 0x10400, &sense_len, &residual, &qual, &status, &response);
    HS_VIRTIO_TEST_CHECK(response == 0 && residual == 42 && status == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 0) == 12 + 96 + 32);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10400 + 12 + 96] == 0x30);
    /* seg_max 双向段数超限 -> FAILURE 不调用后端 */
    hs_common_virtio_scsi_deinit(&g_dev);
    hs_scsi_default_config(&cfg); cfg.supports_inout = 1; cfg.seg_max = 1;
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_scsi_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(setup_queues());
    rlen = hs_scsi_make_req(&g_env.mem, 0x30800, 0, 3, 32, false, 0, 0, 32);
    /* 手动发布：out 51B; in need=108 + datain(32) 拆两段 */
    uint64_t desc = hs_vt_q_base(2, 0);
    uint32_t ring = hs_scsi_test_slot_seq[2] % 8u;
    uint32_t d = ring * 2u;
    hs_scsi_test_slot_seq[2]++; hs_scsi_test_avail_idx[2]++;
    hs_vt_split_desc(&g_env.mem, desc, d, 0x30800, rlen, HS_COMMON_VIRTIO_DESC_F_NEXT, d + 1);
    hs_vt_split_desc(&g_env.mem, desc, d + 1, 0x10800, 108, HS_COMMON_VIRTIO_DESC_F_WRITE |
            HS_COMMON_VIRTIO_DESC_F_NEXT, d + 2);
    hs_vt_split_desc(&g_env.mem, desc, d + 2, 0x10800 + 108, 16, HS_COMMON_VIRTIO_DESC_F_WRITE |
            HS_COMMON_VIRTIO_DESC_F_NEXT, d + 3);
    hs_vt_split_desc(&g_env.mem, desc, d + 3, 0x10800 + 124, 16, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 2, ring, (uint16_t)d, hs_scsi_test_avail_idx[2]);
    hs_vt_notify(&g_dev.base, 2);
    hs_scsi_parse_resp(&g_env.mem, 0x10800, &sense_len, &residual, &qual, &status, &response);
    HS_VIRTIO_TEST_CHECK(response == HS_COMMON_VIRTIO_SCSI_S_FAILURE);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 0) == 108);
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
