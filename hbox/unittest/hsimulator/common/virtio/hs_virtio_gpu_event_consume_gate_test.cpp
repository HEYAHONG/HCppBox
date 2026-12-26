#include "hs_virtio_gpu_test_common.h"
static hs_gpu_test_ctx_t g;
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_gpu_test_start(&g, 2, {}));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll_completions == 0);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll_events == 1);
    g.mock.events_pending = 1; g.mock.events_mask = VIRTIO_GPU_EVENT_DISPLAY;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    uint32_t calls = g.mock.calls_poll_events;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g.dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g.mock.calls_poll_events == calls);
    hs_common_virtio_gpu_deinit(&g.dev);
    return true;
}
int main(void){ return run()?0:1; }
