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

    hs_i2c_make_read_req(&g_env.mem, 0, 0, 1, 0x50,
            HS_COMMON_VIRTIO_I2C_FLAGS_M_RD, 5, 0x10000, 0x10300, 0x10400);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10400, 0xaa);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.xfer_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_is_read == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_flags == HS_COMMON_VIRTIO_I2C_FLAGS_M_RD);
    HS_VIRTIO_TEST_CHECK(g_mock.write_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 5);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10400) == 0);
    for(uint32_t i = 0; i < 4; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10300 + i) ==
                (uint8_t)(0x40 + i));
    }

    /* 零长度读请求 */
    hs_i2c_make_read_req(&g_env.mem, 0, 1, 2, 0x52,
            HS_COMMON_VIRTIO_I2C_FLAGS_M_RD, 1, 0x10000, 0x10300, 0x10400);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.xfer_calls == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10400) == 0);

    /* 多描述符读 in 分散到两个段 */
    uint8_t hdr[8] = { 0x52, 0, 0, 0, 2, 0, 0, 0 };
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10000, hdr, 8);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x10000, 8,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 1, 0x10300, 2,
            HS_COMMON_VIRTIO_DESC_F_WRITE | HS_COMMON_VIRTIO_DESC_F_NEXT, 2);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 2, 0x10310, 2,
            HS_COMMON_VIRTIO_DESC_F_WRITE | HS_COMMON_VIRTIO_DESC_F_NEXT, 3);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 3, 0x10400, 1,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 2, 0, 3);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.xfer_calls == 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 2) == 5);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10300) == 0x40);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10301) == 0x41);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10310) == 0x42);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10311) == 0x43);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10400) == 0);
    hs_common_virtio_i2c_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
