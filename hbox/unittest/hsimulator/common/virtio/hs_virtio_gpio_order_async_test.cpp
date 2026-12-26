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

    /* requestq 多消息 FIFO 同线顺序响应，额外 in 忽略 */
    hs_gpio_make_req(&g_env.mem, 0, 1, HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 0, 2,
            0x10000, 0x10100, 2);
    {
        uint8_t req2[8];
        hs_common_virtio_encode_u16(req2, HS_COMMON_VIRTIO_GPIO_MSG_GET_DIRECTION, false);
        hs_common_virtio_encode_u16(req2 + 2, 0, false);
        hs_common_virtio_encode_u32(req2 + 4, 0, false);
        hs_virtio_test_mem_store_bytes(&g_env.mem, 0x10020, req2, 8);
        hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 2, 0x10020, 8,
                HS_COMMON_VIRTIO_DESC_F_NEXT, 3);
        hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 3, 0x10300, 8,
                HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
        hs_vt_q_split_publish(&g_env.mem, 0, 1, 2, 2);
    }
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x10305, 0xaa);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_id(&g_env.mem, 0, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_id(&g_env.mem, 0, 1) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10300) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10301) == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10305) == 0xaa);

    /* eventq notify 仅置工作标志，不 pop/不写 used/IRQ；活跃 loop 完成 */
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    hs_gpio_make_req(&g_env.mem, 0, 3, HS_COMMON_VIRTIO_GPIO_MSG_SET_IRQ_TYPE, 0,
            HS_COMMON_VIRTIO_GPIO_IRQ_EDGE_RISING, 0x10000, 0x10100, 2);
    hs_vt_notify(&g_dev.base, 0);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    hs_gpio_make_irq_buf(&g_env.mem, 1, 0, 1, 0, 0x11000, 0x11100, 1);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_dev.event_work_pending == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].eventq_slot != 0xffffu);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 0);
    hs_common_virtio_gpio_notify_level(&g_dev, 0, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11100) == 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) &
            HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) == 0);

    /* suspend_pending loop 不 pop 新 eventq 缓冲，仅 drain 已绑定槽 */
    hs_gpio_make_irq_buf(&g_env.mem, 1, 1, 2, 0, 0x11200, 0x11300, 1);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[0].eventq_slot != 0xffffu);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x11300) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    hs_common_virtio_gpio_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
