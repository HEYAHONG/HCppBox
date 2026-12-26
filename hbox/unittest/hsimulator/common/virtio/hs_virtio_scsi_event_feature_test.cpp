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
    uint8_t lun[8] = {1,0,0,0,0,0,0,0};
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_feature_negotiated(&g_dev.base,
            HS_COMMON_VIRTIO_SCSI_F_HOTPLUG));
    /* 未协商 HOTPLUG：RESCAN/REMOVED 丢弃且不置 dropped；HARD 允许 */
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_RESCAN));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_REMOVED));
    HS_VIRTIO_TEST_CHECK(g_dev.flags.events_dropped == 0);
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x10000, 16);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD));
    /* 未协商 CHANGE：PARAM_CHANGE 丢弃 */
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_PARAM_CHANGE, lun, 1));
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 1);
    hs_common_virtio_scsi_deinit(&g_dev);
    /* 协商 HOTPLUG+CHANGE；MMC inquiry=5 禁 PARAM_CHANGE */
    hs_common_virtio_scsi_backend_config_t cfg;
    hs_scsi_default_config(&cfg); cfg.supports_hotplug = 1; cfg.supports_change = 1;
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_scsi_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(setup_queues());
    g_mock.inquiry_type = 5;
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x10000, 16);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_PARAM_CHANGE, lun, 1));
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);
    g_mock.inquiry_type = 0; g_mock.lun_exists = 0;
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_PARAM_CHANGE, lun, 1));
    g_mock.lun_exists = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_PARAM_CHANGE, lun, 0x55));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(g_env.mem.buf + 0x10000, false) ==
            HS_COMMON_VIRTIO_SCSI_T_PARAM_CHANGE);
    /* 协商后 RESCAN/REMOVED 允许 */
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x10400, 16);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET, lun,
            HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_RESCAN));
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
