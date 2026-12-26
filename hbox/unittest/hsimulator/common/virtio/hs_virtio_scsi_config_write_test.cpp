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
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 32) != NULL);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint8_t v32[4];
    hs_common_virtio_encode_u32(v32, 64, false);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 20, v32, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    uint8_t b[4];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 20, b, 4, false) ==
            HS_COMMON_VIRTIO_OK && hs_common_virtio_decode_u32(b, false) == 64);
    /* 字节/字/跨界写 */
    uint8_t one = 0x80;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 27, &one, 1, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 24, b, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_decode_u32(b, false) & 0xff000000u) == 0x80000000u);
    uint8_t w2[2];
    hs_common_virtio_encode_u16(w2, 128, false);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 24, w2, 2, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 24, b, 4, false) ==
            HS_COMMON_VIRTIO_OK && hs_common_virtio_decode_u32(b, false) == 0x80000080u);
    /* 跨界写通过设备 ops 直接验证（核心 API 拒绝未对齐 4 字节写） */
    uint8_t cross[4] = { 0xAA, 0xBB, 0xCC, 0xDD };
    HS_VIRTIO_TEST_CHECK(g_dev.ops.config_write(&g_dev.base, 22, cross, 4, false) == true);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 20, b, 4, false) ==
            HS_COMMON_VIRTIO_OK &&
            hs_common_virtio_decode_u32(b, false) == 0xBBAA0040u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 24, b, 4, false) ==
            HS_COMMON_VIRTIO_OK &&
            hs_common_virtio_decode_u32(b, false) == 0x8000DDCCu);
    /* 恢复配置值 */
    uint8_t w64[4]; hs_common_virtio_encode_u32(w64, 64, false);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 20, w64, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    uint8_t w32[4]; hs_common_virtio_encode_u32(w32, 32, false);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 24, w32, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    /* 只读字段写忽略 */
    uint32_t gen2 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint8_t four[4] = {9,9,9,9};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, four, 4, false) !=
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen2);
    /* 后续请求按新配置解析；已提交请求快照不变 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 20, v32, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    uint32_t rlen = hs_scsi_make_req(&g_env.mem, 0x30000, 0, 1, 32, false, 0, 0, 0);
    hs_scsi_submit_req(&g_dev, &g_env, 2, 0x30000, rlen, 0x10000, 12 + 64);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.cdb_size == 32 && g_mock.last_view.sense_size == 64);
    uint8_t w96[4]; hs_common_virtio_encode_u32(w96, 96, false);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 20, w96, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    uint32_t used_before = hs_vt_q_used_idx(&g_env.mem, 2);
    uint8_t cdb[32]; memset(cdb, 0, sizeof(cdb));
    hs_common_virtio_scsi_cmd_result_t res; memset(&res, 0, sizeof(res));
    res.response = 0; res.data_in_len = 0;
    hs_common_virtio_scsi_req_complete(&g_dev, g_mock.pending_token, g_mock.pending_ctx, &res);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, used_before) == 12 + 64);
    /* reset 恢复 96/32，不额外 bump */
    hs_common_virtio_device_reset(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_dev.sense_size == 96 && g_dev.cdb_size == 32);
    uint32_t gen3 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_scsi_deinit(&g_dev);
    (void)gen3;
    return true;
}
int main(void) { return run() ? 0 : 1; }
