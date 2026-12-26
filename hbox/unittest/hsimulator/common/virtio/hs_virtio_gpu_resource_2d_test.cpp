#include "hs_virtio_gpu_test_common.h"
static hs_gpu_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_start(&g, 2, {}));
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_2D, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 5);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+32, 32);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 32);
    hs_gpu_test_send(&g, 0, 40, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_NODATA);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_create_2d == 1);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_2D, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 5);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+32, 32);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 32);
    hs_gpu_test_send(&g, 0, 40, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_2D, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 6);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, 99);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+32, 32);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 32);
    hs_gpu_test_send(&g, 0, 40, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    g.mock.pending_next = 1;
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_2D, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 7);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, 2);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+32, 16);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 16);
    hs_gpu_test_send(&g, 0, 40, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_NODATA);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_UNREF, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 7);
    hs_gpu_test_send(&g, 0, 32, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_unref == 1);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_NODATA);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_2D, 0, 0, 0, 0);
    hs_gpu_test_send(&g, 0, 24, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0], &g.env) == 24);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    hs_common_virtio_gpu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
