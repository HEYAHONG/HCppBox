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
    hs_scsi_default_config(&cfg); cfg.supports_inout = 1;
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_scsi_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(setup_queues());
    uint32_t rlen = hs_scsi_make_req(&g_env.mem, 0x30000, 0, 0x11, 32, false, 0, 0, 0);
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_scsi_publish_next(&g_env.mem, 2, 0x30000, rlen, 0x10000, 108);
    hs_vt_notify(&g_dev.base, 2);
    uint64_t req_tok = g_mock.pending_token;
    void *req_ctx = g_mock.pending_ctx;
    uint8_t tmf_msg[24];
    memset(tmf_msg, 0, sizeof(tmf_msg));
    hs_common_virtio_encode_u32(tmf_msg, HS_COMMON_VIRTIO_SCSI_T_TMF, false);
    hs_common_virtio_encode_u32(tmf_msg + 4, HS_COMMON_VIRTIO_SCSI_TMF_QUERY_TASK, false);
    tmf_msg[8] = 1;
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x30400, tmf_msg, 24);
    g_mock.tmf_mode = 1; g_mock.pending_token_valid = 0;
    hs_scsi_publish_next(&g_env.mem, 0, 0x30400, 24, 0x10400, 1);
    hs_vt_notify(&g_dev.base, 0);
    uint64_t tmf_tok = g_mock.pending_token;
    void *tmf_ctx = g_mock.pending_ctx;
    uint8_t lun[8] = {1,0,0,0,0,0,0,0};
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x10800, 16);
    /* 挂起期间缓存事件 */
    hs_common_virtio_device_lock(&g_dev.base);
    g_dev.base.flags.suspended = 1;
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD));
    HS_VIRTIO_TEST_CHECK(g_dev.pending_event_count == 1);
    g_dev.base.flags.suspended = 0;
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint32_t cancels = g_mock.cancel_calls;
    uint32_t resets = g_mock.reset_calls;
    uint32_t u2 = hs_vt_q_used_idx(&g_env.mem, 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancels + 2);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls == resets + 1);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_event_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.events_dropped == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.sense_size == 96 && g_dev.cdb_size == 32);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == u2);
    /* 旧 token/helper 失效 */
    hs_common_virtio_scsi_req_complete(&g_dev, req_tok, req_ctx, NULL);
    hs_common_virtio_scsi_ctrl_complete(&g_dev, tmf_tok, tmf_ctx, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == u2);
    /* 其他配置保持 */
    uint8_t b[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 4, b, 4, false) ==
            HS_COMMON_VIRTIO_OK && hs_common_virtio_decode_u32(b, false) == 32);
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
