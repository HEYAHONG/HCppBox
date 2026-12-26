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
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 8) != NULL);

    /* 请求 A: 写请求 desc0..2，额外 out 忽略 */
    uint8_t hdr[8] = { 0x50, 0, 0, 0, 0, 0, 0, 0 };
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10000, hdr, 8);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10100, 0x11);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x10000, 8,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 1, 0x10100, 1,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 2);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 2, 0x10200, 1,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 0, 0, 1);
    /* 请求 B: desc3..5 */
    hdr[0] = 0x52;
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x11000, hdr, 8);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x11100, 0x22);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 3, 0x11000, 8,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 4);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 4, 0x11100, 1,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 5);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 5, 0x11200, 1,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 1, 3, 2);

    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.xfer_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.xfer_calls == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_id(&g_env.mem, 0, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_id(&g_env.mem, 0, 1) == 3);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11200) == 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) == 0);
    hs_common_virtio_i2c_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
