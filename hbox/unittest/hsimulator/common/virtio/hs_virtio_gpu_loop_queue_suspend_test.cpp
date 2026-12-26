#include "hs_virtio_gpu_test_common.h"
static hs_gpu_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_start(&g, 2, {}));
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_GET_DISPLAY_INFO, 0, 0, 0, 0);
    hs_gpu_test_send(&g, 0, 24, 408);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[0], &g.env) == 1);
    g.mock.pending_next = 1;
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_RESOURCE_CREATE_2D, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+28, 1);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+32, 8);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+36, 8);
    hs_gpu_test_send(&g, 0, 40, 24);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[0], &g.env) == 1);
    g.mock.completion_status = 0;
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_GET_DISPLAY_INFO, 0, 0, 0, 0);
    hs_gpu_test_send(&g, 0, 24, 408);
    hs_common_virtio_device_lock(&g.dev.base);
    g.dev.base.flags.suspend_pending = 1;
    hs_common_virtio_device_unlock_and_flush(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[0], &g.env) == 2);
    hs_common_virtio_device_lock(&g.dev.base);
    g.dev.base.flags.suspend_pending = 0;
    g.dev.base.flags.suspended = 0;
    hs_common_virtio_device_unlock_and_flush(&g.dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g.dev.base, HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[0], &g.env) == 3);
    hs_common_virtio_gpu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
