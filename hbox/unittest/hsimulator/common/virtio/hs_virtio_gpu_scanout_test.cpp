#include "hs_virtio_gpu_test_common.h"
static hs_gpu_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_start(&g, 2, {}));
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_2D, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+32, 32);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 32);
    hs_gpu_test_send(&g, 0, 40, 24);
    hs_vt_notify(&g.dev.base, 0);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_SET_SCANOUT, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+32, 16);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 16);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+40, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+44, 1);
    hs_gpu_test_send(&g, 0, 48, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_scanout == 1);
    HS_VIRTIO_TEST_CHECK(g.mock.last_scanout == 0 && g.mock.last_resource == 1);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_SET_SCANOUT, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+40, 3);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+44, 1);
    hs_gpu_test_send(&g, 0, 48, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == HS_COMMON_VIRTIO_GPU_ERR_INVALID_SCANOUT_ID);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_FLUSH, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+32, 16);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 16);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+40, 1);
    hs_gpu_test_send(&g, 0, 48, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_flush == 1);
    g.mock.fail_next = 1; g.mock.fail_status = -22;
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_FLUSH, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+40, 1);
    hs_gpu_test_send(&g, 0, 48, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    hs_common_virtio_gpu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
