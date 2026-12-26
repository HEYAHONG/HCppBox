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
    g_mock.an_supported = 0x1f;
    hs_scsi_build_an(&g_env.mem, 0x30000, HS_COMMON_VIRTIO_SCSI_T_AN_QUERY, 0,
            HS_COMMON_VIRTIO_SCSI_AN_MEDIA_CHANGE | HS_COMMON_VIRTIO_SCSI_AN_OPERATIONAL_CHANGE);
    hs_scsi_submit_req(&g_dev, &g_env, 0, 0x30000, 16, 0x10000, 5);
    HS_VIRTIO_TEST_CHECK(g_mock.an_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_ctrl_view.type == HS_COMMON_VIRTIO_SCSI_T_AN_QUERY);
    HS_VIRTIO_TEST_CHECK(g_mock.last_ctrl_view.event_requested ==
            (HS_COMMON_VIRTIO_SCSI_AN_MEDIA_CHANGE | HS_COMMON_VIRTIO_SCSI_AN_OPERATIONAL_CHANGE));
    const uint8_t *resp = g_env.mem.buf + 0x10000;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(resp, false) ==
            (HS_COMMON_VIRTIO_SCSI_AN_MEDIA_CHANGE | HS_COMMON_VIRTIO_SCSI_AN_OPERATIONAL_CHANGE));
    HS_VIRTIO_TEST_CHECK(resp[4] == HS_COMMON_VIRTIO_SCSI_S_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 5);
    /* AN SUBSCRIBE 记录订阅，交集掩码 */
    hs_scsi_build_an(&g_env.mem, 0x30400, HS_COMMON_VIRTIO_SCSI_T_AN_SUBSCRIBE, 0,
            HS_COMMON_VIRTIO_SCSI_AN_MEDIA_CHANGE);
    hs_scsi_submit_req(&g_dev, &g_env, 0, 0x30400, 16, 0x10400, 5);
    resp = g_env.mem.buf + 0x10400;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(resp, false) ==
            HS_COMMON_VIRTIO_SCSI_AN_MEDIA_CHANGE);
    HS_VIRTIO_TEST_CHECK(resp[4] == 0);
    /* ASYNC_NOTIFY 仅订阅后允许；无订阅丢弃 */
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x10800, 16);
    uint8_t lun0[8] = {1,0,0,0,0,0,0,0};
    uint8_t lun1[8] = {1,1,0,0,0,0,0,0};
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_ASYNC_NOTIFY, lun0, HS_COMMON_VIRTIO_SCSI_AN_POWER_MGMT));
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_ASYNC_NOTIFY, lun0, HS_COMMON_VIRTIO_SCSI_AN_MEDIA_CHANGE));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(g_env.mem.buf + 0x10800, false) ==
            HS_COMMON_VIRTIO_SCSI_T_ASYNC_NOTIFY);
    HS_VIRTIO_TEST_CHECK(memcmp(g_env.mem.buf + 0x10804, lun0, 8) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(g_env.mem.buf + 0x1080c, false) ==
            HS_COMMON_VIRTIO_SCSI_AN_MEDIA_CHANGE);
    (void)lun1;
    /* LUN 格式错误 -> INCORRECT_LUN */
    hs_scsi_build_an(&g_env.mem, 0x30200, HS_COMMON_VIRTIO_SCSI_T_AN_QUERY, 0, 0x10);
    g_env.mem.buf[0x30200 + 4] = 0;
    hs_scsi_submit_req(&g_dev, &g_env, 0, 0x30200, 16, 0x14000, 5);
    resp = g_env.mem.buf + 0x14000;
    HS_VIRTIO_TEST_CHECK(resp[4] == HS_COMMON_VIRTIO_SCSI_S_INCORRECT_LUN);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(resp, false) == 0);
    /* 未知控制类型：清零 + 末字节 FAILURE */
    uint8_t fill[8]; memset(fill, 0xEE, sizeof(fill));
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x14400, fill, 8);
    hs_common_virtio_encode_u32(g_env.mem.buf + 0x30400, 99, false);
    hs_scsi_submit_req(&g_dev, &g_env, 0, 0x30400, 4, 0x14400, 8);
    resp = g_env.mem.buf + 0x14400;
    HS_VIRTIO_TEST_CHECK(resp[7] == HS_COMMON_VIRTIO_SCSI_S_FAILURE);
    HS_VIRTIO_TEST_CHECK(resp[0] == 0 && resp[1] == 0 && resp[6] == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 3) == 8);
    /* 异步 AN 完成 */
    g_mock.an_mode = 1; g_mock.an_pending_token_valid = 0;
    hs_scsi_build_an(&g_env.mem, 0x30800, HS_COMMON_VIRTIO_SCSI_T_AN_SUBSCRIBE, 0, 0x10);
    hs_scsi_submit_req(&g_dev, &g_env, 0, 0x30800, 16, 0x14800, 5);
    uint64_t token = g_mock.an_pending_token;
    void *ctx = g_mock.an_pending_ctx;
    HS_VIRTIO_TEST_CHECK(token != 0);
    g_mock.an_poll_response = HS_COMMON_VIRTIO_SCSI_S_OK;
    g_mock.an_poll_event_actual = 0x10;
    g_mock.an_poll_ready = 1;
    hs_vt_loop(&g_dev.base);
    resp = g_env.mem.buf + 0x14800;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(resp, false) == 0x10);
    HS_VIRTIO_TEST_CHECK(resp[4] == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 4) == 5);
    /* 非法 AN response 映射 FAILURE */
    g_mock.an_mode = 0; g_mock.an_poll_ready = 0;
    g_mock.an_response_set = 1; g_mock.an_response = 99;
    uint16_t used_before = hs_vt_q_used_idx(&g_env.mem, 0);
    hs_scsi_build_an(&g_env.mem, 0x30c00, HS_COMMON_VIRTIO_SCSI_T_AN_QUERY, 0, 0x10);
    hs_scsi_submit_req(&g_dev, &g_env, 0, 0x30c00, 16, 0x15000, 5);
    resp = g_env.mem.buf + 0x15000;
    HS_VIRTIO_TEST_CHECK(resp[4] == HS_COMMON_VIRTIO_SCSI_S_FAILURE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(resp, false) == 0x10);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == used_before + 1);
    g_mock.an_response_set = 0;
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
