#include "hs_virtio_scsi_test_common.h"

static hs_common_virtio_scsi_t g_dev;
static hs_vt_env_t g_env;
static hs_scsi_test_mock_t g_mock;
static hs_common_virtio_scsi_backend_t g_backend;

static bool setup_inout(void)
{
    hs_common_virtio_scsi_backend_config_t cfg;
    hs_scsi_default_config(&cfg); cfg.supports_inout = 1;
    if(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_scsi_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    for(uint32_t q = 0; q < 4; q++)
        if(hs_vt_q_setup_split(&g_dev.base, q, 32) == NULL) return false;
    return true;
}
static bool setup_default(void)
{
    if(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_scsi_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    for(uint32_t q = 0; q < 4; q++)
        if(hs_vt_q_setup_split(&g_dev.base, q, 32) == NULL) return false;
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_default());
    /* 活跃 loop 消费背压 q0/q2 */
    g_mock.result.response = 0; g_mock.result.data_in_len = 0;
    uint32_t rlen = hs_scsi_make_req(&g_env.mem, 0x30000, 0, 0xE1, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x30000, rlen, 0x10000, 108);
    uint8_t tmf[24]; memset(tmf, 0, sizeof(tmf));
    hs_common_virtio_encode_u32(tmf, HS_COMMON_VIRTIO_SCSI_T_TMF, false);
    hs_common_virtio_encode_u32(tmf + 4, HS_COMMON_VIRTIO_SCSI_TMF_QUERY_TASK, false);
    tmf[8] = 1;
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x30400, tmf, 24);
    hs_scsi_publish_next(&g_env.mem, 0, 0x30400, 24, 0x10400, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    /* suspend_pending 仅 drain 已完成槽，不 pop 新链/不写事件 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_scsi_make_req(&g_env.mem, 0x30800, 0, 0xE2, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x30800, rlen, 0x10800, 108);
    hs_vt_notify(&g_dev.base, 2);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    uint32_t u2 = hs_vt_q_used_idx(&g_env.mem, 2);
    g_mock.submit_mode = 0;
    hs_scsi_make_req(&g_env.mem, 0x30c00, 0, 0xE3, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x30c00, rlen, 0x10c00, 108);
    g_dev.base.flags.suspend_pending = 1;
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == u2);
    /* drain 阶段完成已 pop 在途 */
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_scsi_cmd_result_t res; memset(&res, 0, sizeof(res));
    hs_common_virtio_scsi_req_complete_locked(&g_dev, token, ctx, &res);
    hs_common_virtio_device_unlock(&g_dev.base);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == u2 + 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == u2 + 1);
    /* 挂起期间事件缓存，不访问队列不写 guest */
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x11000, 16);
    uint8_t lun[8] = {1,0,0,0,0,0,0,0};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD));
    HS_VIRTIO_TEST_CHECK(g_dev.pending_event_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);
    /* 缓存满丢弃并置 events_dropped */
    for(uint32_t i = 1; i < HS_COMMON_VIRTIO_SCSI_PENDING_EVENTS + 1; i++)
    {
        (void)hs_common_virtio_scsi_event_inject(&g_dev,
                HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
                HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD);
    }
    HS_VIRTIO_TEST_CHECK(g_dev.flags.events_dropped == 1);
    /* 恢复后活跃 loop 优先投递缓存并继续背压链 */
    g_dev.base.flags.suspend_pending = 0;
    g_dev.base.flags.suspended = 0;
    g_dev.base.status |= HS_COMMON_VIRTIO_STATUS_DRIVER_OK;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_event_count == HS_COMMON_VIRTIO_SCSI_PENDING_EVENTS - 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) >= 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) >= u2 + 2);
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
