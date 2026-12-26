#include "hs_virtio_gpu_test_common.h"
static hs_gpu_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_start(&g, 2, {HS_COMMON_VIRTIO_GPU_F_EDID}));
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_GET_DISPLAY_INFO, 0, 0, 0, 0);
    hs_gpu_test_send(&g, 0, 24, 408);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0], &g.env) == 408);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_DISPLAY_INFO);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_GPU_TEST_RESP+24+8) == 640);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_display == 2);
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_GET_EDID, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 0);
    hs_gpu_test_send(&g, 0, 32, 1056);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0], &g.env) == 1056);
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_resp_type(&g) == VIRTIO_GPU_RESP_OK_EDID);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd32(&g.env, HS_GPU_TEST_RESP+24) == 16);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_GPU_TEST_RESP+32) == 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_mem_rd8(&g.env, HS_GPU_TEST_RESP+32+16) == 0);
    g.mock.pending_next = 1;
    hs_gpu_test_hdr(&g, VIRTIO_GPU_CMD_GET_EDID, 0, 0, 0, 0);
    hs_m5_mem_wr32(&g.env, HS_GPU_TEST_REQ+24, 1);
    hs_gpu_test_send(&g, 0, 32, 1056);
    hs_vt_notify(&g.dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[0], &g.env) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_len(&g.q[0], &g.env) == 1056);
    HS_VIRTIO_TEST_CHECK(hs_m5_used_idx(&g.q[0], &g.env) == 3);
    g.mock.events_pending = 1; g.mock.events_mask = VIRTIO_GPU_EVENT_DISPLAY;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.dev.pending_events == 1);
    hs_common_virtio_gpu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
