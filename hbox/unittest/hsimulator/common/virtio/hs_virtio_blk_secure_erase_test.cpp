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

static void build_se(hs_virtio_test_mem_t *m, uint64_t addr, uint32_t n,
        const uint64_t *secs, const uint32_t *nums, const uint32_t *flags)
{
    hs_blk_build_segments(m, addr, HS_COMMON_VIRTIO_BLK_T_SECURE_ERASE, n,
            secs, nums, flags);
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_default());
    uint64_t secs[2] = { 8, 20 }; uint32_t nums[2] = { 4, 1 }; uint32_t f0[2] = {0,0};
    build_se(&g_env.mem, 0x8000, 2, secs, nums, f0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16 + 32, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.type == HS_COMMON_VIRTIO_BLK_T_SECURE_ERASE);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.segment_count == 2);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, 1) == 0);
    uint32_t f1[1] = { 1 };
    build_se(&g_env.mem, 0x8400, 1, secs, nums, f1);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8400, 16 + 16, 0x10400, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    uint32_t big[1] = { 9 };
    build_se(&g_env.mem, 0x8800, 1, secs, big, f0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8800, 16 + 16, 0x10800, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10800, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    uint64_t s3[3] = {1,2,3}; uint32_t n1[3] = {1,1,1}; uint32_t fz[3]={0,0,0};
    build_se(&g_env.mem, 0x8c00, 3, s3, n1, fz);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8c00, 16 + 48, 0x10c00, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10c00, 1) ==
            HS_COMMON_VIRTIO_BLK_S_UNSUPP);
    uint64_t bad[1] = { 0x100 };
    build_se(&g_env.mem, 0x9000, 1, bad, n1, f0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x9000, 16 + 16, 0x11000, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x11000, 1) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    hs_common_virtio_blk_deinit(&g_dev);
    /* RO 拒绝 */
    hs_common_virtio_blk_backend_config_t cfg;
    hs_blk_default_config(&cfg); cfg.read_only = 1;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    build_se(&g_env.mem, 0x8000, 1, secs, nums, f0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16 + 16, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, 1) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 0);
    hs_common_virtio_blk_deinit(&g_dev);
    /* zoned HA 下 SE 对齐/最后小 zone/状态复位 */
    hs_blk_default_config(&cfg);
    cfg.zoned_model = HS_COMMON_VIRTIO_BLK_Z_HA;
    cfg.zone_sectors = 8; cfg.write_granularity = 512;
    cfg.capacity_sectors = 0x20; cfg.max_append_sectors = 0;
    cfg.supports_discard = 0; cfg.supports_secure_erase = 1;
    cfg.max_secure_erase_sectors = 8; cfg.max_secure_erase_seg = 2;
    cfg.secure_erase_sector_alignment = 8;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    /* OPEN zone0 -> EOPEN 占资源 */
    hs_blk_build_hdr(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_state == HS_COMMON_VIRTIO_BLK_ZS_EOPEN);
    HS_VIRTIO_TEST_CHECK(g_dev.open_zones == 1 && g_dev.active_zones == 1);
    uint64_t se_sec[1] = { 0 }; uint32_t se_num[1] = { 8 }; uint32_t se_f[1] = {0};
    build_se(&g_env.mem, 0x8400, 1, se_sec, se_num, se_f);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8400, 16 + 16, 0x10400, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_state == HS_COMMON_VIRTIO_BLK_ZS_EMPTY);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_wp == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.open_zones == 0 && g_dev.active_zones == 0);
    /* 非 zone 对齐 -> ZONE_INVALID_CMD */
    uint64_t un[1] = { 4 };
    build_se(&g_env.mem, 0x8800, 1, un, se_num, se_f);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8800, 16 + 16, 0x10800, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10800, 1) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    /* 最后小 zone 拒绝（capacity 0x1c: 最后 zone cap4） */
    hs_common_virtio_blk_deinit(&g_dev);
    cfg.capacity_sectors = 0x1c;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    uint64_t lastsec[1] = { 24 }; uint32_t lastnum[1] = { 8 };
    build_se(&g_env.mem, 0x8c00, 1, lastsec, lastnum, se_f);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8c00, 16 + 16, 0x10c00, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10c00, 1) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
