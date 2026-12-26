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
    /* 可读不足固定头 -> error_response 清 [0,min(wlen,need)) */
    hs_scsi_publish_next(&g_env.mem, 2, 0x30000, 20, 0x10000, 12 + 96);
    memset(g_env.mem.buf + 0x30000, 0, 20);
    hs_vt_notify(&g_dev.base, 2);
    uint32_t sense_len, residual; uint16_t qual; uint8_t status, response;
    hs_scsi_parse_resp(&g_env.mem, 0x10000, &sense_len, &residual, &qual, &status, &response);
    HS_VIRTIO_TEST_CHECK(response == HS_COMMON_VIRTIO_SCSI_S_FAILURE);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 0) == 12 + 96);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 0);
    /* wlen <12 -> used0 不写 */
    hs_scsi_publish_next(&g_env.mem, 2, 0x30000, 20, 0x10400, 8);
    uint8_t canary[8]; memset(canary, 0xCC, sizeof(canary));
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10400, canary, 8);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10400] == 0xCC);
    /* wlen 12..need -> clear wlen used wlen */
    hs_scsi_publish_next(&g_env.mem, 2, 0x30000, 20, 0x10800, 50);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 2) == 50);
    hs_scsi_parse_resp(&g_env.mem, 0x10800, &sense_len, &residual, &qual, &status, &response);
    HS_VIRTIO_TEST_CHECK(response == HS_COMMON_VIRTIO_SCSI_S_FAILURE);
    /* sense_len/data_in_len 钳制与非法 response 映射 */
    uint32_t rlen = hs_scsi_make_req(&g_env.mem, 0x30400, 0, 1, 32, false, 0, 0, 0);
    g_mock.result.response = 0x77;
    g_mock.result.sense_len = 1000;
    g_mock.result.data_in_len = 1000;
    g_mock.result.status = 0x33;
    hs_scsi_submit_req(&g_dev, &g_env, 2, 0x30400, rlen, 0x10c00, 12 + 96 + 64);
    hs_scsi_parse_resp(&g_env.mem, 0x10c00, &sense_len, &residual, &qual, &status, &response);
    HS_VIRTIO_TEST_CHECK(response == HS_COMMON_VIRTIO_SCSI_S_FAILURE);
    HS_VIRTIO_TEST_CHECK(sense_len == 96);
    HS_VIRTIO_TEST_CHECK(status == 0x33);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, 3) == 12 + 96 + 64);
    /* bad LUN -> BAD_TARGET 不调用后端 */
    g_mock.lun_exists = 0;
    uint32_t calls = g_mock.submit_calls;
    g_mock.result.response = 0; g_mock.result.sense_len = 0; g_mock.result.data_in_len = 0;
    hs_scsi_submit_req(&g_dev, &g_env, 2, 0x30800, rlen, 0x11000, 12 + 96);
    hs_scsi_parse_resp(&g_env.mem, 0x11000, &sense_len, &residual, &qual, &status, &response);
    HS_VIRTIO_TEST_CHECK(response == HS_COMMON_VIRTIO_SCSI_S_BAD_TARGET);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == calls);
    g_mock.lun_exists = 1;
    /* 多描述符链 */
    hs_scsi_make_req(&g_env.mem, 0x31000, 0, 2, 32, false, 0, 0, 0);
    uint64_t desc = hs_vt_q_base(2, 0);
    uint32_t ring = hs_scsi_test_slot_seq[2] % 8u;
    uint32_t d = ring * 2u;
    hs_scsi_test_slot_seq[2]++; hs_scsi_test_avail_idx[2]++;
    hs_vt_split_desc(&g_env.mem, desc, d, 0x31000, 20, HS_COMMON_VIRTIO_DESC_F_NEXT, d + 1);
    hs_vt_split_desc(&g_env.mem, desc, d + 1, 0x31000 + 20, 31, HS_COMMON_VIRTIO_DESC_F_NEXT, d + 2);
    hs_vt_split_desc(&g_env.mem, desc, d + 2, 0x11400, 12 + 96, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 2, ring, (uint16_t)d, hs_scsi_test_avail_idx[2]);
    g_mock.result.response = 0; g_mock.result.data_in_len = 0;
    hs_vt_notify(&g_dev.base, 2);
    hs_scsi_parse_resp(&g_env.mem, 0x11400, &sense_len, &residual, &qual, &status, &response);
    HS_VIRTIO_TEST_CHECK(response == 0);
    /* B5：sense_size 溢出（u32 回绕）必须早退 FAILURE、used<=wlen、不调用后端、不越界 */
    const uint32_t huge_sense[2] = { 0xfffffff8u, 0xffffffffu };
    for(uint32_t k = 0; k < 2; k++)
    {
        uint32_t big = huge_sense[k];
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 20,
                (const uint8_t *)&big, 4, false) == HS_COMMON_VIRTIO_OK);
        uint32_t rlen2 = hs_scsi_make_req(&g_env.mem, 0x31800, 0, 9, 32, false, 0, 0, 0);
        uint32_t sub_calls = g_mock.submit_calls;
        uint16_t used_before = hs_vt_q_used_idx(&g_env.mem, 2);
        uint8_t canary[8]; memset(canary, 0xA5, sizeof(canary));
        hs_virtio_test_mem_store_bytes(&g_env.mem, 0x11a00, canary, sizeof(canary));
        hs_scsi_submit_req(&g_dev, &g_env, 2, 0x31800, rlen2, 0x11800, 512);
        hs_scsi_parse_resp(&g_env.mem, 0x11800, &sense_len, &residual, &qual,
                &status, &response);
        HS_VIRTIO_TEST_CHECK(response == HS_COMMON_VIRTIO_SCSI_S_FAILURE);
        HS_VIRTIO_TEST_CHECK(sense_len == 0 && residual == 0);
        HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 2) == used_before + 1);
        HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 2, used_before) == 512);
        HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == sub_calls);
        HS_VIRTIO_TEST_CHECK(memcmp(canary, g_env.mem.buf + 0x11a00, 8) == 0);
    }
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
