#include "hs_virtio_gpu_test_common.h"
static hs_gpu_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_start(&g, 2, {HS_COMMON_VIRTIO_GPU_F_RESOURCE_UUID}));
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_2D, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+32, 8);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 8);
    hs_gpu_test_send(&g, 0, 40, 24);
    hs_vt_notify(&g.dev.base, 0);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_ASSIGN_UUID, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 1);
    hs_gpu_test_send(&g, 0, 32, 40);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_RESOURCE_UUID);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0], &g.env) == 40);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_GPU_TEST_RESP+24) == 0xa0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_uuid == 1);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_ASSIGN_UUID, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 1);
    hs_gpu_test_send(&g, 0, 32, 40);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_uuid == 1);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_GPU_TEST_RESP+24) == 0xa0);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_ASSIGN_UUID, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 77);
    hs_gpu_test_send(&g, 0, 32, 40);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == HS_COMMON_VIRTIO_GPU_ERR_INVALID_RESOURCE_ID);
    hs_common_virtio_gpu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
