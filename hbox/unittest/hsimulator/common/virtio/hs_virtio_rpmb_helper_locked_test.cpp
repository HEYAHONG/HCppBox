#include "hs_virtio_rpmb_test_common.h"

static hs_common_virtio_rpmb_t g_dev;
static hs_vt_env_t g_env;
static hs_rpmb_test_mock_t g_mock;
static hs_common_virtio_rpmb_backend_t g_backend;
static const uint8_t g_key[32] = { 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,
        17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32 };
static bool setup_v2(void)
{
    if(hs_rpmb_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) != HS_COMMON_VIRTIO_OK) return false;
    return hs_rpmb_ready(&g_dev, &g_env);
}
static bool setup_key(void)
{
    if(!setup_v2()) return false;
    hs_rpmb_program_key_simple(&g_dev, &g_env, &g_mock, g_key);
    return g_mock.key_present == 1;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_key());
    uint8_t nonce[16] = { 9,8,7,6 };
    hs_rpmb_frame_set(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_RPMB_REQ_GET_WRITE_COUNTER,
            0, 1, 0, NULL, nonce);
    hs_rpmb_publish_next(&g_env.mem, 0x8000, 512, 0x10000, 512);
    hs_vt_notify(&g_dev.base, 0);
    uint8_t buf[12];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_req_read_locked(&g_dev, 500, buf, 12));
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(buf + 6) == 1);
    HS_VIRTIO_TEST_CHECK(hs_rpmb_get16be(buf + 10) == HS_COMMON_VIRTIO_RPMB_REQ_GET_WRITE_COUNTER);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_req_frame_read_locked(&g_dev, 0, 0, buf, 4));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_rpmb_req_frame_read_locked(&g_dev, 1, 0, buf, 4));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_rpmb_req_read_locked(&g_dev, 508, buf, 8));
    uint8_t zero[8] = {0};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_req_write_locked(&g_dev, 0, zero, 8));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_rpmb_req_write_locked(&g_dev, 508, zero, 8));
    /* 锁内调用不二次加锁 */
    hs_common_virtio_device_lock(&g_dev.base);
    uint32_t depth = g_env.lock.depth;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_req_frame_read_locked(&g_dev, 0, 0, buf, 4));
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == depth);
    hs_common_virtio_device_unlock(&g_dev.base);
    /* 公共包装 lock/unlock/irq_flush 锁外 */
    uint32_t locks = g_env.lock.lock_calls;
    uint32_t unlocks = g_env.lock.unlock_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_req_read(&g_dev, 0, buf, 4));
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == locks + 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_calls == unlocks + 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.irq_in_lock == 0);
    (void)hs_vt_loop(&g_dev.base);
    /* 完成后 helper 失效 */
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_rpmb_req_read(&g_dev, 0, buf, 4));
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == 0);
    hs_common_virtio_rpmb_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
