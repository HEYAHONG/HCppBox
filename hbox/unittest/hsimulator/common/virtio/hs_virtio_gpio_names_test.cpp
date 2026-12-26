#include "hs_virtio_gpio_test_common.h"

static hs_common_virtio_gpio_t g_dev;
static hs_vt_env_t g_env;
static hs_gpio_test_mock_t g_mock;
static hs_common_virtio_gpio_backend_t g_backend;

static bool run(void)
{
    static uint8_t names[] = { 'L','E','D',0,'B','T','N',0,0,'X',0 };
    static uint8_t bad_count[] = { 'A',0 };
    static uint8_t bad_last[] = { 'A',0,'B' };
    static uint8_t bad_char[] = { 'A',0,0x7f,0 };
    static uint8_t bad_ctrl[] = { 'A',0,0x01,0 };
    static uint8_t bad_dup[] = { 'A',0,'A',0 };
    static uint8_t ok_empty_dup[] = { 'A',0,0,0 };
    HS_VIRTIO_TEST_CHECK(hs_gpio_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            2, bad_count, sizeof(bad_count), false) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_gpio_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            2, bad_last, sizeof(bad_last), false) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_gpio_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            2, bad_char, sizeof(bad_char), false) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_gpio_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            2, bad_ctrl, sizeof(bad_ctrl), false) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_gpio_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            2, bad_dup, sizeof(bad_dup), false) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(hs_gpio_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            3, ok_empty_dup, sizeof(ok_empty_dup), false) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_gpio_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(hs_gpio_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            4, names, sizeof(names), false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);

    /* GET_LINE_NAMES 正常 */
    hs_gpio_make_req(&g_env.mem, 0, 1, HS_COMMON_VIRTIO_GPIO_MSG_GET_LINE_NAMES,
            0, 0, 0x10000, 0x10100, 1 + sizeof(names));
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 1 + sizeof(names));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 0);
    for(uint32_t i = 0; i < sizeof(names); i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10101 + i) == names[i]);
    }

    /* 缓冲不足 -> status ERR, used1 */
    hs_gpio_make_req(&g_env.mem, 1, 2, HS_COMMON_VIRTIO_GPIO_MSG_GET_LINE_NAMES,
            0, 0, 0x10000, 0x10100, 4);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 1);

    /* 请求 gpio/value 非0 -> ERR */
    hs_gpio_make_req(&g_env.mem, 2, 3, HS_COMMON_VIRTIO_GPIO_MSG_GET_LINE_NAMES,
            1, 0, 0x10000, 0x10100, 1 + sizeof(names));
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 2) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 1);
    hs_common_virtio_gpio_deinit(&g_dev);

    /* names_size==0 不支持 GET_LINE_NAMES */
    HS_VIRTIO_TEST_CHECK(hs_gpio_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            2, NULL, 0, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    hs_gpio_make_req(&g_env.mem, 0, 1, HS_COMMON_VIRTIO_GPIO_MSG_GET_LINE_NAMES,
            0, 0, 0x10000, 0x10100, 8);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x10100) == 1);
    hs_common_virtio_gpio_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
