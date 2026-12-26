#include "hs_virtio_input_test_common.h"
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
static hs_common_virtio_input_cfg_entry_t g_entries[6];
static bool read_all(uint8_t *img)
{
    for(uint32_t off = 0; off < 136u; off += 4u)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, off,
                img + off, 4, false) == HS_COMMON_VIRTIO_OK);
    }
    return true;
}
static bool write_sel(uint8_t sel, uint8_t sub)
{
    uint8_t b[2] = {sel, sub};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, b, 2,
            false) == HS_COMMON_VIRTIO_OK);
    return true;
}
static hs_common_virtio_error_t try_bad(const hs_common_virtio_input_cfg_entry_t *e,
        uint32_t count)
{
    hs_input_test_mock_t m; hs_common_virtio_input_backend_t b;
    hs_input_test_prepare(&m, &b, e, count);
    hs_vt_env_t env;
    hs_vt_env_init(&env);
    hs_common_virtio_input_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_input_t dev;
    return hs_common_virtio_input_init(&dev, &b, &rt);
}
static bool run(void)
{
    hs_input_cfg_entry_init(&g_entries[0], HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 0, 3);
    memcpy(g_entries[0].data, "ACM", 3);
    memset(g_entries[0].data + 3, 0x77, 20);
    hs_input_cfg_entry_init(&g_entries[1], HS_COMMON_VIRTIO_INPUT_CFG_ID_SERIAL, 0, 4);
    memcpy(g_entries[1].data, "SER1", 4);
    hs_input_cfg_entry_init(&g_entries[2], HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS, 0, 4);
    g_entries[2].data[0] = 0x01; g_entries[2].data[3] = 0x80;
    hs_input_cfg_entry_init(&g_entries[3], HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 1, 2);
    g_entries[3].data[0] = 0x11; g_entries[3].data[1] = 0x22;
    hs_input_cfg_entry_init(&g_entries[4], HS_COMMON_VIRTIO_INPUT_CFG_ABS_INFO, 0, 20);
    for(uint32_t i = 0; i < 20; i++) g_entries[4].data[i] = (uint8_t)(i + 1u);
    hs_input_cfg_entry_init(&g_entries[5], HS_COMMON_VIRTIO_INPUT_CFG_ID_DEVIDS, 0, 8);
    for(uint32_t i = 0; i < 8; i++) g_entries[5].data[i] = (uint8_t)(0xa0u + i);
    hs_input_test_prepare(&g_mock, &g_backend, g_entries, 6);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    uint8_t img[136];
    /* UNSET/未知 select size0/u0 */
    HS_VIRTIO_TEST_CHECK(read_all(img));
    HS_VIRTIO_TEST_CHECK(img[0] == 0 && img[2] == 0);
    for(uint32_t i = 8; i < 136; i++) HS_VIRTIO_TEST_CHECK(img[i] == 0);
    HS_VIRTIO_TEST_CHECK(write_sel(0x20, 0));
    HS_VIRTIO_TEST_CHECK(read_all(img));
    HS_VIRTIO_TEST_CHECK(img[0] == 0x20 && img[2] == 0);
    for(uint32_t i = 8; i < 136; i++) HS_VIRTIO_TEST_CHECK(img[i] == 0);
    HS_VIRTIO_TEST_CHECK(write_sel(0x00, 0));
    HS_VIRTIO_TEST_CHECK(read_all(img));
    HS_VIRTIO_TEST_CHECK(img[0] == 0 && img[2] == 0);
    /* NAME subsel!=0 -> size0；匹配条目拷贝+尾部补0 */
    HS_VIRTIO_TEST_CHECK(write_sel(HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 1));
    HS_VIRTIO_TEST_CHECK(read_all(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 0);
    for(uint32_t i = 8; i < 136; i++) HS_VIRTIO_TEST_CHECK(img[i] == 0);
    HS_VIRTIO_TEST_CHECK(write_sel(HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 0));
    HS_VIRTIO_TEST_CHECK(read_all(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 3 && memcmp(img + 8, "ACM", 3) == 0);
    for(uint32_t i = 3; i < 8; i++) HS_VIRTIO_TEST_CHECK(img[8 + i] == 0);
    HS_VIRTIO_TEST_CHECK(write_sel(HS_COMMON_VIRTIO_INPUT_CFG_ID_SERIAL, 2));
    HS_VIRTIO_TEST_CHECK(read_all(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 0);
    HS_VIRTIO_TEST_CHECK(write_sel(HS_COMMON_VIRTIO_INPUT_CFG_ID_SERIAL, 0));
    HS_VIRTIO_TEST_CHECK(read_all(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 4 && memcmp(img + 8, "SER1", 4) == 0);
    for(uint32_t i = 4; i < 8; i++) HS_VIRTIO_TEST_CHECK(img[8 + i] == 0);
    /* 未配置组合返回 size0/u0 */
    HS_VIRTIO_TEST_CHECK(write_sel(HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS, 1));
    HS_VIRTIO_TEST_CHECK(read_all(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 0);
    for(uint32_t i = 8; i < 136; i++) HS_VIRTIO_TEST_CHECK(img[i] == 0);
    HS_VIRTIO_TEST_CHECK(write_sel(HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 9));
    HS_VIRTIO_TEST_CHECK(read_all(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 0);
    HS_VIRTIO_TEST_CHECK(write_sel(HS_COMMON_VIRTIO_INPUT_CFG_ABS_INFO, 7));
    HS_VIRTIO_TEST_CHECK(read_all(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 0);
    /* 无信息设备 entry_count=0 全部 size0 */
    hs_common_virtio_input_deinit(&g_dev);
    hs_input_test_prepare(&g_mock, &g_backend, NULL, 0);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(write_sel(HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 0));
    HS_VIRTIO_TEST_CHECK(read_all(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 0);
    for(uint32_t i = 8; i < 136; i++) HS_VIRTIO_TEST_CHECK(img[i] == 0);
    hs_common_virtio_input_deinit(&g_dev);

    /* 非法/重复条目 init 拒绝 */
    hs_common_virtio_input_cfg_entry_t bad[2];
    hs_input_cfg_entry_init(&bad[0], HS_COMMON_VIRTIO_INPUT_CFG_UNSET, 0, 1);
    HS_VIRTIO_TEST_CHECK(try_bad(bad, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_input_cfg_entry_init(&bad[0], 0x55, 0, 1);
    HS_VIRTIO_TEST_CHECK(try_bad(bad, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_input_cfg_entry_init(&bad[0], HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 1, 1);
    HS_VIRTIO_TEST_CHECK(try_bad(bad, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_input_cfg_entry_init(&bad[0], HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 0, 129);
    HS_VIRTIO_TEST_CHECK(try_bad(bad, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_input_cfg_entry_init(&bad[0], HS_COMMON_VIRTIO_INPUT_CFG_ID_DEVIDS, 1, 8);
    HS_VIRTIO_TEST_CHECK(try_bad(bad, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_input_cfg_entry_init(&bad[0], HS_COMMON_VIRTIO_INPUT_CFG_ID_DEVIDS, 0, 7);
    HS_VIRTIO_TEST_CHECK(try_bad(bad, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_input_cfg_entry_init(&bad[0], HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS, 1, 4);
    HS_VIRTIO_TEST_CHECK(try_bad(bad, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_input_cfg_entry_init(&bad[0], HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS, 0, 129);
    HS_VIRTIO_TEST_CHECK(try_bad(bad, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_input_cfg_entry_init(&bad[0], HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 1, 129);
    HS_VIRTIO_TEST_CHECK(try_bad(bad, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_input_cfg_entry_init(&bad[0], HS_COMMON_VIRTIO_INPUT_CFG_ABS_INFO, 0, 19);
    HS_VIRTIO_TEST_CHECK(try_bad(bad, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_input_cfg_entry_init(&bad[0], HS_COMMON_VIRTIO_INPUT_CFG_ABS_INFO, 0, 21);
    HS_VIRTIO_TEST_CHECK(try_bad(bad, 1) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_input_cfg_entry_init(&bad[0], HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 0, 1);
    hs_input_cfg_entry_init(&bad[1], HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 0, 2);
    HS_VIRTIO_TEST_CHECK(try_bad(bad, 2) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    /* entries=NULL count>0 / count>MAX */
    hs_common_virtio_input_backend_t tmpb;
    hs_input_test_prepare(&g_mock, &tmpb, NULL, 1);
    hs_vt_env_init(&g_env);
    hs_common_virtio_input_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, g_env, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_init(&g_dev, &tmpb, &rt) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    hs_input_cfg_entry_init(&bad[0], HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 0, 0);
    HS_VIRTIO_TEST_CHECK(try_bad(bad, HS_COMMON_VIRTIO_INPUT_MAX_CFG_ENTRIES + 1u) ==
            HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    return true;
}
int main(void){ return run()?0:1; }
