#include "hs_virtio_i2c_test_common.h"

static hs_common_virtio_i2c_t g_dev;
static hs_vt_env_t g_env;
static hs_i2c_test_mock_t g_mock;
static hs_common_virtio_i2c_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_i2c_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_I2C_F_ZERO_LENGTH_REQUEST }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);

    uint8_t tx[4] = { 0x11, 0x22, 0x33, 0x44 };
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10100, tx, sizeof(tx));
    hs_i2c_make_write_req(&g_env.mem, 0, 0, 1, 0x50, 0, 4,
            0x10000, 0x10100, 0x10200);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10002, 0x55);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10200, 0xaa);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.xfer_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.xfer_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_addr == 0x50);
    HS_VIRTIO_TEST_CHECK(g_mock.last_flags == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_is_read == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_tx_len == 4);
    HS_VIRTIO_TEST_CHECK(memcmp(g_mock.last_tx, tx, 4) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_id(&g_env.mem, 0, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 0);
    /* out 内容未被修改 */
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10002) == 0x55);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10103) == 0x44);

    /* 零长度写请求 */
    hs_i2c_make_write_req(&g_env.mem, 0, 1, 2, 0x52, 0, 0,
            0x10000, 0x10100, 0x10200);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10200, 0xaa);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.xfer_calls == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.last_generation == g_dev.priv_generation);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 0);

    /* 10-bit 地址与 FAIL_NEXT 原样传递 */
    hs_i2c_make_write_req(&g_env.mem, 0, 2, 3, 0x3a4, HS_COMMON_VIRTIO_I2C_FLAGS_FAIL_NEXT,
            1, 0x10000, 0x10100, 0x10200);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10100, 0x77);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.last_addr == 0x3a4);
    HS_VIRTIO_TEST_CHECK(g_mock.last_flags == HS_COMMON_VIRTIO_I2C_FLAGS_FAIL_NEXT);

    /* 多描述符/额外 in 字节忽略 */
    uint8_t hdr[8] = { 0x50, 0, 0, 0, 0, 0, 0, 0 };
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10000, hdr, 8);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10100, 0x99);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x10000, 8,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 1, 0x10100, 1,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 2);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 2, 0x10200, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10200, 0xdeadbeefu);
    hs_vt_q_split_publish(&g_env.mem, 0, 3, 0, 4);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.xfer_calls == 4);
    HS_VIRTIO_TEST_CHECK(g_mock.last_tx_len == 1 && g_mock.last_tx[0] == 0x99);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 3) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x10200) == 0xdeadbe00u);
    hs_common_virtio_i2c_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
