#include "hs_virtio_input_test_common.h"
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
static bool init_dev(void)
{
    hs_input_test_prepare(&g_mock, &g_backend, NULL, 0);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 1, 8));
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev());
    const uint64_t sbase = HS_INPUT_TEST_STATUSQ_ADDR;
    /* 无合法>=8可读链不调用后端 status：短链/空链/多段短链 */
    hs_input_store_event(&g_env.mem, sbase, 1, 30, 1);
    hs_input_publish(&g_dev, 1, 0, sbase, 7, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.status_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 1) == 0);
    hs_input_publish(&g_dev, 1, 1, sbase, 0, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.status_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 1) == 2);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 1) == 0);
    /* 多段链总长6<8 忽略 used0 */
    uint64_t dbase = hs_vt_q_base(1, 0);
    hs_vt_split_desc(&g_env.mem, dbase, 2, sbase, 3, HS_COMMON_VIRTIO_DESC_F_NEXT, 3);
    hs_vt_split_desc(&g_env.mem, dbase, 3, sbase + 3, 3, 0, 0);
    hs_vt_split_publish(&g_env.mem, hs_vt_q_base(1, 1), hs_vt_q_base(1, 2), 2, 2, 3);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.status_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 1) == 3);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 1) == 0);
    /* 多段链跨描述符前8字节读取（4+4）后调用 status 一次 */
    hs_input_store_event(&g_env.mem, sbase + 64u, 0x00aau, 0x00bbu, 0x12345678u);
    hs_vt_split_desc(&g_env.mem, dbase, 4, sbase + 64u, 4, HS_COMMON_VIRTIO_DESC_F_NEXT, 5);
    hs_vt_split_desc(&g_env.mem, dbase, 5, sbase + 68u, 4, 0, 0);
    hs_vt_split_publish(&g_env.mem, hs_vt_q_base(1, 1), hs_vt_q_base(1, 2), 3, 4, 4);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.status_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_status.type == 0x00aau &&
            g_mock.last_status.code == 0x00bbu &&
            g_mock.last_status.value == 0x12345678u);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 1) == 4);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 1) == 0);
    /* 状态反馈非消费性 poll：无新 buffer 时 loop/重复 notify 不再回调 */
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.status_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 1) == 4);
    /* eventq 操作不触发 status 回调/null 后端 poll 无关 */
    uint32_t active_before = g_mock.active_calls;
    hs_input_publish(&g_dev, 0, 0, HS_INPUT_TEST_EVENTQ_ADDR, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.active_calls == active_before);
    HS_VIRTIO_TEST_CHECK(g_mock.status_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.status_calls == 1);
    /* 再投递有效状态事件仍只回调一次/事件顺序保持 */
    hs_input_store_event(&g_env.mem, sbase + 128u, 1, 31, 2);
    hs_input_publish(&g_dev, 1, 6, sbase + 128u, 8, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.status_calls == 2 && g_mock.last_status.code == 31 &&
            g_mock.last_status.value == 2);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 1) == 5);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 1) == 0);
    hs_common_virtio_input_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
