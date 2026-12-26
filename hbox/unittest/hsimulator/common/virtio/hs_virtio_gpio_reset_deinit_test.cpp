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
    hs_gpio_make_req(&g_env.mem, 0, 1, HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 0, 2,
            0x10000, 0x10100, 2);
    hs_vt_notify(&g_dev.base, 0);
    hs_gpio_make_req(&g_env.mem, 1, 2, HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 0,
            HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING, 0x10000, 0x10100, 2);
    hs_vt_notify(&g_dev.base, 0);
    hs_gpio_make_irq_buf(&g_env.mem, 1, 0, 1, 0, 0x11000, 0x11100, 1);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_gpio_notify_level(&g_dev, 0, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint32_t dir_before = g_mock.set_direction_calls;
    uint32_t irq_before = g_mock.set_irq_calls;
    uint32_t gen0 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint32_t irq_rises0 = g_env.irq.rises;
    hs_common_virtio_device_reset(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_mock.set_irq_calls == irq_before + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.set_direction_calls == dir_before + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.reset_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.irq_types[0] == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.directions[0] == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].direction == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].irq_type == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].eventq_slot == 0xffffu);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].irq_masked == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.event_work_pending == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0 + 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.rises == irq_rises0);
    HS_VIRTIO_TEST_CHECK(g_env.irq.level == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) == 0);
    hs_common_virtio_gpio_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);

    HS_VIRTIO_TEST_CHECK(hs_gpio_setup(&g_dev, &g_env, &g_mock, &g_backend, 1,
            2, NULL, 0, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&g_dev.base) == 0);
    hs_common_virtio_gpio_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
