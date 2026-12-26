#include "hs_virtio_input_test_common.h"
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
static uint8_t status_base(void)
{
    return HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER |
           HS_COMMON_VIRTIO_STATUS_FEATURES_OK | HS_COMMON_VIRTIO_STATUS_DRIVER_OK;
}
static bool init_dev(void)
{
    hs_input_test_prepare(&g_mock, &g_backend, NULL, 0);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {HS_COMMON_VIRTIO_F_SUSPEND}) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 1, 8));
    return true;
}
static bool run(void)
{
    hs_common_virtio_input_event_t ev;
    HS_VIRTIO_TEST_CHECK(init_dev());
    const uint64_t a0 = HS_INPUT_TEST_EVENTQ_ADDR;
    const uint64_t a1 = HS_INPUT_TEST_EVENTQ_ADDR + 128u;
    const uint64_t a2 = HS_INPUT_TEST_EVENTQ_ADDR + 256u;
    const uint64_t a3 = HS_INPUT_TEST_EVENTQ_ADDR + 384u;
    /* queue_notify 预取 held 槽 / status 同步 */
    hs_input_publish(&g_dev, 0, 0, a0, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 1 && hs_input_used_idx(&g_dev, 0) == 0);
    hs_input_store_event(&g_env.mem, HS_INPUT_TEST_STATUSQ_ADDR, 1, 30, 1);
    hs_input_publish(&g_dev, 1, 0, HS_INPUT_TEST_STATUSQ_ADDR, 8, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.status_calls == 1 && g_mock.last_status.value == 1);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 1) == 1);
    /* 活跃 loop pop 补充 held 槽（不 queue_notify）并投递闭合序列 */
    hs_input_publish(&g_dev, 0, 1, a1, 32, true, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 2); /* 活跃 loop pop 补充 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_push(&g_dev, 0, 0, 0));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 1 && g_dev.evt_count == 1);
    hs_input_load_event(&g_env.mem, a0, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 0 && ev.value == 0);
    hs_common_virtio_input_deinit(&g_dev);

    /* 多次 loop 顺序/公平：两序列各2事件，pu 补充4槽按序批量投递 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    hs_input_publish(&g_dev, 0, 0, a0, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 1, a1, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 2, a2, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 3, a3, 32, true, 0, 0);
    hs_common_virtio_input_event_t sa[2] = {{1, 44, 1}, {0, 0, 0}};
    hs_common_virtio_input_event_t sb[2] = {{1, 45, 2}, {0, 0, 0}};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_sequence_push(&g_dev, sa, 2));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_sequence_push(&g_dev, sb, 2));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 4);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0 && g_dev.seq_count == 0);
    hs_input_load_event(&g_env.mem, a0, &ev);
    HS_VIRTIO_TEST_CHECK(ev.code == 44 && ev.value == 1);
    hs_input_load_event(&g_env.mem, a1, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 0 && ev.value == 0);
    hs_input_load_event(&g_env.mem, a2, &ev);
    HS_VIRTIO_TEST_CHECK(ev.code == 45 && ev.value == 2);
    hs_input_load_event(&g_env.mem, a3, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 0 && ev.value == 0);
    /* 第二次 loop 顺序 */
    hs_input_publish(&g_dev, 0, 4, a0, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 5, a1, 32, true, 0, 0);
    sa[0].code = 46; sa[0].value = 3;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_sequence_push(&g_dev, sa, 2));
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == 6 && g_dev.evt_count == 0);
    hs_input_load_event(&g_env.mem, a0, &ev);
    HS_VIRTIO_TEST_CHECK(ev.code == 46 && ev.value == 3);
    hs_input_load_event(&g_env.mem, a1, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 0 && ev.value == 0);
    hs_common_virtio_input_deinit(&g_dev);

    /* suspend_pending loop 仅 drain/complete，不 pop/投递；恢复后投递缓存事件 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    const uint64_t a4 = HS_INPUT_TEST_EVENTQ_ADDR + 512u;
    const uint64_t a5 = HS_INPUT_TEST_EVENTQ_ADDR + 640u;
    uint8_t sentinel[32]; memset(sentinel, 0xa7, sizeof(sentinel));
    hs_virtio_test_mem_store_bytes(&g_env.mem, a4, sentinel, 32);
    hs_virtio_test_mem_store_bytes(&g_env.mem, a5, sentinel, 32);
    hs_input_publish(&g_dev, 0, 0, a4, 32, true, 0, 0);
    hs_input_publish(&g_dev, 0, 1, a5, 32, true, 0, 0);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 2);
    hs_common_virtio_input_event_t sc[2] = {{1, 47, 4}, {0, 0, 0}};
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_sequence_push(&g_dev, sc, 2));
    HS_VIRTIO_TEST_CHECK(g_dev.ops.suspend_ready(&g_dev, &g_dev.base, true) ==
            HS_COMMON_VIRTIO_SUSPEND_PENDING);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base() | HS_COMMON_VIRTIO_STATUS_SUSPEND) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&g_dev.base));
    uint32_t used0 = hs_input_used_idx(&g_dev, 0);
    /* 挂起期间发布新槽（不 notify）压入 avail；loop drain 不 pop */
    hs_input_publish(&g_dev, 0, 2, a0, 32, true, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == used0 + 2u);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 0) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.seq_count == 2); /* 序列保留待恢复 */
    HS_VIRTIO_TEST_CHECK(g_mock.active_false_count == 1);
    uint8_t got[32]; hs_virtio_test_mem_load_bytes(&g_env.mem, a4, got, 32);
    HS_VIRTIO_TEST_CHECK(memcmp(got, sentinel, 32) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&g_dev.base));
    /* 挂起期间再发布一个槽供恢复后投递2事件序列 */
    hs_input_publish(&g_dev, 0, 3, a1, 32, true, 0, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            status_base()) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK); /* resume clear */
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK); /* active deliver */
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&g_dev.base));
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 0) == used0 + 4u);
    HS_VIRTIO_TEST_CHECK(g_dev.evt_count == 0 && g_dev.seq_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.active_true_count == 2 && g_mock.last_active);
    hs_input_load_event(&g_env.mem, a0, &ev);
    HS_VIRTIO_TEST_CHECK(ev.code == 47 && ev.value == 4);
    hs_input_load_event(&g_env.mem, a1, &ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 0 && ev.value == 0);
    hs_common_virtio_input_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
