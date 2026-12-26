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
    /* 不协商 IN_ORDER，允许重复缓冲立即 INVALID 归还 */
    hs_common_virtio_features_t guest = hs_vt_features({
        HS_COMMON_VIRTIO_GPIO_F_IRQ,
        HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC,
        HS_COMMON_VIRTIO_F_RING_EVENT_IDX,
        HS_COMMON_VIRTIO_F_NOTIFICATION_DATA,
        HS_COMMON_VIRTIO_F_RING_RESET,
        HS_COMMON_VIRTIO_F_SUSPEND });
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 4) != NULL);
    req(HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 0, 2);
    req(HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 0,
            HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);

    /* out<2/in>=1 -> INVALID used1，loop 统一写 used/IRQ */
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 0, 0x11000, 1,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 1, 0x11100, 1,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 1, 0, 0, 1);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11100) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 1);

    /* in==0 -> used0 has_write=false */
    hs_gpio_make_irq_buf(&g_env.mem, 1, 1, 2, 0, 0x11200, 0x11300, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 1) == 0);

    /* gpio 越界 */
    hs_gpio_make_irq_buf(&g_env.mem, 1, 2, 3, 2, 0x11400, 0x11500, 1);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 3);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11500) == 0);

    /* 同线重复缓冲：新槽 INVALID，旧绑定保留；非 IN_ORDER 可先归还新槽 */
    hs_gpio_make_irq_buf(&g_env.mem, 1, 3, 4, 0, 0x11600, 0x11700, 1);
    {
        uint8_t b2[2];
        hs_common_virtio_encode_u16(b2, 0, false);
        hs_virtio_test_mem_store_bytes(&g_env.mem, 0x11800, b2, 2);
        hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 2, 0x11800, 2,
                HS_COMMON_VIRTIO_DESC_F_NEXT, 3);
        hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 3, 0x11900, 1,
                HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
        hs_vt_q_split_publish(&g_env.mem, 1, 0, 2, 5);
    }
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 4);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11900) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].eventq_slot != 0xffffu);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 0) == 1);
    /* 触发旧绑定事件后交付 VALID */
    hs_common_virtio_gpio_notify_level(&g_dev, 0, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 5);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11700) == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].eventq_slot == 0xffffu);
    hs_common_virtio_gpio_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
