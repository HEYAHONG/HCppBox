#include "hs_virtio_input_test_common.h"
#include <type_traits>
static_assert(std::is_same<decltype(((hs_common_virtio_input_t *)0)->active_cached),
        uint32_t>::value, "active_cached must be uint32_t bitfield");
static_assert(std::is_same<decltype(((hs_common_virtio_input_t *)0)->drain_for_suspend),
        uint32_t>::value, "drain_for_suspend must be uint32_t bitfield");
static_assert(std::is_same<decltype(((hs_common_virtio_input_t *)0)->suspend_failed),
        uint32_t>::value, "suspend_failed must be uint32_t bitfield");
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
static bool run(void)
{
    hs_input_test_prepare(&g_mock, &g_backend, NULL, 0);
    g_mock.lock = &g_env.lock;
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {HS_COMMON_VIRTIO_F_SUSPEND,
            HS_COMMON_VIRTIO_F_RING_RESET}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 1, 8));
    const uint64_t a0 = HS_INPUT_TEST_EVENTQ_ADDR;
    /* event_push 公共 API 自锁/解锁/IRQ flush 锁配对 */
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    g_env.irq.calls = 0;
    g_env.irq.irq_in_lock = 0;
    uint32_t locks = g_env.lock.lock_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 1, 30, 1));
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls > locks);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == g_env.lock.unlock_calls);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_errors == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.irq_in_lock == 0);
    /* event_sequence_push 公共 API 锁配对 */
    hs_common_virtio_input_event_t seq[2] = {{1, 31, 2}, {0, 0, 0}};
    locks = g_env.lock.lock_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_sequence_push(&g_dev, seq, 2));
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls > locks &&
            g_env.lock.lock_calls == g_env.lock.unlock_calls);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 0 && g_env.lock.max_depth <= 1);
    /* active/status 回调在设备锁深度1 */
    hs_input_publish(&g_dev, 0, 0, a0, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.active_calls == 1 && g_mock.lock_bad_active == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 0 &&
            g_env.lock.lock_calls == g_env.lock.unlock_calls);
    hs_input_store_event(&g_env.mem, HS_INPUT_TEST_STATUSQ_ADDR, 1, 30, 1);
    hs_input_publish(&g_dev, 1, 0, HS_INPUT_TEST_STATUSQ_ADDR, 8, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.status_calls == 1 && g_mock.lock_bad_status == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 0);
    /* events_dropped 回调在锁深度1（整序超限丢弃） */
    for(uint32_t i = 0; i < HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 1,
                (uint16_t)i, i));
    }
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_input_event_push(&g_dev, 1, 99, 99));
    HS_VIRTIO_TEST_CHECK(g_mock.dropped_calls == 2 && g_mock.last_dropped ==
            HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE && g_mock.lock_bad_dropped == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 0 &&
            g_env.lock.lock_calls == g_env.lock.unlock_calls);
    /* queue_reset 回调锁深度1 */
    hs_vt_mmio_write(&g_dev.mmio, 0x030u, 0u);
    hs_vt_mmio_write(&g_dev.mmio, 0x0c0u, 1u);
    HS_VIRTIO_TEST_CHECK(g_mock.queue_reset_calls == 1 &&
            g_mock.lock_bad_queue_reset == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == g_env.lock.unlock_calls);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.unlock_errors == 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.irq_in_lock == 0);
    /* deinit stop 后锁平衡 */
    hs_common_virtio_input_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.stop_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.depth == 0 && g_env.lock.nested_lock_errors == 0 &&
            g_env.lock.unlock_errors == 0);
    return true;
}
int main(void){ return run()?0:1; }
