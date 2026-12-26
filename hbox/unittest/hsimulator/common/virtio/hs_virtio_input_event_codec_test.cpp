#include "hs_virtio_input_test_common.h"
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
static bool init_dev(void)
{
    hs_input_test_prepare(&g_mock, &g_backend, NULL, 0);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 0, 8));
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev());
    const uint64_t a0 = HS_INPUT_TEST_EVENTQ_ADDR;
    const uint64_t a1 = HS_INPUT_TEST_EVENTQ_ADDR + 128u;
    const uint64_t a2 = HS_INPUT_TEST_EVENTQ_ADDR + 256u;
    uint8_t sentinel[64];
    memset(sentinel, 0xa5, sizeof(sentinel));
    hs_virtio_test_mem_store_bytes(&g_env.mem, a0, sentinel, 64);
    hs_virtio_test_mem_store_bytes(&g_env.mem, a1, sentinel, 32);
    /* 长链只写前8字节，used.len=8；闭合序列含事件+SYN_REPORT共2事件 */
    hs_input_publish(&g_dev, 0, 0, a0, 64, true, 0, 0);
    hs_input_publish(&g_dev, 0, 1, a1, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0x0001u, 30u, 0xffffffffu));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0x0000u, 0x0000u, 0u));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 0) == 8);
    hs_common_virtio_input_event_t ev;
    hs_input_load_event(&g_env.mem, a0, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 0x0001u && ev.code == 30u && ev.value == 0xffffffffu);
    uint8_t raw2[8]; hs_common_virtio_encode_u16(raw2, 0x0001u, false);
    hs_common_virtio_encode_u16(raw2 + 2, 30u, false);
    hs_common_virtio_encode_u32(raw2 + 4, 0xffffffffu, false);
    uint8_t got2[8]; hs_virtio_test_mem_load_bytes(&g_env.mem, a0, got2, 8);
    HS_VIRTIO_TEST_CHECK(memcmp(raw2, got2, 8) == 0);
    uint8_t tail[8]; hs_virtio_test_mem_load_bytes(&g_env.mem, a0 + 8, tail, 8);
    for(uint32_t i = 0; i < 8; i++) HS_VIRTIO_TEST_CHECK(tail[i] == 0xa5);
    hs_input_load_event(&g_env.mem, a1, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 0 && ev.code == 0 && ev.value == 0);
    hs_virtio_test_mem_load_bytes(&g_env.mem, a1 + 8, tail, 8);
    for(uint32_t i = 0; i < 8; i++) HS_VIRTIO_TEST_CHECK(tail[i] == 0xa5);
    /* 容量<8 链 queue_notify 直接 complete len0/has_write0 跳过 */
    hs_input_publish(&g_dev, 0, 2, a2, 7, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 3);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 0) == 0);
    /* 容量恰为8 接受并投递 */
    hs_input_publish(&g_dev, 0, 3, a2 + 64u, 8, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0x0000u, 0x0000u, 0u));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 4);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 0) == 8);
    hs_input_load_event(&g_env.mem, a2 + 64u, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 0 && ev.code == 0 && ev.value == 0);
    hs_common_virtio_input_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
