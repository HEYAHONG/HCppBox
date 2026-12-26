#include "hs_virtio_gpu_test_common.h"
static hs_gpu_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_start(&g, 2, {}));
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_GET_DISPLAY_INFO, VIRTIO_GPU_FLAG_FENCE, 0x123456789ULL, 7, 0);
    hs_gpu_test_send(&g, 0, 24, 408);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_GPU_TEST_RESP+4) == VIRTIO_GPU_FLAG_FENCE);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env, HS_GPU_TEST_RESP+8) == 0x123456789ULL);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_GPU_TEST_RESP+16) == 7);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_GET_DISPLAY_INFO, VIRTIO_GPU_FLAG_INFO_RING_IDX, 0, 0, 0);
    hs_gpu_test_send(&g, 0, 24, 408);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    hs_gpu_test_hdr(&g, 0x9999, 0, 0, 0, 0);
    hs_gpu_test_send(&g, 0, 24, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    g.mock.pending_next = 1;
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_2D, VIRTIO_GPU_FLAG_FENCE, 55, 2, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 4);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+32, 8);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 8);
    hs_gpu_test_send(&g, 0, 40, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_NODATA);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd64(&g.env, HS_GPU_TEST_RESP+8) == 55);
    hs_common_virtio_gpu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
