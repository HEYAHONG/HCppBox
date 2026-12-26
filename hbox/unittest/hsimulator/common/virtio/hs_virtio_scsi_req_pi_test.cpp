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
    hs_scsi_default_config(&cfg); cfg.supports_t10_pi = 1; cfg.supports_inout = 1;
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_scsi_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(setup_queues());
    uint32_t rlen = hs_scsi_make_req(&g_env.mem, 0x30000, 0, 0x55, 32, true, 16, 16, 64);
    for(uint32_t i = 0; i < 16; i++) g_env.mem.buf[0x30000 + 19 + 32 + 8 + i] = (uint8_t)(0x60 + i);
    for(uint32_t i = 0; i < 64; i++) g_env.mem.buf[0x30000 + 19 + 32 + 8 + 16 + i] = (uint8_t)i;
    g_mock.result.response = 0; g_mock.result.sense_len = 8;
    g_mock.result.data_in_len = 32; g_mock.result.residual = 1;
    g_mock.write_sense = 1; g_mock.sense_fill = 0xDD;
    g_mock.write_pi_in = 1; g_mock.pi_fill = 0xCC;
    g_mock.write_datain = 1; g_mock.datain_fill = 0x20;
    hs_scsi_submit_req(&g_dev, &g_env, 2, 0x30000, rlen, 0x10000, 12 + 96 + 16 + 32);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.pi_bytesout == 16);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.pi_bytesin == 16);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.dataout_len == 64);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.datain_len == 32);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.dataout_offset == 19 + 32 + 8 + 16);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 0) == 12 + 96 + 16 + 32);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000 + 12 + 96] == 0xCC);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10000 + 12 + 96 + 16] == 0x20);
    /* 后端通过 generic helper 读 pi_out / dataout */
    hs_common_virtio_scsi_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_scsi_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(setup_queues());
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    rlen = hs_scsi_make_req(&g_env.mem, 0x30400, 0, 0x56, 32, true, 16, 16, 32);
    for(uint32_t i = 0; i < 16; i++) g_env.mem.buf[0x30400 + 19 + 32 + 8 + i] = (uint8_t)(0x70 + i);
    hs_scsi_submit_req(&g_dev, &g_env, 2, 0x30400, rlen, 0x10400, 12 + 96 + 16 + 8);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    uint8_t pi[16];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_req_read(&g_dev, token, 19 + 32 + 8, pi, 16));
    HS_VIRTIO_TEST_CHECK(pi[0] == 0x70 && pi[15] == 0x7F);
    uint8_t data[8];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_req_read_dataout(&g_dev, token, 0, data, 8));
    HS_VIRTIO_TEST_CHECK(data[0] == 0);
    hs_common_virtio_scsi_req_complete(&g_dev, token, ctx, &g_mock.result);
    hs_vt_loop(&g_dev.base);
    /* PI 协商但可读头不足 -> FAILURE need=12+sense 基础 */
    g_mock.submit_mode = 0;
    uint32_t calls = 0;
    hs_common_virtio_scsi_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_scsi_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(setup_queues());
    hs_vt_split_desc(&g_env.mem, hs_vt_q_base(2, 0), 0, 0x30800, 51,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, hs_vt_q_base(2, 0), 1, 0x10800, 12 + 96 + 16, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 2, 0, 0, 1);
    uint8_t zero[64]; memset(zero, 0, sizeof(zero));
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x30800, zero, 51);
    hs_vt_notify(&g_dev.base, 2);
    uint32_t sense_len, residual; uint16_t qual; uint8_t status, response;
    hs_scsi_parse_resp(&g_env.mem, 0x10800, &sense_len, &residual, &qual, &status, &response);
    HS_VIRTIO_TEST_CHECK(response == HS_COMMON_VIRTIO_SCSI_S_FAILURE);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 0) == 12 + 96);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == calls);
    hs_common_virtio_scsi_deinit(&g_dev);
    /* 未协商 PI 时按普通 data 布局 */
    hs_scsi_default_config(&cfg); cfg.supports_t10_pi = 1; cfg.supports_inout = 1;
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest = hs_vt_features({});
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(setup_queues());
    rlen = hs_scsi_make_req(&g_env.mem, 0x30c00, 0, 0x57, 32, false, 0, 0, 88);
    g_mock.auto_data_in_len = 0;
    g_mock.read_dataout_capture = 1;
    hs_scsi_submit_req(&g_dev, &g_env, 2, 0x30c00, rlen, 0x10c00, 12 + 96);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.pi_bytesout == 0 &&
            g_mock.last_view.pi_bytesin == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.dataout_len == 88);
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
