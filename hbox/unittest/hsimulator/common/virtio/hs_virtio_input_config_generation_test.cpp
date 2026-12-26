#include "hs_virtio_input_test_common.h"
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
static hs_common_virtio_input_cfg_entry_t g_entries[2];
static uint8_t status_base(void)
{
    return HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER |
           HS_COMMON_VIRTIO_STATUS_FEATURES_OK | HS_COMMON_VIRTIO_STATUS_DRIVER_OK;
}
static bool read_full(uint8_t *img)
{
    for(uint32_t off = 0; off < 136u; off += 4u)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, off,
                img + off, 4, false) == HS_COMMON_VIRTIO_OK);
    }
    return true;
}
static bool init_dev(void)
{
    hs_input_cfg_entry_init(&g_entries[0], HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 0, 3);
    memcpy(g_entries[0].data, "abc", 3);
    hs_input_cfg_entry_init(&g_entries[1], HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 1, 2);
    g_entries[1].data[0] = 0x01; g_entries[1].data[1] = 0x02;
    hs_input_test_prepare(&g_mock, &g_backend, g_entries, 2);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    return true;
}
static bool cfg_write_pub(uint32_t off, const uint8_t *b, size_t len,
        hs_common_virtio_error_t expect)
{
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_write(&g_dev.base, off, b, len,
            false) == expect);
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev());
    uint32_t gen0 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.features_commit == NULL);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {HS_COMMON_VIRTIO_F_SUSPEND}) ==
            HS_COMMON_VIRTIO_OK);
    /* features_commit NULL 无操作不 bump */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    g_env.irq.calls = 0;
    /* select/subsel 实际改变静默 bump 无 IRQ/pending */
    uint8_t ab[2] = {HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 0};
    HS_VIRTIO_TEST_CHECK(cfg_write_pub(0, ab, 2, HS_COMMON_VIRTIO_OK));
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(gen == gen0 + 1u);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    HS_VIRTIO_TEST_CHECK(g_env.irq.calls == 0);
    /* 写相同值不 bump */
    HS_VIRTIO_TEST_CHECK(cfg_write_pub(0, ab, 2, HS_COMMON_VIRTIO_OK));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    /* 仅 subsel 改变 offset1 len1 bump */
    uint8_t sub = 1;
    HS_VIRTIO_TEST_CHECK(cfg_write_pub(1, &sub, 1, HS_COMMON_VIRTIO_OK));
    HS_VIRTIO_TEST_CHECK(g_dev.cfg_subsel == 1);
    gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(gen == gen0 + 2u);
    /* offset0 len4 更新 select/subsel，忽略 size/reserved 写 */
    uint8_t ev4[4] = {HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 0, 0xaa, 0xbb};
    HS_VIRTIO_TEST_CHECK(cfg_write_pub(0, ev4, 4, HS_COMMON_VIRTIO_OK));
    HS_VIRTIO_TEST_CHECK(g_dev.cfg_select == HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS &&
            g_dev.cfg_subsel == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ops.features_commit == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    uint8_t img[136];
    HS_VIRTIO_TEST_CHECK(read_full(img));
    HS_VIRTIO_TEST_CHECK(img[0] == HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS && img[1] == 0 &&
            img[2] == 0); /* EV subsel00 无条目 */
    uint8_t junk[4] = {0xff, 0xff, 0xff, 0xff};
    gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(cfg_write_pub(4, junk, 4, HS_COMMON_VIRTIO_OK));
    HS_VIRTIO_TEST_CHECK(cfg_write_pub(2, junk, 2, HS_COMMON_VIRTIO_OK));
    HS_VIRTIO_TEST_CHECK(cfg_write_pub(8, junk, 4, HS_COMMON_VIRTIO_OK));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    /* 设置回 NAME0 供挂起测试 */
    uint8_t name0[2] = {HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 0};
    HS_VIRTIO_TEST_CHECK(cfg_write_pub(0, name0, 2, HS_COMMON_VIRTIO_OK));
    uint8_t oldsel = g_dev.cfg_select, oldsub = g_dev.cfg_subsel;
    uint32_t gens = hs_common_virtio_device_config_generation_get(&g_dev.base);
    /* suspend_pending/挂起：core 门控 + 直接设备回调返回 false 不修改/不 bump */
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0xffu);
    g_env.irq.calls = 0;
    uint8_t ev[2] = {HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS, 1};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(!g_dev.ops.config_write(&g_dev.base, 0, ev, 2, false));
    HS_VIRTIO_TEST_CHECK(g_dev.cfg_select == oldsel && g_dev.cfg_subsel == oldsub);
    HS_VIRTIO_TEST_CHECK(cfg_write_pub(0, ev, 2, HS_COMMON_VIRTIO_ERR_STATE));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gens);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(!g_dev.ops.config_write(&g_dev.base, 0, ev, 2, false));
    HS_VIRTIO_TEST_CHECK(g_dev.cfg_select == oldsel && g_dev.cfg_subsel == oldsub);
    HS_VIRTIO_TEST_CHECK(cfg_write_pub(0, ev, 2, HS_COMMON_VIRTIO_ERR_STATE));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gens);
    hs_common_virtio_device_lock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_bump_locked(&g_dev.base) ==
            HS_COMMON_VIRTIO_ERR_STATE);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_changed_locked(&g_dev.base, true) ==
            HS_COMMON_VIRTIO_ERR_STATE);
    hs_common_virtio_device_unlock(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gens);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) == 0);
    HS_VIRTIO_TEST_CHECK(g_env.irq.calls == 0);
    /* resume_pending 同样门控，恢复后可写 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base()) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(!g_dev.ops.config_write(&g_dev.base, 0, ev, 2, false));
    HS_VIRTIO_TEST_CHECK(cfg_write_pub(0, ev, 2, HS_COMMON_VIRTIO_ERR_STATE));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(cfg_write_pub(0, ev, 2, HS_COMMON_VIRTIO_OK));
    HS_VIRTIO_TEST_CHECK(g_dev.cfg_select == HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS &&
            g_dev.cfg_subsel == 1);
    uint32_t gen_after_resume = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(gen_after_resume == gens + 1u);
    /* 设备 reset：不额外 bump，core 仅递增一次；select/subsel=0 视图 UNSET，静态表保留 */
    HS_VIRTIO_TEST_CHECK(cfg_write_pub(0, name0, 2, HS_COMMON_VIRTIO_OK));
    uint32_t genr = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == genr + 1u);
    HS_VIRTIO_TEST_CHECK(g_dev.cfg_select == 0 && g_dev.cfg_subsel == 0);
    HS_VIRTIO_TEST_CHECK(read_full(img));
    HS_VIRTIO_TEST_CHECK(img[0] == 0 && img[1] == 0 && img[2] == 0);
    for(uint32_t i = 8; i < 136; i++) HS_VIRTIO_TEST_CHECK(img[i] == 0);
    /* 重新协商后静态表仍可查询 */
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {HS_COMMON_VIRTIO_F_SUSPEND}) ==
            HS_COMMON_VIRTIO_OK);
    uint32_t gen_after_ren = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(gen_after_ren == genr + 1u);
    HS_VIRTIO_TEST_CHECK(cfg_write_pub(0, name0, 2, HS_COMMON_VIRTIO_OK));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) ==
            genr + 2u);
    HS_VIRTIO_TEST_CHECK(read_full(img));
    HS_VIRTIO_TEST_CHECK(img[2] == 3 && memcmp(img + 8, "abc", 3) == 0);
    hs_common_virtio_input_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
