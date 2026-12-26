#include "hs_virtio_input_test_common.h"
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
static bool run(void)
{
    hs_input_test_prepare(&g_mock, &g_backend, NULL, 0);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 0, 16));
    const uint64_t a0 = HS_INPUT_TEST_EVENTQ_ADDR;
    const uint64_t a1 = HS_INPUT_TEST_EVENTQ_ADDR + 128u;
    uint8_t sentinel[32];
    memset(sentinel, 0x5a, sizeof(sentinel));
    hs_virtio_test_mem_store_bytes(&g_env.mem, a0, sentinel, 32);
    hs_virtio_test_mem_store_bytes(&g_env.mem, a1, sentinel, 32);
    /* 持有2槽；首序列长度3 -> 整序列丢弃不写不 complete */
    hs_input_publish(&g_dev, 0, 0, a0, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 1, a1, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 1, 10, 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 2, 11, 2));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 2 && g_dev.seq_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.dropped_calls == 1 && g_mock.last_dropped == 3 &&
            g_mock.dropped_total == 3 && g_dev.dropped_count == 3);
    uint8_t got[32];
    hs_virtio_test_mem_load_bytes(&g_env.mem, a0, got, 32);
    HS_VIRTIO_TEST_CHECK(memcmp(got, sentinel, 32) == 0);
    hs_virtio_test_mem_load_bytes(&g_env.mem, a1, got, 32);
    HS_VIRTIO_TEST_CHECK(memcmp(got, sentinel, 32) == 0);
    /* 后续较小序列可投递 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 1, 20, 7));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 0) == 8);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0 && g_dev.seq_count == 0);
    hs_common_virtio_input_event_t ev;
    hs_input_load_event(&g_env.mem, a0, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 1 && ev.code == 20 && ev.value == 7);
    hs_input_load_event(&g_env.mem, a1, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 0 && ev.code == 0 && ev.value == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.dropped_total == 3);
    /* 两序列排队：首不足丢弃、次可投递 */
    hs_virtio_test_mem_store_bytes(&g_env.mem, a0, sentinel, 32);
    hs_virtio_test_mem_store_bytes(&g_env.mem, a1, sentinel, 32);
    hs_input_publish(&g_dev, 0, 2, a0, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 3, a1, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 2);
    /* seq A length3 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 1, 30, 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 2, 31, 2));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, 0));
    /* seq B length2 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 3, 40, 9));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 5);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 4);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0 && g_dev.seq_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.dropped_calls == 2 && g_mock.last_dropped == 3 &&
            g_mock.dropped_total == 6 && g_dev.dropped_count == 6);
    hs_input_load_event(&g_env.mem, a0, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 3 && ev.code == 40 && ev.value == 9);
    hs_input_load_event(&g_env.mem, a1, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 0 && ev.code == 0 && ev.value == 0);
    hs_common_virtio_input_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
