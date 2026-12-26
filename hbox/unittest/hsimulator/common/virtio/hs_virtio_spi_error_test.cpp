#include "hs_virtio_spi_test_common.h"

static hs_common_virtio_spi_t g_dev;
static hs_vt_env_t g_env;
static hs_spi_test_mock_t g_mock;
static hs_common_virtio_spi_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_spi_setup(&g_dev, &g_env, &g_mock, &g_backend, 2, NULL) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);

    /* out<32：in>=1 写 result=PARAM_ERR 到末尾，used=in_len */
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x10000, 16,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 1, 0x10300, 2,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.transfer_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10301) == 1);

    /* in_len==0：used0 has_write=false，不调用后端 */
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x10000, 32, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 1, 0, 2);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.transfer_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 1) == 0);

    /* 后端 TRANS_ERR -> result=2 */
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 0, 1000000, 0, 0, 0, 0);
    g_mock.mode = HS_SPI_MOCK_TRANS_ERR;
    hs_spi_make_chain(&g_env.mem, 2, 3, 0x10000, 0x10100, 0, 0x10300, 3, 0x10400);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.transfer_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 2) == 4);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10400) == 2);

    /* 读成功但 rx 写入不足 -> TRANS_ERR */
    g_mock.mode = HS_SPI_MOCK_OK;
    g_mock.rx_write_limit = 2;
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 0, 1000000, 0, 0, 0, 0);
    hs_spi_make_chain(&g_env.mem, 3, 4, 0x10000, 0x10100, 0, 0x10300, 4, 0x10400);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 3) == 5);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10400) == 2);

    /* 非法参数不调用后端 */
    g_mock.rx_write_limit = 0;
    uint32_t calls = g_mock.transfer_calls;
    hs_spi_set_head(&g_env.mem, 0x10000, 2, 8, 0, 0, 0, 0, 1000000, 0, 0, 0, 0);
    hs_spi_make_chain(&g_env.mem, 0, 5, 0x10000, 0x10100, 0, 0x10300, 2, 0x10400);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.transfer_calls == calls);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10400) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 3);
    hs_common_virtio_spi_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
