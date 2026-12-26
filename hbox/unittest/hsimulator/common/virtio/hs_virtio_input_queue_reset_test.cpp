#include "hs_virtio_input_test_common.h"
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
static hs_common_virtio_error_t fake_reset_error(hs_common_virtio_device_t *dev, uint32_t q)
{
    (void)dev; (void)q;
    return HS_COMMON_VIRTIO_ERR_IO;
}
static bool init_dev(void)
{
    hs_input_test_prepare(&g_mock, &g_backend, NULL, 0);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {HS_COMMON_VIRTIO_F_RING_RESET}) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 1, 8));
    return true;
}
static bool run(void)
{
    /* 返回 error_t；无效 index 错误；core 错误路径 full reset+needs_reset */
    HS_VIRTIO_TEST_CHECK(init_dev());
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset(&g_dev.base, 2) == HS_COMMON_VIRTIO_ERR_QUEUE);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    hs_common_virtio_error_t (*orig_reset)(hs_common_virtio_device_t *, uint32_t) = g_dev.ops.queue_reset;
    g_dev.ops.queue_reset = fake_reset_error;
    hs_vt_mmio_write(&g_dev.mmio, 0x030u, 0u);
    hs_vt_mmio_write(&g_dev.mmio, 0x0c0u, 1u);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) != 0);
    g_dev.ops.queue_reset = orig_reset;
    hs_common_virtio_input_deinit(&g_dev);

    /* eventq reset：清 held 槽与全部缓存（闭合/未闭合）不写 used/IRQ，不补发旧事件 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    const uint64_t a0 = HS_INPUT_TEST_EVENTQ_ADDR;
    const uint64_t a1 = HS_INPUT_TEST_EVENTQ_ADDR + 128u;
    uint8_t sentinel[32]; memset(sentinel, 0xcc, sizeof(sentinel));
    hs_virtio_test_mem_store_bytes(&g_env.mem, a0, sentinel, 32);
    hs_virtio_test_mem_store_bytes(&g_env.mem, a1, sentinel, 32);
    hs_input_publish(&g_dev, 0, 0, a0, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 1, a1, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 1, 30, 1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 2, 0, 5)); /* 开放 */
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 3 && g_dev.seq_open_count == 1);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    uint32_t used0 = hs_input_used_idx(&g_dev, 0);
    hs_vt_mmio_write(&g_dev.mmio, 0x030u, 0u);
    hs_vt_mmio_write(&g_dev.mmio, 0x0c0u, 1u);
    HS_VIRTIO_TEST_CHECK(g_mock.queue_reset_calls == 1 && g_mock.last_queue_reset == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 0 && g_dev.seq_open_count == 0);
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE; i++)
    {
        HS_VIRTIO_TEST_CHECK(g_dev.seq_type[i] == 0 && g_dev.seq_code[i] == 0 &&
                g_dev.seq_value[i] == 0 && g_dev.seq_close[i] == 0);
    }
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == used0); /* 不写 used */
    HS_VIRTIO_TEST_CHECK(used0 == 0);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0xffu) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.base.queues[1].flags.ready != 0);
    HS_VIRTIO_TEST_CHECK(g_dev.base.queues[0].flags.ready == 0);
    uint8_t got[32]; hs_virtio_test_mem_load_bytes(&g_env.mem, a0, got, 32);
    HS_VIRTIO_TEST_CHECK(memcmp(got, sentinel, 32) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 0); /* 旧事件不补发 */
    hs_common_virtio_input_deinit(&g_dev);

    /* statusq reset：清标志、不写 used/IRQ，其他队列不受影响 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    hs_input_store_event(&g_env.mem, HS_INPUT_TEST_STATUSQ_ADDR, 1, 30, 1);
    hs_input_publish(&g_dev, 1, 0, HS_INPUT_TEST_STATUSQ_ADDR, 8, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.status_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 1) == 1);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    hs_vt_mmio_write(&g_dev.mmio, 0x030u, 1u);
    hs_vt_mmio_write(&g_dev.mmio, 0x0c0u, 1u);
    HS_VIRTIO_TEST_CHECK(g_mock.queue_reset_calls == 1 && g_mock.last_queue_reset == 1);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 1) == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.status_calls == 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 0xffu) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.base.queues[0].flags.ready != 0);
    HS_VIRTIO_TEST_CHECK(g_dev.base.queues[1].flags.ready == 0);
    /* 其他队列不受影响 */
    hs_input_publish(&g_dev, 0, 0, a0, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 1);
    hs_common_virtio_input_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
