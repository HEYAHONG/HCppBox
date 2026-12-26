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
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_count_max == 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 0) ==
            HS_COMMON_VIRTIO_SCSI_ROLE_CONTROL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) ==
            HS_COMMON_VIRTIO_SCSI_ROLE_EVENT);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 2) ==
            HS_COMMON_VIRTIO_SCSI_ROLE_REQUEST);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 3) ==
            HS_COMMON_VIRTIO_SCSI_ROLE_REQUEST);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_size_max_locked(&g_dev.base, 4) == 0);
    HS_VIRTIO_TEST_CHECK(setup_queues());
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset(&g_dev.base, 5) == HS_COMMON_VIRTIO_ERR_QUEUE);
    /* queue_reset 仅清对应队列的 pending */
    g_mock.submit_mode = 1;
    uint32_t rlen = hs_scsi_make_req(&g_env.mem, 0x30000, 0, 0x77, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 2, 0x30000, rlen, 0x10000, 108);
    hs_vt_notify(&g_dev.base, 2);
    uint64_t token2 = g_mock.pending_token;
    void *ctx2 = g_mock.pending_ctx;
    g_mock.pending_token_valid = 0;
    hs_scsi_make_req(&g_env.mem, 0x30400, 0, 0x78, 32, false, 0, 0, 0);
    hs_scsi_publish_next(&g_env.mem, 3, 0x30400, rlen, 0x10400, 108);
    hs_vt_notify(&g_dev.base, 3);
    uint64_t token3 = g_mock.pending_token;
    void *ctx3 = g_mock.pending_ctx;
    hs_vt_mmio_queue_reset(&g_dev.mmio, 2);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_token == token2);
    uint32_t used3 = hs_vt_q_used_idx(&g_env.mem, 3);
    uint32_t used2 = hs_vt_q_used_idx(&g_env.mem, 2);
    hs_common_virtio_scsi_req_complete(&g_dev, token2, ctx2, NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == used2);
    hs_common_virtio_scsi_req_complete(&g_dev, token3, ctx3, NULL);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 3) == used3 + 1);
    /* eventq queue_reset 保留全局 events_dropped 并补齐 */
    g_mock.submit_mode = 0;
    uint8_t lun[8] = {1,0,0,0,0,0,0,0};
    (void)hs_common_virtio_scsi_event_inject(&g_dev, HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET,
            lun, HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.events_dropped == 1);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 1);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.events_dropped == 1);
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
