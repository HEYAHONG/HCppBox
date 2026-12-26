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
    g_mock.mode = HS_SPI_MOCK_PENDING;
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 0, 1000000, 0, 0, 0, 0);
    hs_spi_make_chain(&g_env.mem, 0, 1, 0x10000, 0x10100, 0, 0x10300, 4, 0x10400);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t token = g_mock.last_token;
    hs_common_virtio_spi_req_ctx_t *ctx = g_mock.last_ctx;
    uint32_t gen = g_mock.last_generation;
    const hs_common_virtio_spi_buf_t *rx = g_mock.last_rx;
    const hs_common_virtio_spi_buf_t *tx = g_mock.last_tx;
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL && rx != NULL && tx != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);

    uint8_t data[4] = { 1, 2, 3, 4 };
    /* 方向错、乱序、越界、错 token/gen 均失败 */
    HS_VIRTIO_TEST_CHECK(!tx->read(ctx, token, gen, 0, data, 0) || tx->len == 0);
    HS_VIRTIO_TEST_CHECK(!rx->read(ctx, token, gen, 0, data, 1));
    HS_VIRTIO_TEST_CHECK(!tx->write(ctx, token, gen, 0, data, 1));
    HS_VIRTIO_TEST_CHECK(!rx->write(ctx, token, gen, 2, data, 2));
    HS_VIRTIO_TEST_CHECK(!rx->write(ctx, token + 1, gen, 0, data, 2));
    HS_VIRTIO_TEST_CHECK(!rx->write(ctx, token, gen + 1, 0, data, 2));
    HS_VIRTIO_TEST_CHECK(!rx->write((hs_common_virtio_spi_req_ctx_t *)((uintptr_t)ctx + 4), token, gen, 0, data, 2));
    HS_VIRTIO_TEST_CHECK(!tx->read((hs_common_virtio_spi_req_ctx_t *)((uintptr_t)ctx + 4), token, gen, 0, data, 1));
    /* 顺序写满 */
    HS_VIRTIO_TEST_CHECK(rx->write(ctx, token, gen, 0, data, 2));
    HS_VIRTIO_TEST_CHECK(!rx->write(ctx, token, gen, 0, data, 2));
    HS_VIRTIO_TEST_CHECK(rx->write(ctx, token, gen, 2, data + 2, 2));
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);

    /* 公共 complete 锁语义，只记录由 loop 写 result/used */
    uint32_t lock_before = g_env.lock.lock_calls;
    hs_common_virtio_spi_complete(&g_dev, ctx, token,
            HS_COMMON_VIRTIO_SPI_BACKEND_OK);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls >= lock_before + 2);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 5);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10400) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10300) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10303) == 4);

    /* 一次活跃 loop 处理全部可处理链 */
    g_mock.mode = HS_SPI_MOCK_OK;
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_AVAIL + 2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_USED + 2, 0);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    hs_spi_set_head(&g_env.mem, 0x10000, 0, 8, 0, 0, 0, 0, 1000000, 0, 0, 0, 0);
    hs_spi_set_head(&g_env.mem, 0x11000, 1, 8, 0, 0, 0, 0, 1000000, 0, 0, 0, 0);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x10000, 32,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 1, 0x10300, 1,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 2, 0x11000, 32,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 3);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 3, 0x11300, 1,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 0, 0, 1);
    hs_vt_q_split_publish(&g_env.mem, 0, 1, 2, 2);
    uint32_t calls = g_mock.transfer_calls;
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.transfer_calls == calls);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.transfer_calls == calls + 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_id(&g_env.mem, 0, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_id(&g_env.mem, 0, 1) == 2);
    hs_common_virtio_spi_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
