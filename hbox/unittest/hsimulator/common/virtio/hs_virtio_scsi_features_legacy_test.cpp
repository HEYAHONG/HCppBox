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
    cfg.supports_inout = 1; cfg.supports_t10_pi = 1;
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1, &cfg) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *hf =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_SCSI_F_INOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_SCSI_F_T10_PI));
    /* v1 配置 native 可读；legacy 提交刷新特性协商 */
    uint8_t b[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, b, 4, true) ==
            HS_COMMON_VIRTIO_OK && hs_common_virtio_decode_u32(b, true) == 2);
    hs_vt_legacy_guest_features(&g_dev.base, (1u << HS_COMMON_VIRTIO_SCSI_F_INOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_feature_negotiated_locked(&g_dev.base,
            HS_COMMON_VIRTIO_SCSI_F_INOUT));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_feature_negotiated_locked(&g_dev.base,
            HS_COMMON_VIRTIO_SCSI_F_T10_PI));
        /* reset 后无私有缓存，自动按未协商 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_feature_negotiated_locked(&g_dev.base,
            HS_COMMON_VIRTIO_SCSI_F_INOUT));
    HS_VIRTIO_TEST_CHECK(g_dev.sense_size == 96 && g_dev.cdb_size == 32);
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
