#include "hs_virtio_gpio_test_common.h"

static hs_common_virtio_gpio_t g_dev;
static hs_vt_env_t g_env;
static hs_gpio_test_mock_t g_mock;
static hs_common_virtio_gpio_backend_t g_backend;

static uint16_t g_q0;
static void req(uint16_t type, uint16_t gpio, uint32_t value)
{
    hs_gpio_make_req(&g_env.mem, (uint16_t)(g_q0 % 4u), (uint16_t)(g_q0 + 1u),
            type, gpio, value, 0x10000, 0x10100, 2);
    hs_vt_notify(&g_dev.base, 0);
    g_q0++;
}

static bool run(void)
{
    g_q0 = 0;
    HS_VIRTIO_TEST_CHECK(hs_gpio_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            2, NULL, 0, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_GPIO_F_IRQ }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 4) != NULL);
    req(HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 0, 2);
    req(HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 0,
            HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING);
    hs_gpio_make_irq_buf(&g_env.mem, 1, 0, 1, 0, 0x11000, 0x11100, 1);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].eventq_slot != 0xffffu);
    hs_common_virtio_gpio_notify_level(&g_dev, 0, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].irq_latched == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11100) == 1);

    /* queue_reset(1) 清绑定/槽/工作标志/挂起事件缓存，保留方向/IRQ 类型，线 masked，不写 used */
    hs_gpio_make_irq_buf(&g_env.mem, 1, 1, 2, 0, 0x11200, 0x11300, 1);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].eventq_slot != 0xffffu);
    hs_common_virtio_gpio_notify_level(&g_dev, 0, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].pending_level_valid == 1);
    uint16_t used_before = hs_vt_q_used_idx(&g_env.mem, 1);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == used_before);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].eventq_slot == 0xffffu);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].irq_masked == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].irq_latched == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].pending_level_valid == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].direction == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].irq_type ==
            HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING);
    HS_VIRTIO_TEST_CHECK(g_dev.event_work_pending == 0);
    uint16_t sc_before = g_mock.set_irq_calls;
    hs_vt_mmio_queue_reset(&g_dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.set_irq_calls == sc_before);
    hs_common_virtio_device_lock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.queue_reset((void *)&g_dev, 2) ==
            HS_COMMON_VIRTIO_ERR_QUEUE);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);

    /* 复位后重新 unmask 正常 */
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q1_AVAIL + 2, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, HS_VT_Q1_USED + 2, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 4) != NULL);
    hs_gpio_make_irq_buf(&g_env.mem, 1, 0, 1, 0, 0x11400, 0x11500, 1);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].eventq_slot != 0xffffu);
    hs_common_virtio_gpio_notify_level(&g_dev, 0, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11500) == 1);
    hs_common_virtio_gpio_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
