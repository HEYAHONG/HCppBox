#include "hs_virtio_balloon_test_common.h"

static hs_common_virtio_balloon_t g_dev;
static hs_vt_env_t g_env;
static hs_balloon_test_mock_t g_mock;
static hs_common_virtio_balloon_backend_t g_backend;

static bool cfg_read(uint32_t off, uint32_t *val, bool legacy)
{
    uint8_t b[4] = { 0, 0, 0, 0 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, off, b, 4,
            legacy) == HS_COMMON_VIRTIO_OK);
    *val = hs_common_virtio_decode_u32(b, false);
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            (1u << 3) | (1u << 4), false, false) == HS_COMMON_VIRTIO_OK);
    uint32_t val = 0;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 16);
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(cfg_read(0, &val, false) && val == 0);
    HS_VIRTIO_TEST_CHECK(cfg_read(4, &val, false) && val == 0);
    HS_VIRTIO_TEST_CHECK(cfg_read(8, &val, false) && val == 0);
    HS_VIRTIO_TEST_CHECK(cfg_read(12, &val, false) && val == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);

    /* 写 num_pages / hint_cmd 忽略；actual 字节影子提交 */
    uint8_t b1[1] = { 0x12 };
    uint8_t b4[4] = { 0x11, 0x22, 0x33, 0x44 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 0, b4, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(cfg_read(0, &val, false) && val == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 8, b4, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(cfg_read(8, &val, false) && val == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);

    /* 单字节写 offset7 提交 shadow = 0x12000000 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 7, b1, 1, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.actual_changed_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_actual == 0x12000000u);
    HS_VIRTIO_TEST_CHECK(cfg_read(4, &val, false) && val == 0x12000000u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    /* 部分写不提交 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 4, b4, 2, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(cfg_read(4, &val, false) && val == 0x12000000u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    /* 4字节写提交 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 4, b4, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(cfg_read(4, &val, false) && val == 0x44332211u);
    HS_VIRTIO_TEST_CHECK(g_mock.actual_changed_calls == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 2);
    /* 相同值不 bump 但回调提交 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 4, b4, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.actual_changed_calls == 3);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 2);

    /* poison_val 在 FEATURES_OK 前可写（legacy_native 也 LE） */
    uint8_t p1[4] = { 0xdd, 0xcc, 0xbb, 0xaa };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 12, p1, 4, true) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.poison_changed_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_poison == 0xaabbccddu);
    HS_VIRTIO_TEST_CHECK(cfg_read(12, &val, true) && val == 0xaabbccddu);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 3);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    /* poison 字节影子 offset15 */
    uint8_t p2[1] = { 0x11 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 15, p2, 1, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(cfg_read(12, &val, false) && val == 0x11bbccddu);
    HS_VIRTIO_TEST_CHECK(g_mock.poison_changed_calls == 2);

    /* modern FEATURES_OK 之后未协商 bit4 -> poison 写忽略 */
    uint32_t gen_p = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_driver_features_write(&g_dev.base, 0, 0) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_driver_features_write(&g_dev.base, 1, 1) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 12, b4, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(cfg_read(12, &val, false) && val == 0x11bbccddu);
    HS_VIRTIO_TEST_CHECK(g_mock.poison_changed_calls == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen_p);
    hs_common_virtio_balloon_deinit(&g_dev);

    /* 协商 bit4 后 DRIVER_OK 前可写，DRIVER_OK 后忽略 */
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            (1u << 3) | (1u << 4), false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_driver_features_write(&g_dev.base, 0,
            1u << HS_COMMON_VIRTIO_BALLOON_F_PAGE_POISON) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_driver_features_write(&g_dev.base, 1, 1) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_FEATURES_OK) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 12, b4, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(cfg_read(12, &val, false) && val == 0x44332211u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == HS_COMMON_VIRTIO_OK);
    uint32_t poison_calls = g_mock.poison_changed_calls;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 12, p1, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(cfg_read(12, &val, false) && val == 0x44332211u);
    HS_VIRTIO_TEST_CHECK(g_mock.poison_changed_calls == poison_calls);
    hs_common_virtio_balloon_deinit(&g_dev);

    /* 仅 bit4（无 bit3）时 offset8 padding 读0写忽略 */
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            1u << 4, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 16);
    HS_VIRTIO_TEST_CHECK(cfg_read(8, &val, false) && val == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 8, b4, 4, false) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(cfg_read(8, &val, false) && val == 0);
    hs_common_virtio_balloon_deinit(&g_dev);

    /* 未提供 bit4：config_size=12，offset12 越界 */
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            1u << 3, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) == 12);
    uint8_t b[4] = { 1, 2, 3, 4 };
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 12, b, 4, false) !=
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, 12, b, 4, false) !=
            HS_COMMON_VIRTIO_OK);
    hs_common_virtio_balloon_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
