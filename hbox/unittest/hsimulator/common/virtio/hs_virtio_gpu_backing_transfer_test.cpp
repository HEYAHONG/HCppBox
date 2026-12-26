#include "hs_virtio_gpu_test_common.h"
static hs_gpu_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_start(&g, 2, {}));
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_2D, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+32, 8);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 2);
    hs_gpu_test_send(&g, 0, 40, 24);
    hs_vt_notify(&g.dev.base, 0);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_ATTACH_BACKING, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, 1);
    hs_m5_mem_wr64(&g.env, HS_GPU_TEST_REQ+32, HS_GPU_TEST_DATA);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+40, 256);
    for(uint32_t i=0;i<64;i++) g.env.mem.buf[HS_GPU_TEST_DATA+i]=(uint8_t)(0x20+i);
    hs_gpu_test_send(&g, 0, 48, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_NODATA);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_attach == 1);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+32, 4);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 1);
    hs_m5_mem_wr64(&g.env, HS_GPU_TEST_REQ+40, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+48, 1);
    hs_gpu_test_send(&g, 0, 56, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_write >= 1);
    HS_VIRTIO_TEST_CHECK(g.mock.last_write_data[0] == 0x20);
    HS_VIRTIO_TEST_CHECK(g.mock.last_write_off == 0);
    g.mock.write_status = HS_COMMON_VIRTIO_GPU_PENDING;
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+32, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+48, 1);
    hs_gpu_test_send(&g, 0, 56, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == HS_COMMON_VIRTIO_GPU_ERR_UNSPEC);
    g.mock.write_status = 0;
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_DETACH_BACKING, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 1);
    hs_gpu_test_send(&g, 0, 32, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_detach == 1);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_NODATA);
    hs_common_virtio_gpu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
