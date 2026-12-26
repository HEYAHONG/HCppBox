#include "hs_virtio_gpio_test_common.h"

static hs_common_virtio_gpio_t g_dev;
static hs_vt_env_t g_env;
static hs_gpio_test_mock_t g_mock;
static hs_common_virtio_gpio_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_gpio_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            2, NULL, 0, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_GPIO_F_IRQ }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 4) != NULL);

    /* notify_level_locked 仅缓存，不加锁不 flush，不触碰队列 */
    hs_common_virtio_device_lock(&g_dev.base);
    uint32_t lock_before = g_env.lock.lock_calls;
    hs_common_virtio_gpio_notify_level_locked(&g_dev, 0, 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls == lock_before);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].pending_level_valid == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].pending_level == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    /* 公共包装自锁+flush */
    lock_before = g_env.lock.lock_calls;
    hs_common_virtio_gpio_notify_level(&g_dev, 0, 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.lock_calls >= lock_before + 2);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].pending_level_valid == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].pending_level == 0);
    /* 非法 gpio 忽略 */
    hs_common_virtio_gpio_notify_level(&g_dev, 5, 1);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[1].pending_level_valid == 0);

    /* 回调内只调用 locked helper（后端同步回调在设备锁内，不触发嵌套锁） */
    hs_gpio_make_req(&g_env.mem, 0, 1, HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 1, 2,
            0x10000, 0x10100, 2);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == 0);
    hs_gpio_make_req(&g_env.mem, 1, 2, HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 1,
            HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING, 0x10000, 0x10100, 2);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_env.lock.max_depth <= 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.irq_types[1] == HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING);
    hs_common_virtio_gpio_notify_level(&g_dev, 1, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[1].irq_latched == 1);
    HS_VIRTIO_TEST_CHECK(g_env.lock.nested_lock_errors == 0);
    hs_common_virtio_gpio_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
