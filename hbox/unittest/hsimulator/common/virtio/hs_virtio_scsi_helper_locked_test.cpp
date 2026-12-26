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
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    uint32_t rlen = hs_scsi_make_req(&g_env.mem, 0x30000, 0, 0x91, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x30000, rlen, 0x10000, 108);
    hs_vt_notify(&g_dev.base, 2);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    uint8_t buf[32];
    hs_common_virtio_scsi_cmd_result_t res; memset(&res, 0, sizeof(res));
    res.response = 0;
    hs_common_virtio_device_lock(&g_dev.base);
    uint32_t depth = g_env.lock.depth;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_req_read_locked(&g_dev, token, 0, buf, 4));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_req_read_cdb_locked(&g_dev, token, buf, 32));
    hs_common_virtio_scsi_req_complete_locked(&g_dev, token, ctx, &res);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == depth);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 0);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 0) == 108);
    /* 公共包装锁成对/irq 锁外 */
    uint32_t locks = g_env.lock.lock_calls;
    uint32_t unlocks = g_env.lock.unlock_calls;
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_req_read(&g_dev, token, 0, buf, 4));
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == locks + 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_calls == unlocks + 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.irq_in_lock == 0);
    /* 槽复用旧 token+ctx stale 不命中 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_scsi_make_req(&g_env.mem, 0x30400, 0, 0x92, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x30400, rlen, 0x10400, 108);
    hs_vt_notify(&g_dev.base, 2);
    uint64_t token2 = g_mock.pending_token;
    HS_VIRTIO_TEST_CHECK(token2 != token);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_scsi_req_complete_locked(&g_dev, token, ctx, &res);
    HS_VIRTIO_TEST_CHECK(g_mock.pending_token_valid == 1);
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_req_read(&g_dev, token, 0, buf, 4));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_req_read(&g_dev, token2, 0, buf, 4));
    /* ctrl complete 锁内/公共包装 */
    uint8_t tmf[24]; memset(tmf, 0, sizeof(tmf));
    hs_common_virtio_encode_u32(tmf, HS_COMMON_VIRTIO_SCSI_T_TMF, false);
    hs_common_virtio_encode_u32(tmf + 4, HS_COMMON_VIRTIO_SCSI_TMF_CLEAR_ACA, false);
    tmf[8] = 1;
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x30800, tmf, 24);
    g_mock.tmf_mode = 1; g_mock.pending_token_valid = 0;
    hs_scsi_publish_next(&g_env.mem, 0, 0x30800, 24, 0x10800, 1);
    hs_vt_notify(&g_dev.base, 0);
    uint64_t ctok = g_mock.pending_token;
    void *cctx = g_mock.pending_ctx;
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_scsi_ctrl_complete_locked(&g_dev, ctok, cctx, 0, 0);
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    uint32_t l2 = g_env.lock.lock_calls;
    hs_common_virtio_scsi_ctrl_complete(&g_dev, ctok, cctx, 0, 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == l2 + 1);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
