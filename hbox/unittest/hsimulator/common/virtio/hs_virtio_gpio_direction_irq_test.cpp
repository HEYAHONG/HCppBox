#include "hs_virtio_gpio_test_common.h"

static hs_common_virtio_gpio_t g_dev;
static hs_vt_env_t g_env;
static hs_gpio_test_mock_t g_mock;
static hs_common_virtio_gpio_backend_t g_backend;
static uint16_t g_q0, g_q1;

static bool req(uint64_t in_addr, uint16_t type, uint16_t gpio, uint32_t value)
{
    hs_gpio_make_req(&g_env.mem, (uint16_t)(g_q0 % 4u), (uint16_t)(g_q0 + 1u),
            type, gpio, value, 0x10000, in_addr, 2);
    hs_vt_notify(&g_dev.base, 0);
    g_q0++;
    return true;
}

static bool bind_event(uint64_t out_addr, uint64_t in_addr, uint16_t gpio,
        uint32_t *used_before)
{
    *used_before = hs_vt_q_used_idx(&g_env.mem, 1);
    hs_gpio_make_irq_buf(&g_env.mem, 1, (uint16_t)(g_q1 % 4u), (uint16_t)(g_q1 + 1u),
            gpio, out_addr, in_addr, 1);
    hs_vt_notify(&g_dev.base, 1);
    g_q1++;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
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

    /* SET_IRQ_TYPE 未使能方向可为 NONE，相同类型幂等，不同类型切换 ERR */
    uint32_t irq_calls = g_mock.set_irq_calls;
    HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 0,
            HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.set_irq_calls == irq_calls + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.irq_types[0] == HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING);
    HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 0,
            HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.set_irq_calls == irq_calls + 1);
    HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 0,
            HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_FALLING));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.irq_types[0] == HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING);
    HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 0, 5));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 1);
    /* 高位非法值必须先按完整 uint32_t 校验，不得截断为合法类型 */
    const uint32_t illegal_irq_types[] = {
        0x100u, 0x101u, 0x102u, 0x104u, 0x80000008u
    };
    for(uint32_t k = 0; k < (uint32_t)(sizeof(illegal_irq_types) /
            sizeof(illegal_irq_types[0])); k++)
    {
        HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 0,
                illegal_irq_types[k]));
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 1);
        HS_VIRTIO_TEST_CHECK(g_dev.lines[0].irq_type ==
                HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING);
        HS_VIRTIO_TEST_CHECK(g_mock.irq_types[0] ==
                HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING);
        HS_VIRTIO_TEST_CHECK(g_mock.set_irq_calls == irq_calls + 1);
    }
    /* 未设置类型时高位非法值同样不得修改线/调用后端 */
    HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 1,
            0x100u));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[1].irq_type == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.irq_types[1] == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.set_irq_calls == irq_calls + 1);
    HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 2,
            HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 1);

    /* disable IRQ 归还绑定缓冲 INVALID */
    HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 0, 2));
    uint32_t used_before = 0;
    HS_VIRTIO_TEST_CHECK(bind_event(0x12000, 0x12100, 0, &used_before));
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == used_before);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].eventq_slot != 0xffffu);
    HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 0,
            HS_COMMON_VIRTIO_GPIO_IRQ_NONE));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == used_before + 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12100) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].irq_masked == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].eventq_slot == 0xffffu);
    HS_VIRTIO_TEST_CHECK(g_mock.irq_types[0] == HS_COMMON_VIRTIO_GPIO_IRQ_NONE);

    /* SET_DIRECTION NONE 丢弃全部线状态并归还绑定 INVALID */
    HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 0,
            HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING));
    HS_VIRTIO_TEST_CHECK(bind_event(0x12200, 0x12300, 0, &used_before));
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].eventq_slot != 0xffffu);
    HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 0, 0));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == used_before + 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12300) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].direction == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].irq_type == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].output_value == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.directions[0] == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.irq_types[0] == 0);

    /* SET_DIRECTION OUT 清理旧 IRQ 并归还 INVALID */
    HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 1, 2));
    HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 1,
            HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING));
    HS_VIRTIO_TEST_CHECK(bind_event(0x12400, 0x12500, 1, &used_before));
    HS_VIRTIO_TEST_CHECK(g_dev.lines[1].eventq_slot != 0xffffu);
    HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 1, 1));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == used_before + 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x12500) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[1].direction == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[1].irq_type == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.irq_types[1] == 0);
    HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 1,
            HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 1);
    /* 后端 disable 失败 ERR 状态不变 */
    HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 0, 2));
    HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 0,
            HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING));
    g_mock.fail_flags = HS_GPIO_FAIL_SET_IRQ;
    g_mock.fail_line = 0;
    HS_VIRTIO_TEST_CHECK(req(0x10100, HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 0,
            HS_COMMON_VIRTIO_GPIO_IRQ_NONE));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].irq_type == HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING);
    g_mock.fail_flags = 0;
    hs_common_virtio_gpio_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
