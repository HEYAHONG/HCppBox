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
    build_zoned_cfg(&cfg, HS_COMMON_VIRTIO_BLK_Z_HM, 0x20);
    cfg.max_append_sectors = 0;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    /* 写入 zone0 sectors0..3 -> wp4 */
    for(uint32_t s = 0; s < 4; s++)
        HS_VIRTIO_TEST_CHECK(submit_out(s, 1, 0x10000) == HS_COMMON_VIRTIO_BLK_S_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.zones[0].z_wp == 4);
    /* T_IN sector2 长度4: 已写[2,4) 范围，未写[4,6) 清零 */
    g_mock.auto_rw = 1; g_mock.data_fill = 0x60;
    hs_blk_build_hdr(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_IN, 0, 2);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16, 0x10400, 4 * 512 + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.read_plan_count == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.read_plan_index == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.read_range_sector == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.read_range_len == 2 * 512);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.read_range_offset == 0);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 4 * 512 + 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 4) == 4 * 512 + 1);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10400] == 0x60 &&
            g_env.mem.buf[0x10400 + 1023] == 0x5f);
    for(uint32_t i = 1024; i < 2048; i++)
        HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10400 + i] == 0);
    /* T_IN 完全未写 sector5 len1 -> plan0 全0 不调用后端 */
    uint32_t calls = g_mock.submit_calls;
    hs_blk_build_hdr(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_IN, 0, 5);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8400, 16, 0x11400, 512 + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == calls);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x11400, 513) == 0);
    for(uint32_t i = 0; i < 512; i++)
        HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x11400 + i] == 0);
    /* 跨顺序 zone T_IN -> INVALID_CMD */
    hs_blk_build_hdr(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_BLK_T_IN, 0, 7);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8800, 16, 0x11c00, 2 * 512 + 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x11c00, 2 * 512 + 1) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    /* T_IN OFFLINE zone -> INVALID_CMD */
    hs_common_virtio_device_lock(&g_dev.base);
    g_dev.zones[1].z_state = HS_COMMON_VIRTIO_BLK_ZS_OFFLINE;
    hs_common_virtio_device_unlock(&g_dev.base);
    hs_blk_build_hdr(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_BLK_T_IN, 0, 8);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8c00, 16, 0x12400, 512 + 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x12400, 513) ==
            HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD);
    hs_common_virtio_device_lock(&g_dev.base);
    g_dev.zones[1].z_state = HS_COMMON_VIRTIO_BLK_ZS_EMPTY;
    hs_common_virtio_device_unlock(&g_dev.base);
    /* 每范围新 token：异步完成旧范围/停滞后新请求 token 隔离 */
    g_mock.auto_rw = 0;
    g_mock.submit_mode = 1; g_mock.pending_token_valid = 0;
    hs_blk_build_hdr(&g_env.mem, 0x9000, HS_COMMON_VIRTIO_BLK_T_IN, 0, 2);
    hs_blk_publish_next(&g_env.mem, 0, 0x9000, 16, 0x13000, 512 + 1);
    hs_vt_notify(&g_dev.base, 0);
    uint64_t tok1 = g_mock.pending_token;
    void *ctx1 = g_mock.pending_ctx;
    HS_VIRTIO_TEST_CHECK(tok1 != 0);
    g_mock.poll_ready = 1; g_mock.poll_result = HS_COMMON_VIRTIO_BLK_BACKEND_OK;
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_dev.req_slots[0][0].state == VIRTIO_BLK_SLOT_IDLE);
    g_mock.poll_ready = 0; g_mock.pending_token_valid = 0;
    hs_blk_build_hdr(&g_env.mem, 0x9400, HS_COMMON_VIRTIO_BLK_T_IN, 0, 3);
    hs_blk_publish_next(&g_env.mem, 0, 0x9400, 16, 0x13400, 512 + 1);
    hs_vt_notify(&g_dev.base, 0);
    uint64_t tok2 = g_mock.pending_token;
    HS_VIRTIO_TEST_CHECK(tok2 != tok1);
    uint32_t used = hs_vt_q_used_idx(&g_env.mem, 0);
    hs_common_virtio_blk_req_complete(&g_dev, tok1, ctx1,
            HS_COMMON_VIRTIO_BLK_BACKEND_OK, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == used);
    g_mock.poll_ready = 1;
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == used + 1);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
