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

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_default());
    /* T_OUT 单段，backend 读取 dataout */
    g_mock.auto_rw = 1;
    hs_blk_build_hdr(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 10);
    for(uint32_t i = 0; i < 1024; i++) g_env.mem.buf[0x8000 + 16 + i] = (uint8_t)(i + 1);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16 + 1024, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.type == HS_COMMON_VIRTIO_BLK_T_OUT);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.sector == 10);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.data_len == 1024);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.stable == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.capture_len == 1024);
    HS_VIRTIO_TEST_CHECK(g_mock.capture[0] == 1 && g_mock.capture[1023] == 0);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 1);
    /* T_IN 单段，backend 写 data，未写区域由设备保持 */
    g_mock.data_fill = 0x20;
    hs_blk_build_hdr(&g_env.mem, 0x8400, HS_COMMON_VIRTIO_BLK_T_IN, 0, 20);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8400, 16, 0x10400, 512 + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.type == HS_COMMON_VIRTIO_BLK_T_IN);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.read_plan_count == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.read_range_sector == 20);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.read_range_len == 512);
    HS_VIRTIO_TEST_CHECK(g_mock.last_view.read_range_offset == 0);
    HS_VIRTIO_TEST_CHECK(g_env.mem.buf[0x10400] == 0x20 && g_env.mem.buf[0x10400 + 511] == 0x1F);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10400, 513) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 1) == 513);
    /* 0 长度读写合法不调用后端 */
    uint32_t calls = g_mock.submit_calls;
    hs_blk_build_hdr(&g_env.mem, 0x8800, HS_COMMON_VIRTIO_BLK_T_IN, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8800, 16, 0x10800, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10800, 1) == 0);
    hs_blk_build_hdr(&g_env.mem, 0x8c00, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8c00, 16, 0x10c00, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10c00, 1) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == calls);
    /* 越界 IOERR */
    hs_blk_build_hdr(&g_env.mem, 0x9000, HS_COMMON_VIRTIO_BLK_T_IN, 0, 0x100);
    hs_blk_submit(&g_dev, &g_env, 0, 0x9000, 16, 0x11000, 512 + 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x11000, 513) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == calls);
    hs_blk_build_hdr(&g_env.mem, 0x9400, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 0xff);
    hs_blk_submit(&g_dev, &g_env, 0, 0x9400, 16 + 1024, 0x11400, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x11400, 1) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    /* 多段链 OUT：跨描述符 */
    uint64_t desc = hs_vt_q_base(0, 0);
    uint32_t ring = hs_blk_test_slot_seq[0] % 16u;
    uint32_t d = ring * 2u;
    hs_blk_test_slot_seq[0]++; hs_blk_test_avail_idx[0]++;
    hs_blk_build_hdr(&g_env.mem, 0xa000, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 30);
    for(uint32_t i = 0; i < 1024; i++) g_env.mem.buf[0xa000 + 16 + i] = (uint8_t)(0x40 + (i & 0x3f));
    hs_vt_split_desc(&g_env.mem, desc, d, 0xa000, 16, HS_COMMON_VIRTIO_DESC_F_NEXT, d + 1);
    hs_vt_split_desc(&g_env.mem, desc, d + 1, 0xa000 + 16, 512, HS_COMMON_VIRTIO_DESC_F_NEXT, d + 2);
    hs_vt_split_desc(&g_env.mem, desc, d + 2, 0xa000 + 16 + 512, 512, HS_COMMON_VIRTIO_DESC_F_NEXT, d + 3);
    hs_vt_split_desc(&g_env.mem, desc, d + 3, 0x11800, 1, HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, ring, (uint16_t)d, hs_blk_test_avail_idx[0]);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.capture[0] == 0x40 && g_mock.capture[511] == 0x7f);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 5) == 1);
    hs_common_virtio_blk_deinit(&g_dev);
    /* RO 写拒绝且不调用后端 */
    hs_common_virtio_blk_backend_config_t cfg;
    hs_blk_default_config(&cfg); cfg.read_only = 1;
    HS_VIRTIO_TEST_CHECK(setup_blk(&cfg, 1));
    calls = g_mock.submit_calls;
    hs_blk_build_hdr(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_BLK_T_OUT, 0, 0);
    hs_blk_submit(&g_dev, &g_env, 0, 0x8000, 16 + 512, 0x10000, 1);
    HS_VIRTIO_TEST_CHECK(hs_blk_last_status(&g_env.mem, 0x10000, 1) ==
            HS_COMMON_VIRTIO_BLK_S_IOERR);
    HS_VIRTIO_TEST_CHECK(g_mock.submit_calls == calls);
    hs_common_virtio_blk_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
