#include "hs_virtio_gpu_test_common.h"
static hs_gpu_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_start(&g, 2, {HS_COMMON_VIRTIO_GPU_F_VIRGL, HS_COMMON_VIRTIO_GPU_F_CONTEXT_INIT}));
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_CTX_CREATE, 0, 0, 3, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 4);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, 0);
    memcpy(g.env.mem.buf+HS_GPU_TEST_REQ+32, "ctx", 3);
    hs_gpu_test_send(&g, 0, 96, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_NODATA);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_ctx_create == 1 && strcmp(g.mock.last_debug_name, "ctx") == 0);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_CTX_CREATE, 0, 0, 3, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 1);
    hs_gpu_test_send(&g, 0, 96, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == HS_COMMON_VIRTIO_GPU_ERR_INVALID_CONTEXT_ID);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_3D, 0, 0, 3, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+32, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+40, 8);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+44, 8);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+48, 1);
    hs_gpu_test_send(&g, 0, 72, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_create_3d == 1);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_CTX_ATTACH_RESOURCE, 0, 0, 3, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 1);
    hs_gpu_test_send(&g, 0, 32, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_ctx_attach == 1);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_TRANSFER_TO_HOST_3D, 0, 0, 3, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+40, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+44, 1);
    hs_m5_mem_wr64(&g.env, HS_GPU_TEST_REQ+48, 0x100);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+56, 1);
    hs_gpu_test_send(&g, 0, 72, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_transfer_3d == 1 && g.mock.last_to_host == 1);
    g.mock.pending_next = 1;
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_SUBMIT_3D, 0, 0, 3, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 4);
    g.env.mem.buf[HS_GPU_TEST_REQ+32] = 0xaa;
    g.env.mem.buf[HS_GPU_TEST_REQ+35] = 0xbb;
    hs_gpu_test_send(&g, 0, 36, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_submit_3d == 1 && g.mock.last_transfer_cmd_size == 4);
    HS_VIRTIO_TEST_CHECK(g.mock.last_transfer_cmd[0] == 0xaa && g.mock.last_transfer_cmd[3] == 0xbb);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_NODATA);
    hs_common_virtio_gpu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
