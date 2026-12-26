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

static uint8_t submit_append(uint64_t sector, uint32_t nsectors, uint64_t data_addr,
        uint64_t in_addr, uint64_t *append_out)
{
    uint32_t data_len = nsectors * 512u;
    hs_blk_build_hdr(&g_env.mem, data_addr, HS_COMMON_VIRTIO_BLK_T_ZONE_APPEND, 0, sector);
    uint8_t buf[512]; memset(buf, 0x3c, sizeof(buf));
    for(uint32_t i = 0; i < data_len; i += 512)
        hs_virtio_test_mem_store_bytes(&g_env.mem, data_addr + 16 + i, buf, 512);
    hs_blk_submit(&g_dev, &g_env, 0, data_addr, 16 + data_len, in_addr, 9);
    if(append_out != NULL)
    {
        uint8_t b[8];
        hs_virtio_test_mem_load_bytes(&g_env.mem, in_addr, b, 8);
        *append_out = hs_common_virtio_decode_u64(b, false);
    }
    return hs_blk_last_status(&g_env.mem, in_addr, 9);
}
static bool run(void)
{
    hs_common_virtio_blk_backend_config_t cfg;
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HM, 0x40);
    cfg.max_open_zones = 3; cfg.max_active_zones = 3;
    cfg.max_append_sectors = 2; cfg.write_granularity = 512;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    /* REQ_FLAGS 协商下 ZONE_APPEND 非 0 flags -> UNSUPP 且不调用后端 */
    uint32_t flags_calls = g_mock.submit_calls;
    hs_blk_build_hdr(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_ZONE_APPEND, 1, 8);
    uint8_t zdata[512]; memset(zdata, 0x3c, sizeof(zdata));
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x8400 + 16, zdata, sizeof(zdata));
    hs_blk_submit(&g_dev, &g_env, 0, 0x8400, 16 + 512, 0x10400, 9);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 9) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == flags_calls);
    /* SWR 顺序写 wp/granularity/UNALIGNED_WP/跨 zone */
    HS_VIRTIO_TEST_CHECK(submit_out(0, 1, 0x10000) == HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_state == HS_COMMON_VIRTIO_BLK_ZS_IOPEN &&
            g_dev.zones[0].z_wp == 1);
    HS_VIRTIO_TEST_CHECK(submit_out(2, 1, 0x10000) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_UNALIGNED_WP);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_wp == 1);
    HS_VIRTIO_TEST_CHECK(submit_out(7, 2, 0x10000) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    HS_VIRTIO_TEST_CHECK(submit_out(1, 1, 0x10000) == HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_wp == 2);
    HS_VIRTIO_TEST_CHECK(submit_out(5, 3, 0x10000) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_UNALIGNED_WP);
    /* 重置 zone0 释放资源后测试写满转 FULL */
    HS_VIRTIO_TEST_CHECK(submit_cmd(HS_COMMON_VIRTIO_BLK_T_ZONE_RESET, 0) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.open_zones == 0 && g_dev.active_zones == 0);
    HS_VIRTIO_TEST_CHECK(submit_out(0, 4, 0x10000) == HS_COMMON_VIRTIO_BLK_S_OK);
    /* 写完4 -> wp4, 再来4 -> FULL */
    HS_VIRTIO_TEST_CHECK(submit_out(4, 3, 0x10000) == HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_wp == 7);
    HS_VIRTIO_TEST_CHECK(submit_out(7, 1, 0x10000) == HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_state == HS_COMMON_VIRTIO_BLK_ZS_FULL);
    HS_VIRTIO_TEST_CHECK(g_dev.open_zones == 0 && g_dev.active_zones == 0);
    HS_VIRTIO_TEST_CHECK(submit_out(0, 1, 0x10000) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    /* ZONE_APPEND 布局 9B/append_sector/写满转 FULL */
    uint64_t ap = 0;
    HS_VIRTIO_TEST_CHECK(submit_append(8, 2, 0x8400, 0x10400, &ap) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(ap == 8);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[1].z_state == HS_COMMON_VIRTIO_BLK_ZS_IOPEN &&
            g_dev.zones[1].z_wp == 10);
    HS_VIRTIO_TEST_CHECK(submit_append(8, 2, 0x8400, 0x10400, &ap) ==
            HS_COMMON_VIRTIO_BLK_S_OK && ap == 10);
    HS_VIRTIO_TEST_CHECK(submit_append(8, 2, 0x8400, 0x10400, &ap) ==
            HS_COMMON_VIRTIO_BLK_S_OK && ap == 12);
    HS_VIRTIO_TEST_CHECK(submit_append(8, 2, 0x8400, 0x10400, &ap) ==
            HS_COMMON_VIRTIO_BLK_S_OK && ap == 14);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[1].z_state == HS_COMMON_VIRTIO_BLK_ZS_FULL &&
            g_dev.open_zones == 0 && g_dev.active_zones == 0);
    HS_VIRTIO_TEST_CHECK(submit_append(8, 2, 0x8400, 0x10400, &ap) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    /* 非 zone 起始/非 SWR 等错误 */
    HS_VIRTIO_TEST_CHECK(submit_append(9, 1, 0x8400, 0x10400, &ap) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    /* 写粒度错 -> UNALIGNED_WP */
    hs_common_virtio_blk_deinit(&g_dev);
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HM, 0x40);
    cfg.write_granularity = 1024; cfg.max_append_sectors = 2;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    HS_VIRTIO_TEST_CHECK(submit_out(0, 1, 0x10000) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_UNALIGNED_WP);
    HS_VIRTIO_TEST_CHECK(submit_out(0, 2, 0x10000) == HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_wp == 2);
    /* SWP 随机写 */
    hs_common_virtio_blk_deinit(&g_dev);
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HA, 0x40);
    cfg.max_append_sectors = 2;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    HS_VIRTIO_TEST_CHECK(submit_out(2, 1, 0x10000) == HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_state == HS_COMMON_VIRTIO_BLK_ZS_IOPEN &&
            g_dev.zones[0].z_wp == 0);
    HS_VIRTIO_TEST_CHECK(submit_out(0, 1, 0x10000) == HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_wp == 1);
    /* ZONE_APPEND 非 SWR -> INVALID_CMD */
    HS_VIRTIO_TEST_CHECK(submit_append(8, 1, 0x8400, 0x10400, &ap) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    hs_common_virtio_blk_deinit(&g_dev);
    /* max_append=0 -> UNSUPP；资源不足 -> OPEN_RESOURCE */
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HM, 0x40);
    cfg.max_append_sectors = 0;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    HS_VIRTIO_TEST_CHECK(submit_append(8, 1, 0x8400, 0x10400, &ap) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    hs_common_virtio_blk_deinit(&g_dev);
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HM, 0x40);
    cfg.max_append_sectors = 1; cfg.max_open_zones = 1; cfg.max_active_zones = 2;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    HS_VIRTIO_TEST_CHECK(submit_append(0, 1, 0x8400, 0x10400, &ap) ==
            HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(submit_append(8, 1, 0x8400, 0x10400, &ap) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_OPEN_RESOURCE);
    /* async: 完成前后 zone 状态不变 */
    hs_common_virtio_blk_deinit(&g_dev);
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HM, 0x40);
    cfg.max_append_sectors = 2;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_blk_build_hdr(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_ZONE_APPEND, 0, 8);
    hs_blk_publish_next(&g_env.mem, 0, 0x8400, 16 + 512, 0x10400, 9);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[1].z_state == HS_COMMON_VIRTIO_BLK_ZS_EMPTY &&
            g_dev.zones[1].z_wp == 8);
    g_mock.poll_ready = 1; g_mock.poll_result = HS_COMMON_VIRTIO_BLK_BACKEND_OK;
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[1].z_state == HS_COMMON_VIRTIO_BLK_ZS_IOPEN &&
            g_dev.zones[1].z_wp == 9);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 9) == 0);
    uint8_t ab[8]; hs_virtio_test_mem_load_bytes(&g_env.mem, 0x10400, ab, 8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u64(ab, false) == 8);
    hs_common_virtio_blk_deinit(&g_dev);
    /* B10：SWP 随机写触及 zone cap 末尾转 FULL 并释放资源；之后写拒绝 */
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HA, 0x40);
    cfg.max_append_sectors = 2; cfg.max_open_zones = 2; cfg.max_active_zones = 2;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    HS_VIRTIO_TEST_CHECK(submit_out(15, 1, 0x10000) == HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[1].z_state == HS_COMMON_VIRTIO_BLK_ZS_FULL);
    HS_VIRTIO_TEST_CHECK(g_dev.open_zones == 0 && g_dev.active_zones == 0);
    uint32_t calls_before = g_mock.submit_calls;
    HS_VIRTIO_TEST_CHECK(submit_out(15, 1, 0x10000) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == calls_before);
    HS_VIRTIO_TEST_CHECK(submit_out(22, 2, 0x10000) == HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[2].z_state == HS_COMMON_VIRTIO_BLK_ZS_FULL);
    HS_VIRTIO_TEST_CHECK(g_dev.open_zones == 0 && g_dev.active_zones == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    /* 异步同 zone 并发串行化：后续顺序写须待前一条完成并按新 wp 校验 */
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HM, 0x40);
    cfg.max_append_sectors = 2; cfg.max_open_zones = 1; cfg.max_active_zones = 1;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_blk_build_hdr(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 0);
    uint8_t wbuf[512];
    memset(wbuf, 0x5a, sizeof(wbuf));
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x8000 + 16, wbuf, sizeof(wbuf));
    hs_blk_publish_next(&g_env.mem, 0, 0x8000, 16 + 512, 0x10000, 1);
    hs_vt_notify(&g_dev.base, 0);
    uint32_t calls = g_mock.submit_calls;
    HS_VIRTIO_TEST_CHECK(calls == 1);
    hs_blk_build_hdr(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 1);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x8400 + 16, wbuf, sizeof(wbuf));
    hs_blk_publish_next(&g_env.mem, 0, 0x8400, 16 + 512, 0x10400, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == calls);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    g_mock.poll_ready = 1; g_mock.poll_result = HS_COMMON_VIRTIO_BLK_BACKEND_OK;
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == calls + 1);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_wp == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_state == HS_COMMON_VIRTIO_BLK_ZS_IOPEN);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_wp == 2);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_state == HS_COMMON_VIRTIO_BLK_ZS_IOPEN);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 1) == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
