#include "hs_virtio_scsi_test_common.h"

static hs_common_virtio_scsi_t g_dev;
static hs_vt_env_t g_env;
static hs_scsi_test_mock_t g_mock;
static hs_common_virtio_scsi_backend_t g_backend;

static bool setup_inout(void)
{
    hs_common_virtio_scsi_backend_config_t cfg;
    hs_scsi_default_config(&cfg); cfg.supports_inout = 1;
    if(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_scsi_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    for(uint32_t q = 0; q < 4; q++)
        if(hs_vt_q_setup_split(&g_dev.base, q, 32) == NULL) return false;
    return true;
}
static bool setup_default(void)
{
    if(hs_scsi_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_scsi_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    for(uint32_t q = 0; q < 4; q++)
        if(hs_vt_q_setup_split(&g_dev.base, q, 32) == NULL) return false;
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_inout());
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    uint32_t rlen = hs_scsi_make_req(&g_env.mem, 0x30000, 0, 0x88, 32, false, 0, 0, 64);
    for(uint32_t i = 0; i < 64; i++) g_env.mem.buf[0x30000 + 19 + 32 + i] = (uint8_t)(i + 1);
    for(uint32_t i = 0; i < 32; i++) g_env.mem.buf[0x30000 + 19 + i] = (uint8_t)(0x90 + i);
    hs_scsi_publish_next(&g_env.mem, 2, 0x30000, rlen, 0x10000, 12 + 96 + 16);
    hs_vt_notify(&g_dev.base, 2);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    uint8_t buf[64];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_req_read(&g_dev, token, 0, buf, 19));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_req_read_cdb(&g_dev, token, buf, 32));
    HS_VIRTIO_TEST_CHECK(buf[0] == 0x90 && buf[31] == 0xAF);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_req_read_cdb(&g_dev, token, buf, 33));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_req_read_dataout(&g_dev, token, 0, buf, 64));
    HS_VIRTIO_TEST_CHECK(buf[0] == 1 && buf[63] == 64);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_req_read_dataout(&g_dev, token, 1, buf, 64));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_req_read(&g_dev, token, rlen - 1, buf, 2));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_req_read(&g_dev, token, 0, NULL, 1));
    uint8_t wbuf[16]; memset(wbuf, 0x77, sizeof(wbuf));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_req_write_datain(&g_dev, token, 0, wbuf, 16));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_req_write_datain(&g_dev, token, 0, wbuf, 17));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_req_write_sense(&g_dev, token, 0, wbuf, 16));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_req_write_sense(&g_dev, token, 80, wbuf, 17));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_req_write(&g_dev, token, 0, wbuf, 12));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_req_write(&g_dev, token, 0, wbuf, 1) == false);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_req_write_pi_in(&g_dev, token, 0, wbuf, 1));
    /* 锁成对 */
    uint32_t locks = g_env.lock.lock_calls;
    uint32_t unlocks = g_env.lock.unlock_calls;
    uint8_t cdb2[32];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_req_read_cdb(&g_dev, token, cdb2, 32));
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == locks + 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_calls == unlocks + 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == 0);
    /* reset 后 stale token 返回 false */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    (void)ctx;
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_req_read(&g_dev, token, 0, buf, 4));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_req_read_cdb(&g_dev, token, buf, 4));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_scsi_req_write_sense(&g_dev, token, 0, buf, 4));
    hs_common_virtio_scsi_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
