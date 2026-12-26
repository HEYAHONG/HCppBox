#include "hs_virtio_gpu_test_common.h"
static hs_gpu_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_start(&g, 2, {HS_COMMON_VIRTIO_GPU_F_RESOURCE_BLOB}));
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_BLOB, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 10);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, VIRTIO_GPU_BLOB_MEM_GUEST);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+32, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 1);
    hs_m5_mem_wr64(&g.env, HS_GPU_TEST_REQ+40, 0x1234);
    hs_m5_mem_wr64(&g.env, HS_GPU_TEST_REQ+48, 256);
    hs_m5_mem_wr64(&g.env, HS_GPU_TEST_REQ+56, HS_GPU_TEST_DATA);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+64, 256);
    hs_gpu_test_send(&g, 0, 72, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_NODATA);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_create_blob == 1);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_BLOB, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 11);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 0);
    hs_m5_mem_wr64(&g.env, HS_GPU_TEST_REQ+48, 256);
    hs_gpu_test_send(&g, 0, 56, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_BLOB, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 12);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, VIRTIO_GPU_BLOB_MEM_HOST3D);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 0);
    hs_m5_mem_wr64(&g.env, HS_GPU_TEST_REQ+48, 256);
    hs_gpu_test_send(&g, 0, 56, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    hs_common_virtio_gpu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
