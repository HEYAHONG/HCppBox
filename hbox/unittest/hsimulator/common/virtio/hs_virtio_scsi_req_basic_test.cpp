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
    uint32_t rlen = hs_scsi_make_req(&g_env.mem, 0x30000, 0, 0x1122334455667788ull,
            32, false, 0, 0, 0);
    memset(g_env.mem.buf + 0x30000 + 19, 0x5a, 32);
    g_mock.result.response = HS_COMMON_VIRTIO_SCSI_S_OK;
    g_mock.result.status = 0x02;
    g_mock.result.status_qualifier = 0x55;
    g_mock.result.sense_len = 16;
    g_mock.result.residual = 5;
    g_mock.result.data_in_len = 100;
    g_mock.write_sense = 1; g_mock.sense_fill = 0xAB;
    g_mock.write_datain = 1; g_mock.datain_fill = 0x10;
    hs_scsi_submit_req(&g_dev, &g_env, 2, 0x30000, rlen, 0x10000, 12 + 96 + 100);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_token != 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.id == 0x1122334455667788ull);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.lun[0] == 1 && g_mock.last_view.lun[1] == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.cdb_size == 32 && g_mock.last_view.sense_size == 96);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.dataout_len == 0 && g_mock.last_view.datain_len == 100);
    uint32_t sense_len, residual; uint16_t qual; uint8_t status, response;
    hs_scsi_parse_resp(&g_env.mem, 0x10000, &sense_len, &residual, &qual, &status, &response);
    HS_VIRTIO_TEST_CHECK(sense_len == 16 && status == 2 && response == 0 && qual == 0x55);
    HS_VIRTIO_TEST_CHECK(residual == 5);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 0) == 12 + 96 + 100);
    uint8_t sense[16], datain[8];
    hs_virtio_test_mem_load_bytes(&g_env.mem, 0x10000 + 12, sense, 16);
    hs_virtio_test_mem_load_bytes(&g_env.mem, 0x10000 + 12 + 96, datain, 8);
    HS_VIRTIO_TEST_CHECK(sense[0] == 0xAB && datain[0] == 0x10 && datain[1] == 0x11);
    /* 单方向 DataOut，响应 residual 透传 */
    g_mock.write_sense = 0; g_mock.write_datain = 0; g_mock.auto_data_in_len = 0;
    g_mock.result.sense_len = 0; g_mock.result.residual = 3;
    g_mock.result.status = 0; g_mock.result.response = HS_COMMON_VIRTIO_SCSI_S_OK;
    g_mock.result.data_in_len = 0;
    g_mock.read_dataout_capture = 1;
    rlen = hs_scsi_make_req(&g_env.mem, 0x30400, 1, 0x99, 32, false, 0, 0, 64);
    for(uint32_t i = 0; i < 64; i++) g_env.mem.buf[0x30400 + 19 + 32 + i] = (uint8_t)(i + 1);
    hs_scsi_submit_req(&g_dev, &g_env, 2, 0x30400, rlen, 0x10400, 108);
    hs_scsi_parse_resp(&g_env.mem, 0x10400, &sense_len, &residual, &qual, &status, &response);
    HS_VIRTIO_TEST_CHECK(response == 0 && sense_len == 0 && residual == 3 && status == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.dataout_len == 64);
    HS_VIRTIO_TEST_CHECK(g_mock.dataout_capture[0] == 1 && g_mock.dataout_capture[63] == 64);
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
