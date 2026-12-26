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
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *hf =
            hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_SCSI_F_INOUT));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_SCSI_F_HOTPLUG));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_SCSI_F_CHANGE));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_SCSI_F_T10_PI));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_RING_EVENT_IDX));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_IN_ORDER));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_RING_RESET));
    hs_common_virtio_features_t raw; memset(&raw, 0, sizeof(raw));
    HS_VIRTIO_TEST_CHECK(g_dev.ops.get_features(&g_dev, &g_dev.base, &raw) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(&raw, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_SUSPEND));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_F_ADMIN_VQ));
    hs_common_virtio_scsi_deinit(&g_dev);
    cfg.supports_inout = 1; cfg.supports_hotplug = 1; cfg.supports_change = 1;
    cfg.supports_t10_pi = 1;
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    hf = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_SCSI_F_INOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_SCSI_F_HOTPLUG));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_SCSI_F_CHANGE));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(hf, HS_COMMON_VIRTIO_SCSI_F_T10_PI));
    HS_VIRTIO_TEST_CHECK(g_dev.ops.features_commit == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_features_negotiated_locked(&g_dev.base) == false);
    hs_common_virtio_features_t guest = hs_vt_features({ HS_COMMON_VIRTIO_SCSI_F_INOUT });
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_feature_negotiated_locked(&g_dev.base,
            HS_COMMON_VIRTIO_SCSI_F_INOUT));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_feature_negotiated_locked(&g_dev.base,
            HS_COMMON_VIRTIO_SCSI_F_HOTPLUG));
    hs_common_virtio_scsi_deinit(&g_dev);
    /* supports_change 但 lun_info NULL 提供条件不满足；init 校验拒绝 */
    hs_scsi_default_config(&cfg);
    cfg.supports_change = 1;
    cfg.supports_inout = 0; cfg.supports_hotplug = 0; cfg.supports_t10_pi = 0;
    hs_common_virtio_scsi_backend_t backend;
    memset(&backend, 0, sizeof(backend));
    hs_common_virtio_scsi_runtime_t rt;
    hs_vt_env_init(&g_env);
    HS_VT_ENV_RUNTIME_INIT(rt, g_env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    backend.usr = &g_mock; backend.config = &cfg;
    backend.submit = hs_scsi_mock_submit; backend.cancel = hs_scsi_mock_cancel;
    (void)backend;
    (void)rt;
    /* 用正常 setup 后取消 lun_info 验证 init 拒绝 */
    hs_common_virtio_scsi_t tmp;
    hs_scsi_test_mock_t mock2;
    hs_common_virtio_scsi_backend_t b2;
    hs_vt_env_t env2;
    memset(&mock2, 0, sizeof(mock2)); mock2.cfg = cfg;
    hs_vt_env_init(&env2);
    memset(&b2, 0, sizeof(b2));
    b2.usr = &mock2; b2.config = &mock2.cfg;
    b2.submit = hs_scsi_mock_submit; b2.cancel = hs_scsi_mock_cancel;
    memset(&rt, 0, sizeof(rt)); rt.mem = hs_vt_mem_get(&env2.mem);
    rt.lock = hs_vt_lock_get(&env2.lock); rt.irq = hs_virtio_test_irq_cb;
    rt.irq_usr = &env2.irq; rt.transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_2;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_init(&tmp, &b2, &rt) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    return true;
}
int main(void) { return run() ? 0 : 1; }
