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
    uint8_t lun[8] = {1,2,0,0,0,0,0,0};
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x10000, 16);
    uint32_t locks = g_env.lock.lock_calls;
    uint32_t unlocks = g_env.lock.unlock_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD));
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == locks + 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_calls == unlocks + 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.irq_in_lock == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 0) == 16);
    /* locked 版本锁内不二次加锁 */
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x10400, 16);
    hs_common_virtio_device_lock(&g_dev.base);
    uint32_t depth = g_env.lock.depth;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_event_inject_locked(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD));
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == depth);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == 0);
    /* 无缓冲丢弃 + 补发 NO_EVENT|MISSED */
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD));
    HS_VIRTIO_TEST_CHECK(g_dev.flags.events_dropped == 1);
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x10800, 16);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(g_env.mem.buf + 0x10800, false) ==
            HS_COMMON_VIRTIO_SCSI_T_EVENTS_MISSED);
    /* 短缓冲 dummy */
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x10c00, 8);
    (void)hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(g_env.mem.buf + 0x10c00, false) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 3) == 4);
    /* 挂起期间缓存到 pending_events，不写 guest/队列 */
    hs_common_virtio_device_lock(&g_dev.base);
    g_dev.base.flags.suspended = 1;
    hs_common_virtio_device_unlock(&g_dev.base);
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x11000, 16);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD));
    HS_VIRTIO_TEST_CHECK(g_dev.pending_event_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 4);
    /* 复位清缓存 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.pending_event_count == 0);
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
