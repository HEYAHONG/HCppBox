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
    hs_mem_req_store(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x100000, 2);
    hs_mem_publish_req(&g_env.mem, 0, 0, 0x8000, 24, 0x9000, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_mem_req_store(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_MEM_REQ_UNPLUG_ALL, 0xdeadbeef, 55);
    hs_mem_publish_req(&g_env.mem, 0, 1, 0x8400, 24, 0x9400, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0x9400) == HS_COMMON_VIRTIO_MEM_RESP_ACK);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 40) == 0);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 32) == 0x2000);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    /* BUSY 不变 */
    hs_mem_req_store(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x100000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 2, 0x8000, 24, 0x9000, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    g_mock.unplug_all_result = HS_COMMON_VIRTIO_MEM_BACKEND_BUSY;
    hs_mem_req_store(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_MEM_REQ_UNPLUG_ALL, 0, 0);
    hs_mem_publish_req(&g_env.mem, 0, 3, 0x8800, 24, 0x9800, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0x9800) == HS_COMMON_VIRTIO_MEM_RESP_BUSY);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 40) == 0x1000);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 32) == 0x2000);
    /* PENDING 后 poll 完成 ACK */
    g_mock.unplug_all_result = HS_COMMON_VIRTIO_MEM_BACKEND_PENDING;
    hs_mem_req_store(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_MEM_REQ_UNPLUG_ALL, 0, 0);
    hs_mem_publish_req(&g_env.mem, 0, 4, 0x8c00, 24, 0x9c00, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 4);
    g_mock.poll_ready = 1;
    g_mock.pending_complete_result = HS_COMMON_VIRTIO_MEM_BACKEND_ACK;
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 5);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0x9c00) == HS_COMMON_VIRTIO_MEM_RESP_ACK);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 40) == 0);
    hs_common_virtio_mem_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
