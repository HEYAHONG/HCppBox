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
    /* 未订阅 ASYNC_NOTIFY 丢弃，不置 dropped，不消费缓冲 */
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x10000, 16);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_ASYNC_NOTIFY, lun, HS_COMMON_VIRTIO_SCSI_AN_MEDIA_CHANGE));
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.events_dropped == 0);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 1);
    hs_scsi_test_reset_pub(1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 32) != NULL);
    /* 订阅 mask=0x14，交集请求0x10 -> actual0x10 */
    g_mock.an_supported = 0x14;
    hs_scsi_build_an(&g_env.mem, 0x30000, HS_COMMON_VIRTIO_SCSI_T_AN_SUBSCRIBE, 0, 0x10);
    hs_scsi_submit_req(&g_dev, &g_env, 0, 0x30000, 16, 0x10000, 5);
    const uint8_t *resp = g_env.mem.buf + 0x10000;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(resp, false) == 0x10);
    HS_VIRTIO_TEST_CHECK(resp[4] == HS_COMMON_VIRTIO_SCSI_S_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.last_ctrl_view.type == HS_COMMON_VIRTIO_SCSI_T_AN_SUBSCRIBE);
    /* 已订阅 reason 子集允许；非子集丢弃 */
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x10400, 16);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_ASYNC_NOTIFY, lun, HS_COMMON_VIRTIO_SCSI_AN_MEDIA_CHANGE |
            HS_COMMON_VIRTIO_SCSI_AN_POWER_MGMT));
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_ASYNC_NOTIFY, lun, HS_COMMON_VIRTIO_SCSI_AN_MEDIA_CHANGE));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(g_env.mem.buf + 0x10400, false) ==
            HS_COMMON_VIRTIO_SCSI_T_ASYNC_NOTIFY);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(g_env.mem.buf + 0x1040c, false) ==
            HS_COMMON_VIRTIO_SCSI_AN_MEDIA_CHANGE);
    /* 其他 LUN 未订阅丢弃 */
    uint8_t lun2[8] = {1,2,0,0,0,0,0,0};
    hs_scsi_publish_next(&g_env.mem, 1, 0, 0, 0x10800, 16);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_ASYNC_NOTIFY, lun2, HS_COMMON_VIRTIO_SCSI_AN_MEDIA_CHANGE));
    /* 重新 subscribe 更新 mask */
    g_mock.an_supported = 0x40;
    hs_scsi_build_an(&g_env.mem, 0x30400, HS_COMMON_VIRTIO_SCSI_T_AN_SUBSCRIBE, 0,
            HS_COMMON_VIRTIO_SCSI_AN_DEVICE_BUSY);
    hs_scsi_submit_req(&g_dev, &g_env, 0, 0x30400, 16, 0x10c00, 5);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(g_env.mem.buf + 0x10c00, false) == 0x40);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_event_inject(&g_dev,
            HS_COMMON_VIRTIO_SCSI_T_ASYNC_NOTIFY, lun, HS_COMMON_VIRTIO_SCSI_AN_DEVICE_BUSY));
    /* reset 清 dropped/pending 缓存 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.events_dropped == 0 && g_dev.pending_event_count == 0);
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
