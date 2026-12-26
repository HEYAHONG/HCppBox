#include "hs_virtio_blk_test_common.h"

static hs_common_virtio_blk_t g_dev;
static hs_vt_env_t g_env;
static hs_blk_test_mock_t g_mock;
static hs_common_virtio_blk_backend_t g_backend;

static bool setup_blk(const hs_common_virtio_blk_backend_config_t *cfg,
        uint32_t nqueues)
{
    if(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, cfg) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_blk_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    return hs_blk_queues(&g_dev, nqueues);
}
static void build_zoned_cfg(hs_common_virtio_blk_backend_config_t *cfg,
        uint8_t model, uint16_t capacity)
{
    hs_blk_default_config(cfg);
    cfg->capacity_sectors = capacity;
    cfg->zoned_model = model;
    cfg->zone_sectors = 8;
    cfg->write_granularity = 512;
    cfg->max_append_sectors = 0;
    cfg->supports_discard = 0;
    cfg->supports_secure_erase = 0;
}
static uint8_t submit_cmd(uint32_t type, uint64_t sector)
{
    hs_blk_build_hdr(&g_env.mem, 0x8000, type, 0, sector);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16, 0x10000, 1);
    return hs_blk_last_status(&g_env.mem, 0x10000, 1);
}
static uint8_t submit_out(uint64_t sector, uint32_t nsectors, uint64_t in_addr)
{
    uint32_t data_len = nsectors * 512u;
    hs_blk_build_hdr(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_OUT, 0, sector);
    uint8_t buf[1024]; memset(buf, 0x5a, sizeof(buf));
    for(uint32_t i = 0; i < data_len; i += (data_len < 1024 ? data_len : 1024))
    {
        uint32_t c = data_len - i; if(c > 1024) c = 1024;
        hs_virtio_test_mem_store_bytes(&g_env.mem, 0x8000 + 16 + i, buf, c);
        if(c == 0) break;
    }
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16 + data_len, in_addr, 1);
    return hs_blk_last_status(&g_env.mem, in_addr, 1);
}

static bool run(void)
{
    hs_common_virtio_blk_backend_config_t cfg;
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HA, 0x40);
    cfg.max_open_zones = 1; cfg.max_active_zones = 1;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    /* EMPTY CLOSE/FINISH -> INVALID_CMD；RESET 幂等 OK；RESET_ALL 清资源 */
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_CLOSE, 0) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_FINISH, 0) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_RESET, 0) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_RESET_ALL, 0) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    /* OPEN/CLOSE 幂等/资源 */
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN, 0) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_state == HS_COMMON_VIRTIO_BLK_ZS_EOPEN);
    HS_VIRTIO_TEST_CHECK(g_dev.open_zones == 1 && g_dev.active_zones == 1);
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN, 0) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN, 8) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_ACTIVE_RESOURCE);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[1].z_state == HS_COMMON_VIRTIO_BLK_ZS_EMPTY);
    HS_VIRTIO_TEST_CHECK(g_dev.open_zones == 1 && g_dev.active_zones == 1);
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_CLOSE, 0) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_state == HS_COMMON_VIRTIO_BLK_ZS_EMPTY);
    HS_VIRTIO_TEST_CHECK(g_dev.open_zones == 0 && g_dev.active_zones == 0);
    /* EOPEN 写入非起点 -> wp 推进；CLOSE -> CLOSED；OPEN -> EOPEN */
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN, 8) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(submit_out(8, 1, 0x10000) == HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[1].z_wp == 9);
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_CLOSE, 8) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[1].z_state == HS_COMMON_VIRTIO_BLK_ZS_CLOSED);
    HS_VIRTIO_TEST_CHECK(g_dev.open_zones == 0 && g_dev.active_zones == 1);
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN, 8) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[1].z_state == HS_COMMON_VIRTIO_BLK_ZS_EOPEN);
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_CLOSE, 8) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[1].z_state == HS_COMMON_VIRTIO_BLK_ZS_CLOSED);
    /* CLOSED FINISH -> FULL；FULL 幂等与非法 */
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_FINISH, 8) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[1].z_state == HS_COMMON_VIRTIO_BLK_ZS_FULL);
    HS_VIRTIO_TEST_CHECK(g_dev.open_zones == 0 && g_dev.active_zones == 0);
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_FINISH, 8) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN, 8) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_CLOSE, 8) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    /* RESET FULL -> EMPTY/wp=start */
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_RESET, 8) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[1].z_state == HS_COMMON_VIRTIO_BLK_ZS_EMPTY &&
            g_dev.zones[1].z_wp == 8);
    /* CLOSED 写 -> IOPEN；RESET 后端错误不改状态；成功释放 */
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN, 8) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(submit_out(8, 1, 0x10000) == HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_CLOSE, 8) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(submit_out(10, 1, 0x10000) == HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[1].z_state == HS_COMMON_VIRTIO_BLK_ZS_IOPEN);
    HS_VIRTIO_TEST_CHECK(g_dev.open_zones == 1 && g_dev.active_zones == 1);
    g_mock.result = HS_COMMON_VIRTIO_BLK_BACKEND_ZONE_INVALID_CMD;
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_RESET, 8) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[1].z_state == HS_COMMON_VIRTIO_BLK_ZS_IOPEN);
    HS_VIRTIO_TEST_CHECK(g_dev.open_zones == 1 && g_dev.active_zones == 1);
    g_mock.result = HS_COMMON_VIRTIO_BLK_BACKEND_OK;
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_RESET, 8) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[1].z_state == HS_COMMON_VIRTIO_BLK_ZS_EMPTY &&
            g_dev.open_zones == 0 && g_dev.active_zones == 0);
    /* RESET_ALL 重置所有顺序 zone */
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_FINISH, 16) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN, 16) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_RESET_ALL, 0) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[2].z_state == HS_COMMON_VIRTIO_BLK_ZS_EMPTY &&
            g_dev.open_zones == 0 && g_dev.active_zones == 0);
    /* 非法 zone 起始/越界 */
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN, 4) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN, 0x40) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
