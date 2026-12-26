#include "hs_virtio_gpu_test_common.h"
static hs_gpu_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_start(&g, 2, {}));
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_GET_CAPSET_INFO, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 0);
    hs_gpu_test_send(&g, 0, 32, 40);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_CAPSET_INFO);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0], &g.env) == 40);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_GPU_TEST_RESP+24) == VIRTIO_GPU_CAPSET_VIRGL);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_GPU_TEST_RESP+32) == 64);
    g.mock.pending_next = 1;
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_GET_CAPSET_INFO, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 0);
    hs_gpu_test_send(&g, 0, 32, 40);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0], &g.env) == 40);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_GET_CAPSET, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, VIRTIO_GPU_CAPSET_VIRGL);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, 1);
    hs_gpu_test_send(&g, 0, 32, 24+64);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_CAPSET);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0], &g.env) == 88);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_GPU_TEST_RESP+24+63) == 63);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_GET_CAPSET_INFO, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 4);
    hs_gpu_test_send(&g, 0, 32, 40);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == HS_COMMON_VIRTIO_GPU_ERR_INVALID_PARAMETER);
    hs_common_virtio_gpu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
