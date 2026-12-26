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
static bool setup_default(void) { return setup_blk(NULL, 2); }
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

static uint32_t build_report(uint64_t sector, uint64_t addr, uint32_t wlen)
{
    hs_blk_build_hdr(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_ZONE_REPORT, 0, sector);
    uint8_t zero[1024]; memset(zero, 0, sizeof(zero));
    if(wlen <= sizeof(zero)) hs_virtio_test_mem_store_bytes(&g_env.mem, addr, zero, wlen);
    return wlen;
}
static bool run(void)
{
    hs_common_virtio_blk_backend_config_t cfg;
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HA, 0x14);
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    /* 6? capacity 0x14=20 sectors zone=8 -> 3 zones(8,8,4) */
    uint32_t wlen = 1 + 64 + 2 * 64;
    build_report(8, 0x10000, wlen);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16, 0x10000, wlen);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == wlen);
    const uint8_t *p = g_env.mem.buf + 0x10000;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u64(p, false) == 2);
    /* desc0 zone1 start8 cap8 z_wp8 type SWP state EMPTY */
    const uint8_t *d0 = p + 64;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u64(d0 + 0, false) == 8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u64(d0 + 8, false) == 8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u64(d0 + 16, false) == 8);
    HS_VIRTIO_TEST_CHECK(d0[24] == HS_COMMON_VIRTIO_BLK_ZT_SWP);
    HS_VIRTIO_TEST_CHECK(d0[25] == HS_COMMON_VIRTIO_BLK_ZS_EMPTY);
    const uint8_t *d1 = p + 128;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u64(d1 + 0, false) == 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u64(d1 + 8, false) == 16);
    HS_VIRTIO_TEST_CHECK(d1[24] == HS_COMMON_VIRTIO_BLK_ZT_SWP);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, wlen) == 0);
    /* sector 在 zone 内 -> 同一 zone 起点 */
    build_report(10, 0x10400, wlen);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16, 0x10400, wlen);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u64(g_env.mem.buf + 0x10400, false) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u64(g_env.mem.buf + 0x10400 + 64 + 8,
            false) == 8);
    /* 越界 sector -> IOERR */
    build_report(20, 0x10800, wlen);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16, 0x10800, wlen);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10800, wlen) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    /* 短缓冲 (<65) -> IOERR */
    build_report(0, 0x10c00, 64);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16, 0x10c00, 64);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10c00, 64) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    /* 尾部未用字节清零：wlen=1+64+3*64 但只有2个zone -> 第3段0 */
    uint32_t wlen3 = 1 + 64 + 3 * 64;
    build_report(0, 0x11000, wlen3);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16, 0x11000, wlen3);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u64(g_env.mem.buf + 0x11000, false) == 3);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x11000, wlen3) == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    /* zoned 未协商 -> UNSUPP */
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HA, 0x20);
    HS_VIRTIO_TEST_CHECK(hs_blk_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest = hs_vt_features({});
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_blk_queues(&g_dev, 1));
    build_report(0, 0x10000, wlen);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16, 0x10000, wlen);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, wlen) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
