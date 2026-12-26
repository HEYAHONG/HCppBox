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
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_get_size() >= sizeof(hs_common_virtio_scsi_t));
    HS_VIRTIO_TEST_CHECK(setup_default());
    HS_VIRTIO_TEST_CHECK(g_dev.base.device_id == 8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 36);
    uint8_t b[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, b, 4, false) ==
            HS_COMMON_VIRTIO_OK && hs_common_virtio_decode_u32(b, false) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 4, b, 4, false) ==
            HS_COMMON_VIRTIO_OK && hs_common_virtio_decode_u32(b, false) == 32);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 8, b, 4, false) ==
            HS_COMMON_VIRTIO_OK && hs_common_virtio_decode_u32(b, false) == 1024);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 12, b, 4, false) ==
            HS_COMMON_VIRTIO_OK && hs_common_virtio_decode_u32(b, false) == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 16, b, 4, false) ==
            HS_COMMON_VIRTIO_OK && hs_common_virtio_decode_u32(b, false) == 16);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 20, b, 4, false) ==
            HS_COMMON_VIRTIO_OK && hs_common_virtio_decode_u32(b, false) == 96);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 24, b, 4, false) ==
            HS_COMMON_VIRTIO_OK && hs_common_virtio_decode_u32(b, false) == 32);
    uint8_t b2[2];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 28, b2, 2, false) ==
            HS_COMMON_VIRTIO_OK && hs_common_virtio_decode_u16(b2, false) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 30, b2, 2, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 32, b, 4, false) ==
            HS_COMMON_VIRTIO_OK && hs_common_virtio_decode_u32(b, false) == 16383);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 36, b, 4, false) ==
            HS_COMMON_VIRTIO_ERR_RANGE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_loop(&g_dev) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_scsi_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);
    hs_common_virtio_scsi_backend_config_t cfg;
    hs_scsi_default_config(&cfg); cfg.num_queues = 0;
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_scsi_default_config(&cfg); cfg.seg_max = 0;
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_scsi_default_config(&cfg); cfg.max_channel = 1;
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_scsi_default_config(&cfg); cfg.max_target = 256;
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_scsi_default_config(&cfg); cfg.max_lun = 16384;
    HS_VIRTIO_TEST_CHECK(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    return true;
}
int main(void) { return run() ? 0 : 1; }
