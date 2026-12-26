#include "hs_virtio_gpu_test_common.h"
static hs_gpu_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_start(&g, 2, {}));
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_2D, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 9);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+32, 64);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 64);
    hs_gpu_test_send(&g, 0, 40, 24);
    hs_vt_notify(&g.dev.base, 0);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_UPDATE_CURSOR, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+40, 9);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+44, 3);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+48, 4);
    hs_gpu_test_send(&g, 1, 56, 24);
    hs_vt_notify(&g.dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_cursor_update == 1);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_NODATA);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_MOVE_CURSOR, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 1);
    hs_gpu_test_send(&g, 1, 56, 24);
    hs_vt_notify(&g.dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_cursor_move == 1);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_MOVE_CURSOR, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 7);
    hs_gpu_test_send(&g, 1, 56, 24);
    hs_vt_notify(&g.dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == HS_COMMON_VIRTIO_GPU_ERR_INVALID_SCANOUT_ID);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_UPDATE_CURSOR, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+40, 9);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+44, 64);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+48, 0);
    hs_gpu_test_send(&g, 1, 56, 24);
    hs_vt_notify(&g.dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    hs_common_virtio_gpu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
