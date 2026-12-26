#include "hs_virtio_fs_test_common.h"

static hs_common_virtio_fs_t g_dev;
static hs_vt_env_t g_env;
static hs_fs_test_mock_t g_mock;
static hs_common_virtio_fs_backend_t g_backend;

static bool setup_default(void)
{
    if(hs_fs_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, NULL) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_fs_negotiate_split_all(&g_dev.base) != HS_COMMON_VIRTIO_OK) return false;
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(setup_default());
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 16) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 16) != NULL);
    hs_fs_send_init(&g_dev, &g_env, 2, 0);
    uint8_t payload[16]; memset(payload, 0x33, sizeof(payload));
    hs_fs_test_push_notify(&g_mock, HS_COMMON_VIRTIO_FS_NOTIFY_LOCK, payload, 16);
    /* 无合法缓冲时绝不调用 notify_poll */
    hs_common_virtio_fs_notify_pending(&g_dev);
    hs_vt_loop(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_poll_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_count == 1);
    /* 短缓冲也不 poll，仅释放 */
    hs_fs_publish_next(&g_env.mem, 1, 0, 0, 0x10000, 32);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_poll_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 0) == 0);
    /* 补合法缓冲后先 peek 再 poll 投递 */
    hs_fs_publish_next(&g_env.mem, 1, 0, 0, 0x10400, 64);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_poll_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_ack_calls == 1 && g_mock.notify_last_ack == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 1) == 32);
    /* queue_reset(notification) 不丢后端待发消息 */
    hs_fs_test_push_notify(&g_mock, 7, payload, 16);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_count == 1);
    hs_fs_test_reset_pub(1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 16) != NULL);
    hs_fs_publish_next(&g_env.mem, 1, 0, 0, 0x10800, 64);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_count == 0);
    /* reset 终止会话并清空旧会话待发通知（不跨 reset 投递） */
    hs_fs_test_push_notify(&g_mock, 7, payload, 16);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_count == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.flags.session_valid == 0);
    HS_VIRTIO_TEST_CHECK(hs_fs_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_fs_test_reset_pub(1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 16) != NULL);
    hs_fs_publish_next(&g_env.mem, 1, 0, 0, 0x10c00, 64);
    uint32_t polls_before_reset_attempt = g_mock.notify_poll_calls;
    hs_vt_notify(&g_dev.base, 1);
    /* reset 后会话未建立，通知不投递 */
    HS_VIRTIO_TEST_CHECK(g_mock.notify_poll_calls == polls_before_reset_attempt);
    hs_common_virtio_fs_deinit(&g_dev);
    /* 未协商通知不投递 */
    hs_common_virtio_fs_backend_config_t cfg;
    hs_fs_default_config(&cfg, 1, true, 64);
    HS_VIRTIO_TEST_CHECK(hs_fs_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, &cfg) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_features_t guest = hs_vt_features({});
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_modern(&g_dev.base, &guest) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 16) != NULL);
    /* q1 现在是 request 角色 */
    hs_fs_send_init(&g_dev, &g_env, 1, 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) ==
            HS_COMMON_VIRTIO_FS_ROLE_REQUEST);
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
