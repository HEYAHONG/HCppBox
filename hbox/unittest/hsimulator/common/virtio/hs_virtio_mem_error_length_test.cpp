#include "hs_virtio_mem_test_common.h"

static hs_common_virtio_mem_t g_dev;
static hs_vt_env_t g_env;
static hs_mem_test_mock_t g_mock;
static hs_common_virtio_mem_backend_t g_backend;

static bool setup_ready(void)
{
    if(hs_mem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_mem_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_vt_q_setup_split(&g_dev.base, 0, 32) == NULL) return false;
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_ready());
    /* 可读<2 -> used0 不写 */
    hs_mem_publish_req(&g_env.mem, 0, 0, 0x8000, 1, 0x9000, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x9000] == 0);
    /* 可读 12 字节(2..23) 且可写>=10 -> ERROR used10 */
    hs_mem_publish_req(&g_env.mem, 0, 1, 0x8400, 12, 0x9400, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0x9400) == HS_COMMON_VIRTIO_MEM_RESP_ERROR);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 1) == 10);
    /* 可写<10 -> used0 不执行 */
    hs_mem_req_store(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x100000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 2, 0x8800, 24, 0x9800, 9);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 2) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.set_calls == 0);
    /* 可写>10 只写10 used10，padding 非0忽略，额外可读忽略 */
    hs_mem_req_store(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x100000, 1);
    g_env.mem.buf[0x8c00 + 2] = 0xaa;
    hs_mem_publish_req(&g_env.mem, 0, 3, 0x8c00, 32, 0x9c00, 20);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0x9c00) == HS_COMMON_VIRTIO_MEM_RESP_ACK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 3) == 10);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x9c00 + 10] == 0);
    /* 多描述符链：请求跨两段 */
    hs_mem_req_store(&g_env.mem, 0xa000, HS_COMMON_VIRTIO_MEM_REQ_STATE, 0x100000, 1);
    uint64_t desc = hs_vt_q_base(0, 0);
    hs_vt_split_desc(&g_env.mem, desc, 8, 0xa000, 12, HS_COMMON_VIRTIO_DESC_F_NEXT, 9);
    hs_vt_split_desc(&g_env.mem, desc, 9, 0xa000 + 12, 12, HS_COMMON_VIRTIO_DESC_F_NEXT, 10);
    hs_vt_split_desc(&g_env.mem, desc, 10, 0xb000, 10, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 4, 8, 5);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0xb000) == HS_COMMON_VIRTIO_MEM_RESP_ACK);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_state(&g_env.mem, 0xb000) == HS_COMMON_VIRTIO_MEM_STATE_PLUGGED);
    hs_common_virtio_mem_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
