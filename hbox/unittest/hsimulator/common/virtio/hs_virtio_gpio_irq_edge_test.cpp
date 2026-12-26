#include "hs_virtio_gpio_test_common.h"

static hs_common_virtio_gpio_t g_dev;
static hs_vt_env_t g_env;
static hs_gpio_test_mock_t g_mock;
static hs_common_virtio_gpio_backend_t g_backend;
static uint16_t g_q0, g_q1;

static bool req(uint16_t type, uint16_t gpio, uint32_t value)
{
    hs_gpio_make_req(&g_env.mem, (uint16_t)(g_q0 % 4u), (uint16_t)(g_q0 + 1u),
            type, gpio, value, 0x10000, 0x10100, 2);
    hs_vt_notify(&g_dev.base, 0);
    g_q0++;
    return hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0;
}

static bool event_push(uint64_t out_addr, uint64_t in_addr, uint16_t gpio)
{
    hs_gpio_make_irq_buf(&g_env.mem, 1, (uint16_t)(g_q1 % 4u), (uint16_t)(g_q1 + 1u),
            gpio, out_addr, in_addr, 1);
    hs_vt_notify(&g_dev.base, 1);
    g_q1++;
    return true;
}

static bool run(void)
{
    g_q0 = 0;
    g_q1 = 0;
    HS_VIRTIO_TEST_CHECK(hs_gpio_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            2, NULL, 0, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_GPIO_F_IRQ }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 4) != NULL);

    HS_VIRTIO_TEST_CHECK(req(HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 0, 2));
    HS_VIRTIO_TEST_CHECK(req(HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 0,
            HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING));
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].irq_masked == 1);
    /* masked 边沿必须 latch */
    hs_common_virtio_gpio_notify_level(&g_dev, 0, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].irq_latched == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].last_level == 1);
    /* unmask 后立即交付 VALID 并自动 mask */
    HS_VIRTIO_TEST_CHECK(event_push(0x12000, 0x12100, 0));
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12100) == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].irq_latched == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].irq_masked == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 1);

    /* 再次 unmask，无匹配边沿不写 used；匹配后交付 */
    HS_VIRTIO_TEST_CHECK(event_push(0x12200, 0x12300, 0));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 1);
    hs_common_virtio_gpio_notify_level(&g_dev, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 1);
    hs_common_virtio_gpio_notify_level(&g_dev, 0, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_id(&g_env.mem, 1, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12300) == 1);

    /* EDGE_BOTH：上升/下降均触发 */
    HS_VIRTIO_TEST_CHECK(req(HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 1, 2));
    HS_VIRTIO_TEST_CHECK(req(HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 1,
            HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_BOTH));
    HS_VIRTIO_TEST_CHECK(event_push(0x12400, 0x12500, 1));
    hs_common_virtio_gpio_notify_level(&g_dev, 1, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 3);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12500) == 1);
    HS_VIRTIO_TEST_CHECK(event_push(0x12600, 0x12700, 1));
    hs_common_virtio_gpio_notify_level(&g_dev, 1, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 4);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12700) == 1);

    /* disable 丢弃 latch，未使能 unmask -> INVALID */
    hs_common_virtio_gpio_notify_level(&g_dev, 1, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[1].irq_latched == 1);
    HS_VIRTIO_TEST_CHECK(req(HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 1,
            HS_COMMON_VIRTIO_GPIO_IRQ_NONE));
    HS_VIRTIO_TEST_CHECK(g_dev.lines[1].irq_latched == 0);
    HS_VIRTIO_TEST_CHECK(event_push(0x12800, 0x12900, 1));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 5);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12900) == 0);
    hs_common_virtio_gpio_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
