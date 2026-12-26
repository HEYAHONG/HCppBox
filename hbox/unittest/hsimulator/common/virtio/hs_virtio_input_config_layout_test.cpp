#include "hs_virtio_input_test_common.h"
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
static hs_common_virtio_input_cfg_entry_t g_entries[3];
static bool init_dev(void)
{
    hs_input_cfg_entry_init(&g_entries[0], HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 0, 3);
    memcpy(g_entries[0].data, "abc", 3);
    memset(g_entries[0].data + 3, 0x5a, 10); /* 参数尾部垃圾应补0 */
    hs_input_cfg_entry_init(&g_entries[1], HS_COMMON_VIRTIO_INPUT_CFG_ID_SERIAL, 0, 5);
    memcpy(g_entries[1].data, "SN123", 5);
    hs_input_cfg_entry_init(&g_entries[2], HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 1, 2);
    g_entries[2].data[0] = 0x05; g_entries[2].data[1] = 0x80;
    hs_input_test_prepare(&g_mock, &g_backend, g_entries, 3);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.base.device_id == 18);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 136);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.config_size_get(&g_dev, &g_dev.base) == 136);
    return true;
}
static bool read_full(uint8_t *buf, bool legacy)
{
    for(uint32_t off = 0; off < 136u; off += 4u)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, off,
                buf + off, 4, legacy) == HS_COMMON_VIRTIO_OK);
    }
    return true;
}
static bool read_cfg(uint32_t off, uint8_t *buf, size_t len, bool legacy, uint8_t *expect_last)
{
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, off, buf, len,
            legacy) == HS_COMMON_VIRTIO_OK);
    if(expect_last != NULL) *expect_last = buf[len - 1u];
    return true;
}
static bool write_cfg(uint32_t off, const uint8_t *buf, size_t len)
{
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, off, buf, len,
            false) == HS_COMMON_VIRTIO_OK);
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev());
    /* 提供前（无特性）始终可读：UNSET 视图 size0/u0/reserved0 */
    uint8_t img[136];
    HS_VIRTIO_TEST_CHECK(read_full(img, false));
    HS_VIRTIO_TEST_CHECK(img[0] == 0 && img[1] == 0 && img[2] == 0);
    for(uint32_t i = 3; i < sizeof(img); i++) HS_VIRTIO_TEST_CHECK(img[i] == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, NULL, 1,
            false) == HS_COMMON_VIRTIO_ERR_INVALID_ARG);
    uint8_t over = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 136, &over, 1,
            false) == HS_COMMON_VIRTIO_ERR_RANGE);
    uint8_t rbuf[4];
    HS_VIRTIO_TEST_CHECK(read_cfg(132, rbuf, 4, false, NULL));
    HS_VIRTIO_TEST_CHECK(read_cfg(134, rbuf, 2, false, NULL));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 136, rbuf, 4,
            false) == HS_COMMON_VIRTIO_ERR_RANGE);
    /* 正常协商后选择/查询 NAME */
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    uint8_t s = HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME;
    HS_VIRTIO_TEST_CHECK(write_cfg(0, &s, 1));
    HS_VIRTIO_TEST_CHECK(read_full(img, false));
    HS_VIRTIO_TEST_CHECK(img[0] == HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME &&
            img[1] == 0 && img[2] == 3);
    HS_VIRTIO_TEST_CHECK(memcmp(img + 8, "abc", 3) == 0);
    for(uint32_t i = 3; i < 8; i++) HS_VIRTIO_TEST_CHECK(img[8 + i] == 0);
    /* legacy_native 参数忽略：始终 LE 同视图 */
    uint8_t img2[136];
    HS_VIRTIO_TEST_CHECK(read_full(img2, true));
    HS_VIRTIO_TEST_CHECK(memcmp(img, img2, sizeof(img)) == 0);
    /* 单字节 subsel 写入与 offset0 len2 跨字段更新 */
    uint8_t sub = 0;
    HS_VIRTIO_TEST_CHECK(write_cfg(1, &sub, 1));
    uint8_t pair[2] = {HS_COMMON_VIRTIO_INPUT_CFG_ID_SERIAL, 0};
    HS_VIRTIO_TEST_CHECK(write_cfg(0, pair, 2));
    HS_VIRTIO_TEST_CHECK(read_full(img, false));
    HS_VIRTIO_TEST_CHECK(img[0] == HS_COMMON_VIRTIO_INPUT_CFG_ID_SERIAL &&
            img[1] == 0 && img[2] == 5);
    HS_VIRTIO_TEST_CHECK(memcmp(img + 8, "SN123", 5) == 0);
    for(uint32_t i = 5; i < 8; i++) HS_VIRTIO_TEST_CHECK(img[8 + i] == 0);
    /* 1/2/4 宽度与跨字段读取 */
    uint8_t b1 = 0, b2[2], b4[4];
    HS_VIRTIO_TEST_CHECK(read_cfg(1, &b1, 1, false, NULL));
    HS_VIRTIO_TEST_CHECK(b1 == 0);
    HS_VIRTIO_TEST_CHECK(read_cfg(2, b2, 2, false, NULL));
    HS_VIRTIO_TEST_CHECK(b2[0] == 5 && b2[1] == 0);
    HS_VIRTIO_TEST_CHECK(read_cfg(4, b4, 4, false, NULL));
    for(uint32_t i = 0; i < 4; i++) HS_VIRTIO_TEST_CHECK(b4[i] == 0);
    uint8_t b7 = 0xff, b8 = 0, b9 = 0;
    HS_VIRTIO_TEST_CHECK(read_cfg(7, &b7, 1, false, NULL));
    HS_VIRTIO_TEST_CHECK(read_cfg(8, &b8, 1, false, NULL));
    HS_VIRTIO_TEST_CHECK(read_cfg(9, &b9, 1, false, NULL));
    HS_VIRTIO_TEST_CHECK(b7 == 0 && b8 == 'S' && b9 == 'N');
    uint8_t last = 0;
    HS_VIRTIO_TEST_CHECK(read_cfg(135, &last, 1, false, NULL));
    HS_VIRTIO_TEST_CHECK(last == 0);
    HS_VIRTIO_TEST_CHECK(read_cfg(8, b4, 4, false, NULL));
    HS_VIRTIO_TEST_CHECK(memcmp(b4, "SN12", 4) == 0);
    /* offset0 len4 只取前2字节更新 select/subsel，忽略 size/reserved 写 */
    uint8_t q4[4] = {HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 0, 0xff, 0xff};
    HS_VIRTIO_TEST_CHECK(write_cfg(0, q4, 4));
    HS_VIRTIO_TEST_CHECK(read_full(img, false));
    HS_VIRTIO_TEST_CHECK(img[0] == HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME &&
            img[1] == 0 && img[2] == 3 && img[3] == 0 && img[4] == 0 && img[5] == 0);
    /* offset>=2 写全部忽略：size/reserved/u 不变 */
    uint8_t junk[4] = {0xff, 0xff, 0xff, 0xff};
    HS_VIRTIO_TEST_CHECK(write_cfg(2, junk, 2));
    HS_VIRTIO_TEST_CHECK(write_cfg(4, junk, 4));
    HS_VIRTIO_TEST_CHECK(write_cfg(8, junk, 4));
    HS_VIRTIO_TEST_CHECK(read_full(img, false));
    HS_VIRTIO_TEST_CHECK(img[0] == HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME &&
            img[2] == 3 && memcmp(img + 8, "abc", 3) == 0 && img[3] == 0);
    /* offset0 len4 从 NAME 切到 EV_BITS subsel1 也同步更新 */
    uint8_t ev[2] = {HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 1};
    HS_VIRTIO_TEST_CHECK(write_cfg(0, ev, 2));
    HS_VIRTIO_TEST_CHECK(read_full(img, false));
    HS_VIRTIO_TEST_CHECK(img[0] == HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS &&
            img[1] == 1 && img[2] == 2 && img[8] == 0x05 && img[9] == 0x80 && img[10] == 0);
    hs_common_virtio_input_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
