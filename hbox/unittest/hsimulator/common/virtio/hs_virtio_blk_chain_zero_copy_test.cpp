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
static void build_cmd(hs_virtio_test_mem_t *m, uint64_t addr, uint32_t type,
        uint32_t flags, uint64_t sector)
{
    hs_blk_build_hdr(m, addr, type, flags, sector);
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_default());
    /* 多段链 OUT 跨段读取 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    build_cmd(&g_env.mem, 0xa000, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 4);
    for(uint32_t i = 0; i < 1024; i++) g_env.mem.buf[0xa000 + 16 + i] = (uint8_t)(0x50 + (i & 0x3f));
    uint64_t desc = hs_vt_q_base(0, 0);
    uint32_t ring = hs_blk_test_slot_seq[0] % 16u;
    uint32_t d = ring * 2u;
    hs_blk_test_slot_seq[0]++; hs_blk_test_avail_idx[0]++;
    hs_vt_split_desc(&g_env.mem, desc, d, 0xa000, 16, HS_COMMON_VIRTIO_DESC_F_NEXT, d + 1);
    hs_vt_split_desc(&g_env.mem, desc, d + 1, 0xa000 + 16, 400, HS_COMMON_VIRTIO_DESC_F_NEXT, d + 2);
    hs_vt_split_desc(&g_env.mem, desc, d + 2, 0xa000 + 16 + 400, 624, HS_COMMON_VIRTIO_DESC_F_NEXT, d + 3);
    hs_vt_split_desc(&g_env.mem, desc, d + 3, 0x10000, 1, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, ring, (uint16_t)d, hs_blk_test_avail_idx[0]);
    hs_vt_notify(&g_dev.base, 0);
    uint64_t token = g_mock.pending_token;
    void *ctx = g_mock.pending_ctx;
    uint8_t buf[1024];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_req_read(&g_dev, token, 16, buf, 1024));
    HS_VIRTIO_TEST_CHECK(buf[0] == 0x50 && buf[399] == (uint8_t)(0x50 + (399 & 0x3f)));
    HS_VIRTIO_TEST_CHECK(buf[400] == (uint8_t)(0x50 + (400 & 0x3f)));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_blk_req_read(&g_dev, token, 16 + 1000, buf, 25));
    uint8_t zero_byte[1] = {0};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_req_write(&g_dev, token, 0, zero_byte, 1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_blk_req_write(&g_dev, token, 1, zero_byte, 1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_blk_req_segment(&g_dev, token, 0, NULL));
    hs_common_virtio_blk_req_complete_locked(&g_dev, token, ctx,
            HS_COMMON_VIRTIO_BLK_BACKEND_OK, 0);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    /* segment helper 跨描述符 + 越界 */
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    uint64_t secs[2] = { 7, 9 }; uint32_t nums[2] = { 2, 1 }; uint32_t flags[2] = {0,0};
    hs_blk_build_segments(&g_env.mem, 0xb000, HS_COMMON_VIRTIO_BLK_T_DISCARD, 2, secs, nums, flags);
    hs_blk_publish_next(&g_env.mem, 0, 0xb000, 16 + 32, 0x10400, 1);
    hs_vt_notify(&g_dev.base, 0);
    uint64_t t2 = g_mock.pending_token;
    void *c2 = g_mock.pending_ctx;
    hs_common_virtio_blk_discard_write_zeroes_t seg;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_req_segment(&g_dev, t2, 0, &seg));
    HS_VIRTIO_TEST_CHECK(seg.sector == 7 && seg.num_sectors == 2 && seg.flags.unmap == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_req_segment(&g_dev, t2, 1, &seg));
    HS_VIRTIO_TEST_CHECK(seg.sector == 9 && seg.num_sectors == 1);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_blk_req_segment(&g_dev, t2, 2, &seg));
    hs_common_virtio_blk_req_complete(&g_dev, t2, c2,
            HS_COMMON_VIRTIO_BLK_BACKEND_OK, 0);
    hs_vt_loop(&g_dev.base);
    /* stale/旧范围 token 按值校验 */
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_blk_req_read(&g_dev, t2, 0, buf, 4));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_blk_req_write(&g_dev, t2, 0, buf, 1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_blk_req_segment(&g_dev, t2, 0, &seg));
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
