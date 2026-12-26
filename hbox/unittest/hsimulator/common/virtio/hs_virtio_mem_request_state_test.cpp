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
    hs_mem_req_store(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x100000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 0, 0x8000, 24, 0x9000, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    hs_mem_req_store(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_MEM_REQ_STATE, 0x100000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 1, 0x8400, 24, 0x9400, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0x9400) == HS_COMMON_VIRTIO_MEM_RESP_ACK);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_state(&g_env.mem, 0x9400) == HS_COMMON_VIRTIO_MEM_STATE_PLUGGED);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 1) == 10);
    hs_mem_req_store(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_MEM_REQ_STATE, 0x101000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 2, 0x8800, 24, 0x9800, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_state(&g_env.mem, 0x9800) == HS_COMMON_VIRTIO_MEM_STATE_UNPLUGGED);
    hs_mem_req_store(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_MEM_REQ_STATE, 0x100000, 2);
    hs_mem_publish_req(&g_env.mem, 0, 3, 0x8c00, 24, 0x9c00, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_state(&g_env.mem, 0x9c00) == HS_COMMON_VIRTIO_MEM_STATE_MIXED);
    /* 越界/未对齐 ERROR 不调用后端 */
    uint32_t calls = g_mock.set_calls;
    hs_mem_req_store(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_MEM_REQ_STATE, 0x100000, 0);
    hs_mem_publish_req(&g_env.mem, 0, 4, 0x8000, 24, 0x9000, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0x9000) == HS_COMMON_VIRTIO_MEM_RESP_ERROR);
    hs_mem_req_store(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_MEM_REQ_STATE, 0x100800, 1);
    hs_mem_publish_req(&g_env.mem, 0, 5, 0x8400, 24, 0x9400, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0x9400) == HS_COMMON_VIRTIO_MEM_RESP_ERROR);
    HS_VIRTIO_TEST_CHECK(g_mock.set_calls == calls);
    hs_common_virtio_mem_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
