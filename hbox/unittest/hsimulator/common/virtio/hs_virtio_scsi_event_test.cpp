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
    hs_scsi_default_config(&cfg);
    cfg.supports_hotplug = 1; cfg.supports_change = 1;
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_scsi_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(setup_queues());
    uint8_t lun[8] = {1,3,0,0,0,0,0,0};
    /* 无缓冲丢弃 + events_dropped */
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD));
    HS_VIRTIO_TEST_CHECK(g_dev.flags.events_dropped == 1);
    /* 下一事件带 MISSED bit31 并清 dropped */
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x10000, 16);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD));
    HS_VIRTIO_TEST_CHECK(g_dev.flags.events_dropped == 0);
    uint32_t ev = hs_common_virtio_decode_u32(g_env.mem.buf + 0x10000, false);
    HS_VIRTIO_TEST_CHECK(ev == (HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET |
            HS_COMMON_VIRTIO_SCSI_T_EVENTS_MISSED));
    HS_VIRTIO_TEST_CHECK(memcmp(g_env.mem.buf + 0x10004, lun, 8) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(g_env.mem.buf + 0x1000c, false) ==
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 0) == 16);
    /* RESCAN/REMOVED 协商 HOTPLUG 后允许，reason 透传 */
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x10400, 16);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_REMOVED));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(g_env.mem.buf + 0x1040c, false) ==
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_REMOVED);
    /* PARAM_CHANGE ASC/ASCQ 低8/高8 */
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x10800, 16);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_PARAM_CHANGE, lun, 0x1234));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(g_env.mem.buf + 0x10800, false) ==
            HS_COMMON_VIRTIO_SCSI_T_PARAM_CHANGE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(g_env.mem.buf + 0x1080c, false) == 0x1234);
    /* 短缓冲 wlen8 -> dummy NO_EVENT used4，不置 dropped */
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x10c00, 8);
    (void)hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 3) == 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(g_env.mem.buf + 0x10c00, false) ==
            HS_COMMON_VIRTIO_SCSI_T_NO_EVENT);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.events_dropped == 0);
    /* 短缓冲 wlen2 -> used0 */
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x11000, 2);
    (void)hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 4) == 0);
    /* 补发 NO_EVENT|MISSED */
    (void)hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.events_dropped == 1);
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x11400, 16);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(g_env.mem.buf + 0x11400, false) ==
            HS_COMMON_VIRTIO_SCSI_T_EVENTS_MISSED);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x11404] == 0 && g_env.mem.buf[0x1140c] == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.events_dropped == 0);
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
