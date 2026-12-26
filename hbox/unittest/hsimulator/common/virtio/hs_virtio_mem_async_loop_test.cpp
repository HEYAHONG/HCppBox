#include "hs_virtio_mem_test_common.h"

static hs_common_virtio_mem_t g_dev;
static hs_vt_env_t g_env;
static hs_mem_test_mock_t g_mock;
static hs_common_virtio_mem_backend_t g_backend;

static bool setup_ready(void)
{
    if(hs_mem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_mem_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_vt_q_setup_split(&g_dev.base, 0, 32) == NULL) return false;
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_ready());
    g_mock.set_result = HS_COMMON_VIRTIO_MEM_BACKEND_PENDING;
    hs_mem_req_store(&g_env.mem, 0x8000, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x100000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 0, 0x8000, 24, 0x9000, 10);
    uint32_t writes = g_env.mem.write_calls;
    hs_vt_notify(&g_dev.base, 0);
    /* queue_notify 只置 pending，不 pop/不写 guest */
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.queue_pending == 1);
    HS_VIRTIO_TEST_CHECK(g_env.mem.write_calls == writes);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.pending_token != 0);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 40) == 0);
    /* 非法/重复 token 忽略 */
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_mem_req_complete_locked(&g_dev, g_mock.pending_token,
            g_mock.pending_ctx, HS_COMMON_VIRTIO_MEM_BACKEND_BUSY);
    hs_common_virtio_mem_req_complete_locked(&g_dev, g_mock.pending_token,
            g_mock.pending_ctx, HS_COMMON_VIRTIO_MEM_BACKEND_ERROR);
    hs_common_virtio_mem_req_complete_locked(&g_dev, g_mock.pending_token ^ 1u,
            g_mock.pending_ctx, HS_COMMON_VIRTIO_MEM_BACKEND_ACK);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0x9000) == HS_COMMON_VIRTIO_MEM_RESP_BUSY);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 10);
    /* 活跃 loop 背压继续同步多条 FIFO */
    g_mock.set_result = HS_COMMON_VIRTIO_MEM_BACKEND_ACK;
    for(uint32_t i = 1; i < 4; i++)
    {
        uint64_t off = 0x8000u + i * 0x400u;
        uint64_t in = 0x9000u + i * 0x400u;
        hs_mem_req_store(&g_env.mem, off, HS_COMMON_VIRTIO_MEM_REQ_STATE, 0x100000, 1);
        hs_mem_publish_req(&g_env.mem, 0, i, off, 24, in, 10);
    }
    g_dev.flags.queue_pending = 1;
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 4);
    /* drain 阶段不 pop 新链、不应用挂起配置；在途 PENDING 仅记录不提交可见配置 */
    g_mock.set_result = HS_COMMON_VIRTIO_MEM_BACKEND_PENDING;
    g_mock.poll_ready = 0; g_mock.pending = 0;
    hs_mem_req_store(&g_env.mem, 0xa000, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x100000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 4, 0xa000, 24, 0xb000, 10);
    g_dev.flags.queue_pending = 1;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 4);
    HS_VIRTIO_TEST_CHECK(g_dev.active_ctx.state == 1);
    g_mock.pending_complete_result = HS_COMMON_VIRTIO_MEM_BACKEND_ACK;
    g_mock.poll_ready = 1;
    g_dev.base.flags.suspend_pending = 1;
    g_dev.pending_requested = 0x2000;
    g_dev.flags.pending_requested_valid = 1;
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 4);
    HS_VIRTIO_TEST_CHECK(g_dev.active_ctx.state == 1 && g_dev.active_ctx.done == 1);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 40) == 0);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 48) == 0x2000);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen);
    g_dev.base.flags.suspend_pending = 0;
    g_mock.poll_ready = 0;
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 5);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0xb000) == HS_COMMON_VIRTIO_MEM_RESP_ACK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 4) == 10);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 40) == 0x1000);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.pending_requested_valid == 0);
    /* B8：非法完成结果（含 PENDING/越界）映射 ERROR，不得永久卡 WAIT */
    g_mock.set_result = HS_COMMON_VIRTIO_MEM_BACKEND_PENDING;
    g_mock.poll_ready = 0; g_mock.pending = 0;
    hs_mem_req_store(&g_env.mem, 0xc000, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x101000, 1);
    hs_mem_publish_req(&g_env.mem, 0, 5, 0xc000, 24, 0xd000, 10);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 5);
    uint64_t bad_tok = g_mock.pending_token;
    void *bad_ctx = g_mock.pending_ctx;
    HS_VIRTIO_TEST_CHECK(bad_tok != 0);
    hs_common_virtio_mem_req_complete(&g_dev, bad_tok, bad_ctx,
            (hs_common_virtio_mem_backend_result_t)9);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 6);
    HS_VIRTIO_TEST_CHECK(hs_mem_resp_type(&g_env.mem, 0xd000) ==
            HS_COMMON_VIRTIO_MEM_RESP_ERROR);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 5) == 10);
    HS_VIRTIO_TEST_CHECK(g_dev.active_ctx.state == 0);
    HS_VIRTIO_TEST_CHECK(hs_mem_cfg_u64(&g_dev, 40) == 0x1000);
    hs_common_virtio_mem_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
