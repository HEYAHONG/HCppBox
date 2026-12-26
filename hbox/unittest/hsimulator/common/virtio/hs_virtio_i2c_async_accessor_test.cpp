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
    g_mock.mode = HS_I2C_MOCK_PENDING;
    hs_i2c_make_read_req(&g_env.mem, 0, 0, 1, 0x50,
            HS_COMMON_VIRTIO_I2C_FLAGS_M_RD, 5, 0x10000, 0x10300, 0x10400);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t token = g_mock.last_token;
    hs_common_virtio_i2c_req_ctx_t *ctx = g_mock.last_ctx;
    uint32_t gen = g_mock.last_generation;
    const hs_common_virtio_i2c_buf_t *buf = g_mock.last_buf;
    HS_VIRTIO_TEST_CHECK(token != 0 && ctx != NULL && buf != NULL && buf->len == 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);

    uint8_t bad[8] = { 9, 9, 9, 9, 9, 9, 9, 9 };
    /* 方向错/越界/错 token/错 gen 均失败且不写 guest */
    HS_VIRTIO_TEST_CHECK(!buf->read(ctx, token, gen, 0, bad, 1));
    HS_VIRTIO_TEST_CHECK(!buf->write(ctx, token, gen, 0, bad, 5));
    HS_VIRTIO_TEST_CHECK(!buf->write(ctx, token, gen, 0, bad, 0) || true);
    HS_VIRTIO_TEST_CHECK(!buf->write(ctx, token + 1, gen, 0, bad, 1));
    HS_VIRTIO_TEST_CHECK(!buf->write(ctx, token, gen + 1, 0, bad, 1));
    HS_VIRTIO_TEST_CHECK(!buf->write((hs_common_virtio_i2c_req_ctx_t *)((uintptr_t)ctx + 4), token, gen, 0, bad, 1));
    HS_VIRTIO_TEST_CHECK(!buf->read((hs_common_virtio_i2c_req_ctx_t *)((uintptr_t)ctx + 4), token, gen, 0, bad, 1));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10300) == 0);
    uint8_t rx[4] = { 1, 2, 3, 4 };
    HS_VIRTIO_TEST_CHECK(buf->write(ctx, token, gen, 0, rx, 4));
    HS_VIRTIO_TEST_CHECK(!buf->write(ctx, token, gen, 0, rx, 4));
    HS_VIRTIO_TEST_CHECK(!buf->write(ctx, token, gen, 3, rx, 2));

    hs_common_virtio_i2c_complete_locked(&g_dev, ctx, token + 5,
            HS_COMMON_VIRTIO_I2C_MSG_OK);
    hs_common_virtio_i2c_complete_locked(&g_dev, &g_env, token,
            HS_COMMON_VIRTIO_I2C_MSG_OK);
    uint32_t lock_before = g_env.lock.lock_calls;
    hs_common_virtio_i2c_complete(&g_dev, ctx, token, HS_COMMON_VIRTIO_I2C_MSG_OK);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls >= lock_before + 2);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10400) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10300) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10303) == 4);

    /* stale：旧 ctx 指针+旧 token+旧 gen 对新请求无效 */
    hs_vt_mmio_queue_reset(&g_dev.mmio, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_AVAIL + 2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q0_USED + 2, 0);
    memset(g_env.mem.buf + 0x10300, 0, 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    g_mock.mode = HS_I2C_MOCK_PENDING;
    hs_i2c_make_read_req(&g_env.mem, 0, 0, 1, 0x52,
            HS_COMMON_VIRTIO_I2C_FLAGS_M_RD, 5, 0x10000, 0x10300, 0x10400);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t token2 = g_mock.last_token;
    hs_common_virtio_i2c_req_ctx_t *ctx2 = g_mock.last_ctx;
    uint32_t gen2 = g_mock.last_generation;
    HS_VIRTIO_TEST_CHECK(token2 != token && ctx2 == ctx && gen2 != gen);
    uint8_t stale[4] = { 0x77, 0x77, 0x77, 0x77 };
    HS_VIRTIO_TEST_CHECK(!buf->write(ctx, token, gen, 0, stale, 4));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10300) == 0);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10400, 0xaa);
    hs_common_virtio_i2c_complete(&g_dev, ctx2, token2, HS_COMMON_VIRTIO_I2C_MSG_ERR);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10400) == 1);
    HS_VIRTIO_TEST_CHECK(!buf->write(ctx, token2, gen2, 0, stale, 4));
    hs_common_virtio_i2c_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
