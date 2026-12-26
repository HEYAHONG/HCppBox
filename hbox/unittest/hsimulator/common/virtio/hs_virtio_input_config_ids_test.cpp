#include "hs_virtio_input_test_common.h"
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
static hs_common_virtio_input_cfg_entry_t g_entry;
static bool read_full(uint8_t *img)
{
    for(uint32_t off = 0; off < 136u; off += 4u)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, off,
                img + off, 4, false) == HS_COMMON_VIRTIO_OK);
    }
    return true;
}
static hs_common_virtio_error_t try_bad(uint8_t subsel, uint8_t size)
{
    hs_common_virtio_input_cfg_entry_t e;
    hs_input_cfg_entry_init(&e, HS_COMMON_VIRTIO_INPUT_CFG_ID_DEVIDS, subsel, size);
    hs_input_test_mock_t m; hs_common_virtio_input_backend_t b;
    hs_input_test_prepare(&m, &b, &e, 1);
    hs_vt_env_t env; hs_vt_env_init(&env);
    hs_common_virtio_input_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_input_t dev;
    return hs_common_virtio_input_init(&dev, &b, &rt);
}
static bool run(void)
{
    hs_input_cfg_entry_init(&g_entry, HS_COMMON_VIRTIO_INPUT_CFG_ID_DEVIDS, 0, 8);
    hs_common_virtio_encode_u16(g_entry.data + 0, 0x0003u, false); /* USB */
    hs_common_virtio_encode_u16(g_entry.data + 2, 0x1234u, false);
    hs_common_virtio_encode_u16(g_entry.data + 4, 0xabcdu, false);
    hs_common_virtio_encode_u16(g_entry.data + 6, 0x0102u, false);
    memset(g_entry.data + 8, 0x7e, 12);
    hs_input_test_prepare(&g_mock, &g_backend, &g_entry, 1);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    uint8_t sel[2] = {HS_COMMON_VIRTIO_INPUT_CFG_ID_DEVIDS, 0};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, sel, 2,
            false) == HS_COMMON_VIRTIO_OK);
    uint8_t img[136], b8[8], b2[2];
    HS_VIRTIO_TEST_CHECK(read_full(img));
    HS_VIRTIO_TEST_CHECK(img[0] == HS_COMMON_VIRTIO_INPUT_CFG_ID_DEVIDS && img[1] == 0 &&
            img[2] == 8);
    HS_VIRTIO_TEST_CHECK(memcmp(img + 8, g_entry.data, 8) == 0);
    for(uint32_t i = 8; i < 24; i++) HS_VIRTIO_TEST_CHECK(img[8 + i] == 0);
    /* 8B 偏移/LE 解码 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 8, b8, 4,
            false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 12, b8 + 4, 4,
            false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(b8 + 0, false) == 0x0003);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(b8 + 2, false) == 0x1234);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(b8 + 4, false) == 0xabcd);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(b8 + 6, false) == 0x0102);
    /* 跨字段/reserved 与末尾字段读取 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 6, b2, 2,
            false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b2[0] == 0 && b2[1] == 0);
    HS_VIRTIO_TEST_CHECK(read_full(img));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 14, b2, 2,
            false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(b2[0] == 0x02 && b2[1] == 0x01);
    /* 写 subsel!=0 后无匹配 size0/u0 */
    uint8_t sub = 1;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 1, &sub, 1,
            false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(read_full(img));
    HS_VIRTIO_TEST_CHECK(img[1] == 1 && img[2] == 0);
    for(uint32_t i = 8; i < 136; i++) HS_VIRTIO_TEST_CHECK(img[i] == 0);
    hs_common_virtio_input_deinit(&g_dev);

    /* 无 DEVIDS 条目 size0 */
    hs_input_test_prepare(&g_mock, &g_backend, NULL, 0);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, sel, 2,
            false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(read_full(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 0);
    for(uint32_t i = 8; i < 136; i++) HS_VIRTIO_TEST_CHECK(img[i] == 0);
    hs_common_virtio_input_deinit(&g_dev);
    /* size!=8 或 subsel!=0 init 拒绝 */
    HS_VIRTIO_TEST_CHECK(try_bad(0, 0) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(try_bad(0, 7) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(try_bad(0, 9) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(try_bad(0, 20) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    HS_VIRTIO_TEST_CHECK(try_bad(1, 8) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    return true;
}
int main(void){ return run()?0:1; }
