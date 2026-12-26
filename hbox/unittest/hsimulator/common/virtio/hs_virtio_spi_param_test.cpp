#include "hs_virtio_spi_test_common.h"

static hs_common_virtio_spi_t g_dev;
static hs_vt_env_t g_env;
static hs_spi_test_mock_t g_mock;
static hs_common_virtio_spi_backend_t g_backend;

static bool submit_and_expect(uint16_t idx, uint32_t tx_len, uint32_t rx_len,
        uint8_t expect_result, uint32_t expect_calls)
{
    hs_spi_make_chain(&g_env.mem, (uint16_t)((idx - 1u) % 4u), idx,
            0x10000, 0x10100, tx_len, 0x10300, rx_len, 0x10400);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10400, 0xee);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.transfer_calls == expect_calls);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10400) == expect_result);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == idx);
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_spi_setup(&g_dev, &g_env, &g_mock, &g_backend, 2, NULL) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    uint16_t idx = 1;

    hs_spi_set_head(&g_env.mem, 0x10000, 2, 8, 0, 0, 0, 0, 1000000, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 0, 0, 0, 0, 0, 1000000, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 4, 0, 0, 0, 0, 1000000, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 2, 0, 0, 0, 1000000, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    /* reserved 非 0 */
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 0, 1000000, 0, 0, 0, 0);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10005, 0x01);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    /* mode 高位非 0 */
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 32, 1000000, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    /* nbits 非法值 */
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 3, 0, 0, 1000000, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 16, 0, 1000000, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    /* freq=0 / 超限；delay 超限 */
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 0, 2000000, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 0, 1000000, 1001, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 0, 1000000, 0, 1001, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 0, 1000000, 0, 0, 1001, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 0, 1000000, 0, 0, 0, 1001);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    /* 全通过调用后端，参数原样传递 */
    hs_spi_set_head(&g_env.mem, 0x10000, 1, 8, 1, 2, 8, 0x1f, 1000000, 1000, 1000, 1000, 1000);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 3, 3, 0, 1));
    HS_VIRTIO_TEST_CHECK(g_mock.last_head.cs_change == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_head.tx_nbits == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.last_head.rx_nbits == 8);
    HS_VIRTIO_TEST_CHECK(g_mock.last_head.mode == 0x1f);
    HS_VIRTIO_TEST_CHECK(g_mock.last_head.word_delay_ns == 1000);
    hs_common_virtio_spi_deinit(&g_dev);

    /* 能力受限配置：模式/方向位宽不支持 -> PARAM_ERR */
    hs_common_virtio_spi_config_t cfg = hs_spi_default_config();
    cfg.cs_change_supported = 0;
    cfg.tx_nbits_supported = 0x01;
    cfg.rx_nbits_supported = 0x01;
    cfg.mode_func_supported = 0x05;
    cfg.max_word_delay_ns = 0;
    cfg.max_cs_setup_ns = 0;
    cfg.max_cs_hold_ns = 0;
    cfg.max_cs_inactive_ns = 0;
    HS_VIRTIO_TEST_CHECK(hs_spi_setup(&g_dev, &g_env, &g_mock, &g_backend, 2, &cfg) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    idx = 1;
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 1, 0, 0, 0, 1000000, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 4, 0, 0, 1000000, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 1, 1000000, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 2, 1000000, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 4, 1000000, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 8, 1000000, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 16, 1000000, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 0, 1000000, 1, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(submit_and_expect(idx++, 0, 2, 1, 0));
    hs_common_virtio_spi_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
