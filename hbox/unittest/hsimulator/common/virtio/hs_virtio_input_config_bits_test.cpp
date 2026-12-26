#include "hs_virtio_input_test_common.h"
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
static hs_common_virtio_input_cfg_entry_t g_entries[8];
static hs_common_virtio_error_t try_bad(uint8_t sel, uint8_t sub, uint8_t size)
{
    hs_common_virtio_input_cfg_entry_t e;
    hs_input_cfg_entry_init(&e, sel, sub, size);
    hs_input_test_mock_t m; hs_common_virtio_input_backend_t b;
    hs_input_test_prepare(&m, &b, &e, 1);
    hs_vt_env_t env; hs_vt_env_init(&env);
    hs_common_virtio_input_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_input_t dev;
    return hs_common_virtio_input_init(&dev, &b, &rt);
}
static bool set_sel_sub(uint8_t sel, uint8_t sub)
{
    uint8_t b[2] = {sel, sub};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, b, 2,
            false) == HS_COMMON_VIRTIO_OK);
    return true;
}
static bool read_img(uint8_t *img)
{
    for(uint32_t off = 0; off < 136u; off += 4u)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, off,
                img + off, 4, false) == HS_COMMON_VIRTIO_OK);
    }
    return true;
}
static hs_common_virtio_error_t init_single(const hs_common_virtio_input_cfg_entry_t *e)
{
    hs_input_test_prepare(&g_mock, &g_backend, e, 1);
    return hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
}
static bool run(void)
{
    hs_input_cfg_entry_init(&g_entries[0], HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS, 0, 4);
    g_entries[0].data[0] = 0x05; g_entries[0].data[2] = 0x80; g_entries[0].data[3] = 0x01;
    hs_input_cfg_entry_init(&g_entries[1], HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 1, 2);
    g_entries[1].data[0] = 0x01; g_entries[1].data[1] = 0x02;
    hs_input_cfg_entry_init(&g_entries[2], HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 2, 1);
    g_entries[2].data[0] = 0x00; /* 全0位图但 size>=1 暴露 */
    hs_input_cfg_entry_init(&g_entries[3], HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 3, 0);
    hs_input_cfg_entry_init(&g_entries[4], HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 4, 128);
    for(uint32_t i = 0; i < 128; i++) g_entries[4].data[i] = (uint8_t)(i * 3u + 1u);
    hs_input_cfg_entry_init(&g_entries[5], HS_COMMON_VIRTIO_INPUT_CFG_ABS_INFO, 0, 20);
    hs_common_virtio_encode_u32(g_entries[5].data + 0, (uint32_t)-10, false);
    hs_common_virtio_encode_u32(g_entries[5].data + 4, 200u, false);
    hs_common_virtio_encode_u32(g_entries[5].data + 8, 1u, false);
    hs_common_virtio_encode_u32(g_entries[5].data + 12, 2u, false);
    hs_common_virtio_encode_u32(g_entries[5].data + 16, 3u, false);
    hs_input_cfg_entry_init(&g_entries[6], HS_COMMON_VIRTIO_INPUT_CFG_ABS_INFO, 1, 20);
    hs_common_virtio_encode_u32(g_entries[6].data + 0, 0u, false);
    hs_common_virtio_encode_u32(g_entries[6].data + 4, 1000u, false);
    hs_input_cfg_entry_init(&g_entries[7], HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS, 0, 0);
    /* duplicate PROP subsel0 (entry0 size4) -> init 会拒绝，先不用 entry7 */
    hs_input_test_prepare(&g_mock, &g_backend, g_entries, 7);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    uint8_t img[136];
    /* PROP_BITS subsel0 */
    HS_VIRTIO_TEST_CHECK(set_sel_sub(HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS, 0));
    HS_VIRTIO_TEST_CHECK(read_img(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 4 && memcmp(img + 8, g_entries[0].data, 4) == 0);
    for(uint32_t i = 4; i < 128; i++) HS_VIRTIO_TEST_CHECK(img[8 + i] == 0);
    HS_VIRTIO_TEST_CHECK(set_sel_sub(HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS, 1));
    HS_VIRTIO_TEST_CHECK(read_img(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 0);
    for(uint32_t i = 8; i < 136; i++) HS_VIRTIO_TEST_CHECK(img[i] == 0);
    /* EV_BITS 多 type/全0/未暴露/显式128 */
    HS_VIRTIO_TEST_CHECK(set_sel_sub(HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 1));
    HS_VIRTIO_TEST_CHECK(read_img(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 2 && img[8] == 0x01 && img[9] == 0x02 && img[10] == 0);
    HS_VIRTIO_TEST_CHECK(set_sel_sub(HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 2));
    HS_VIRTIO_TEST_CHECK(read_img(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 1 && img[8] == 0 && img[9] == 0);
    HS_VIRTIO_TEST_CHECK(set_sel_sub(HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 3));
    HS_VIRTIO_TEST_CHECK(read_img(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 0);
    for(uint32_t i = 8; i < 136; i++) HS_VIRTIO_TEST_CHECK(img[i] == 0);
    HS_VIRTIO_TEST_CHECK(set_sel_sub(HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 4));
    HS_VIRTIO_TEST_CHECK(read_img(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 128 && memcmp(img + 8, g_entries[4].data, 128) == 0);
    HS_VIRTIO_TEST_CHECK(set_sel_sub(HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 9));
    HS_VIRTIO_TEST_CHECK(read_img(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 0);
    /* ABS_INFO size20 五 le32；未配置 axis size0 */
    HS_VIRTIO_TEST_CHECK(set_sel_sub(HS_COMMON_VIRTIO_INPUT_CFG_ABS_INFO, 0));
    HS_VIRTIO_TEST_CHECK(read_img(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 20);
    HS_VIRTIO_TEST_CHECK((int32_t)hs_common_virtio_decode_u32(img + 8, false) == -10);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(img + 12, false) == 200u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(img + 16, false) == 1u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(img + 20, false) == 2u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(img + 24, false) == 3u);
    for(uint32_t i = 20; i < 128; i++) HS_VIRTIO_TEST_CHECK(img[8 + i] == 0);
    HS_VIRTIO_TEST_CHECK(set_sel_sub(HS_COMMON_VIRTIO_INPUT_CFG_ABS_INFO, 1));
    HS_VIRTIO_TEST_CHECK(read_img(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 20 &&
            hs_common_virtio_decode_u32(img + 12, false) == 1000u);
    HS_VIRTIO_TEST_CHECK(set_sel_sub(HS_COMMON_VIRTIO_INPUT_CFG_ABS_INFO, 2));
    HS_VIRTIO_TEST_CHECK(read_img(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 0);
    hs_common_virtio_input_deinit(&g_dev);
    /* PROP size0 条目接受但未暴露 */
    hs_common_virtio_input_cfg_entry_t ezero;
    hs_input_cfg_entry_init(&ezero, HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS, 0, 0);
    HS_VIRTIO_TEST_CHECK(init_single(&ezero) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(set_sel_sub(HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS, 0));
    HS_VIRTIO_TEST_CHECK(read_img(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 0);
    for(uint32_t i = 8; i < 136; i++) HS_VIRTIO_TEST_CHECK(img[i] == 0);
    hs_common_virtio_input_deinit(&g_dev);
    /* PROP size128 边界接受并查询 */
    hs_common_virtio_input_cfg_entry_t emax;
    hs_input_cfg_entry_init(&emax, HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS, 0, 128);
    for(uint32_t i = 0; i < 128; i++) emax.data[i] = (uint8_t)(i ^ 0x5a);
    HS_VIRTIO_TEST_CHECK(init_single(&emax) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(set_sel_sub(HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS, 0));
    HS_VIRTIO_TEST_CHECK(read_img(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 128 && memcmp(img + 8, emax.data, 128) == 0);
    hs_common_virtio_input_deinit(&g_dev);
    /* 非法参数 init 拒绝 */
    HS_VIRTIO_TEST_CHECK(try_bad(HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS, 1, 4) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(try_bad(HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS, 0, 129) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(try_bad(HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 1, 129) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(try_bad(HS_COMMON_VIRTIO_INPUT_CFG_ABS_INFO, 0, 19) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(try_bad(HS_COMMON_VIRTIO_INPUT_CFG_ABS_INFO, 3, 21) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    return true;
}
int main(void){ return run()?0:1; }
