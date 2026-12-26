#include "hs_virtio_gpu_test_common.h"
static hs_gpu_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_start(&g, 2, {HS_COMMON_VIRTIO_GPU_F_RESOURCE_BLOB, HS_COMMON_VIRTIO_GPU_F_VIRGL, HS_COMMON_VIRTIO_GPU_F_BLOB_ALIGNMENT}));
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_BLOB, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 10);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, VIRTIO_GPU_BLOB_MEM_HOST3D);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+32, VIRTIO_GPU_BLOB_FLAG_USE_MAPPABLE);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 0);
    hs_m5_mem_wr64(&g.env, HS_GPU_TEST_REQ+48, 4096);
    hs_gpu_test_send(&g, 0, 56, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_NODATA);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_MAP_BLOB, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 10);
    hs_m5_mem_wr64(&g.env, HS_GPU_TEST_REQ+32, 4096);
    hs_gpu_test_send(&g, 0, 40, 32);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_MAP_INFO);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0], &g.env) == 32);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_GPU_TEST_RESP+24) == 1);
    HS_VIRTIO_TEST_CHECK((hs_m5_mem_rd32(&g.env, HS_GPU_TEST_RESP+24) & 0xfffffff0u) == 0);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_MAP_BLOB, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 10);
    hs_m5_mem_wr64(&g.env, HS_GPU_TEST_REQ+32, 4096);
    hs_gpu_test_send(&g, 0, 40, 32);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_UNMAP_BLOB, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 10);
    hs_gpu_test_send(&g, 0, 32, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_NODATA);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_map_blob == 1 && g.mock.calls_unmap_blob == 1);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_MAP_BLOB, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 10);
    hs_m5_mem_wr64(&g.env, HS_GPU_TEST_REQ+32, 1);
    hs_gpu_test_send(&g, 0, 40, 32);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    hs_common_virtio_gpu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
