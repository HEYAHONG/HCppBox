#include "hs_virtio_i2c_test_common.h"

static hs_common_virtio_i2c_t g_dev;
static hs_vt_env_t g_env;
static hs_i2c_test_mock_t g_mock;
static hs_common_virtio_i2c_backend_t g_backend;

static bool one_req(uint16_t idx, uint32_t flags, uint32_t mode, uint8_t expect_status,
        uint32_t expect_calls)
{
    g_mock.mode = mode;
    hs_i2c_make_write_req(&g_env.mem, 0, (uint16_t)((idx - 1u) % 4u), idx, 0x50, flags, 1,
            0x10000, 0x10100, 0x10200);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.xfer_calls == expect_calls);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10200) == expect_status);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == idx);
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_i2c_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_I2C_F_ZERO_LENGTH_REQUEST }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);

    /* 组内失败 -> 后续组员跳过后端，组末 FAIL_NEXT=0 清除失败传播 */
    HS_VIRTIO_TEST_CHECK(one_req(1, HS_COMMON_VIRTIO_I2C_FLAGS_FAIL_NEXT,
            HS_I2C_MOCK_ERR, 1, 1));
    HS_VIRTIO_TEST_CHECK(g_dev.group_failed == 1);
    HS_VIRTIO_TEST_CHECK(one_req(2, 0, HS_I2C_MOCK_OK, 1, 1));
    HS_VIRTIO_TEST_CHECK(g_dev.group_failed == 0);
    /* 成功组不乱传播 */
    HS_VIRTIO_TEST_CHECK(one_req(3, HS_COMMON_VIRTIO_I2C_FLAGS_FAIL_NEXT,
            HS_I2C_MOCK_OK, 0, 2));
    HS_VIRTIO_TEST_CHECK(g_dev.group_failed == 0);
    /* 组末失败不影响下一组 */
    HS_VIRTIO_TEST_CHECK(one_req(4, 0, HS_I2C_MOCK_ERR, 1, 3));
    HS_VIRTIO_TEST_CHECK(g_dev.group_failed == 0);
    HS_VIRTIO_TEST_CHECK(one_req(5, 0, HS_I2C_MOCK_OK, 0, 4));
    /* 无终止 FAIL_NEXT 传播 */
    HS_VIRTIO_TEST_CHECK(one_req(6, HS_COMMON_VIRTIO_I2C_FLAGS_FAIL_NEXT,
            HS_I2C_MOCK_ERR, 1, 5));
    HS_VIRTIO_TEST_CHECK(g_dev.group_failed == 1);
    HS_VIRTIO_TEST_CHECK(one_req(7, HS_COMMON_VIRTIO_I2C_FLAGS_FAIL_NEXT,
            HS_I2C_MOCK_OK, 1, 5));
    HS_VIRTIO_TEST_CHECK(g_dev.group_failed == 1);
    /* queue_reset 清 group_failed */
    hs_vt_mmio_queue_reset(&g_dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.group_failed == 0);
    hs_common_virtio_i2c_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
