#include "hs_virtio_mem_test_common.h"

static hs_common_virtio_mem_t g_dev;
static hs_vt_env_t g_env;
static hs_mem_test_mock_t g_mock;
static hs_common_virtio_mem_backend_t g_backend;

static bool setup_ready(void)
{
    hs_common_virtio_mem_backend_config_t cfg;
    hs_mem_default_config(&cfg);
    cfg.usable_region_size = 0x3000;
    cfg.requested_size = 0x2000;
    if(hs_mem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_mem_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_vt_q_setup_split(&g_dev.base, 0, 32) == NULL) return false;
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_ready());
    hs_mem_req_store(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x100000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 0, 0x8000, 24, 0x9000, 10);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0x9000) == HS_COMMON_VIRTIO_MEM_RESP_ACK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 10);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 40) == 0x1000);
    HS_VIRTIO_TEST_CHECK(g_mock.set_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    /* 已 plugged ERROR */
    hs_mem_req_store(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x100000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 1, 0x8400, 24, 0x9400, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0x9400) == HS_COMMON_VIRTIO_MEM_RESP_ERROR);
    HS_VIRTIO_TEST_CHECK(g_mock.set_calls == 1);
    /* nb=0 ERROR */
    hs_mem_req_store(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x101000, 0);
    hs_mem_publish_req(&g_env.mem, 0, 2, 0x8800, 24, 0x9800, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0x9800) == HS_COMMON_VIRTIO_MEM_RESP_ERROR);
    /* 超 requested NACK */
    hs_mem_req_store(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x101000, 2);
    hs_mem_publish_req(&g_env.mem, 0, 3, 0x8c00, 24, 0x9c00, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0x9c00) == HS_COMMON_VIRTIO_MEM_RESP_NACK);
    /* BUSY / ERROR 透传 */
    g_mock.set_result = HS_COMMON_VIRTIO_MEM_BACKEND_BUSY;
    hs_mem_req_store(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x101000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 4, 0x8000, 24, 0x9000, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0x9000) == HS_COMMON_VIRTIO_MEM_RESP_BUSY);
    g_mock.set_result = HS_COMMON_VIRTIO_MEM_BACKEND_ERROR;
    hs_mem_req_store(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x101000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 5, 0x8000, 24, 0x9000, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0x9000) == HS_COMMON_VIRTIO_MEM_RESP_ERROR);
    /* 未知类型 ERROR */
    hs_mem_req_store(&g_env.mem, 0x8000, 99, 0, 0);
    hs_mem_publish_req(&g_env.mem, 0, 6, 0x8000, 24, 0x9000, 10);
    hs_vt_notify(&g_dev.base, 0);
    (void)hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0x9000) == HS_COMMON_VIRTIO_MEM_RESP_ERROR);
    hs_common_virtio_mem_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
