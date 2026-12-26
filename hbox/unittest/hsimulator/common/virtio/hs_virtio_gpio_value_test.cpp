#include "hs_virtio_gpio_test_common.h"

static hs_common_virtio_gpio_t g_dev;
static hs_vt_env_t g_env;
static hs_gpio_test_mock_t g_mock;
static hs_common_virtio_gpio_backend_t g_backend;
static uint16_t g_idx;

static bool send_req(uint16_t type, uint16_t gpio, uint32_t value,
        uint8_t *out_status, uint8_t *out_value)
{
    uint64_t in_addr = 0x10100;
    hs_gpio_make_req(&g_env.mem, (uint16_t)((g_idx) % 4u), (uint16_t)(g_idx + 1u),
            type, gpio, value, 0x10000, in_addr, 2);
    hs_vt_notify(&g_dev.base, 0);
    g_idx++;
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == g_idx);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, (g_idx - 1u) % 4u) == 2);
    if(out_status) *out_status = hs_virtio_test_mem_load_u8(&g_env.mem, in_addr);
    if(out_value) *out_value = hs_virtio_test_mem_load_u8(&g_env.mem, in_addr + 1);
    return true;
}

static bool run(void)
{
    g_idx = 0;
    HS_VIRTIO_TEST_CHECK(hs_gpio_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            4, NULL, 0, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    uint8_t status = 0, value = 0;

    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_GET_DIRECTION, 0, 0, &status, &value));
    HS_VIRTIO_TEST_CHECK(status == 0 && value == 0);
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 0, 2, &status, &value));
    HS_VIRTIO_TEST_CHECK(status == 0 && value == 0 && g_mock.directions[0] == 2);
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 0, 3, &status, &value));
    HS_VIRTIO_TEST_CHECK(status == 1 && value == 0);
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_GET_DIRECTION, 0, 0, &status, &value));
    HS_VIRTIO_TEST_CHECK(status == 0 && value == 2);
    /* 越界 gpio */
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_GET_DIRECTION, 4, 0, &status, &value));
    HS_VIRTIO_TEST_CHECK(status == 1 && value == 0);
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_GET_VALUE, 4, 0, &status, &value));
    HS_VIRTIO_TEST_CHECK(status == 1);

    /* GET_VALUE */
    g_mock.levels[0] = 1;
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_GET_VALUE, 0, 0, &status, &value));
    HS_VIRTIO_TEST_CHECK(status == 0 && value == 1);
    g_mock.fail_flags = HS_GPIO_FAIL_GET;
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_GET_VALUE, 0, 0, &status, &value));
    HS_VIRTIO_TEST_CHECK(status == 1);
    g_mock.fail_flags = 0;

    /* 非 OUT 保存输出值，之后设 OUT 施加 */
    uint32_t sv_before = g_mock.set_value_calls;
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_SET_VALUE, 0, 1, &status, &value));
    HS_VIRTIO_TEST_CHECK(status == 0 && g_mock.set_value_calls == sv_before);
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 0, 1, &status, &value));
    HS_VIRTIO_TEST_CHECK(status == 0 && g_mock.directions[0] == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.set_value_calls == sv_before + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.levels[0] == 1);
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_SET_VALUE, 0, 0, &status, &value));
    HS_VIRTIO_TEST_CHECK(status == 0 && g_mock.levels[0] == 0);
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_SET_VALUE, 0, 2, &status, &value));
    HS_VIRTIO_TEST_CHECK(status == 1);

    /* OUT 时后端 set_value 失败保持旧值 */
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 1, 2, &status, &value));
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_SET_VALUE, 1, 1, &status, &value));
    HS_VIRTIO_TEST_CHECK(status == 0);
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 1, 1, &status, &value));
    HS_VIRTIO_TEST_CHECK(status == 0 && g_mock.levels[1] == 1);
    g_mock.fail_flags = HS_GPIO_FAIL_SET_VALUE;
    g_mock.fail_line = 1;
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_SET_VALUE, 1, 0, &status, &value));
    HS_VIRTIO_TEST_CHECK(status == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[1].output_value == 1);
    g_mock.fail_flags = 0;

    /* SET_DIRECTION OUT 时 set_value 失败回滚 old_direction，状态不变 */
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 2, 2, &status, &value));
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_SET_VALUE, 2, 1, &status, &value));
    g_mock.fail_flags = HS_GPIO_FAIL_SET_VALUE;
    g_mock.fail_line = 2;
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 2, 1, &status, &value));
    HS_VIRTIO_TEST_CHECK(status == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[2].direction == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.directions[2] == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.lines[2].output_value == 1);
    g_mock.fail_flags = 0;

    /* SET_DIRECTION 后端失败无副作用 */
    g_mock.fail_flags = HS_GPIO_FAIL_SET_DIR;
    g_mock.fail_line = 3;
    HS_VIRTIO_TEST_CHECK(send_req(HS_COMMON_VIRTIO_GPIO_MSG_SET_DIRECTION, 3, 1, &status, &value));
    HS_VIRTIO_TEST_CHECK(status == 1 && g_dev.lines[3].direction == 0);
    g_mock.fail_flags = 0;
    hs_common_virtio_gpio_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
