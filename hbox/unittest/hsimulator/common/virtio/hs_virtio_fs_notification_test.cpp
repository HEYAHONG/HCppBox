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
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_queue_role_locked(&g_dev.base, 1) ==
            HS_COMMON_VIRTIO_FS_ROLE_NOTIFICATION);
    /* 合法通知消息 16+16=32 */
    uint8_t payload[16];
    for(uint32_t i = 0; i < 16; i++) payload[i] = (uint8_t)(0xa0 + i);
    hs_fs_test_push_notify(&g_mock, HS_COMMON_VIRTIO_FS_NOTIFY_LOCK, payload, 16);
    hs_fs_publish_next(&g_env.mem, 1, 0, 0, 0x10000, 64);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_poll_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_ack_calls == 1 && g_mock.notify_last_ack == 1);
    uint32_t len; int32_t err; uint64_t unique;
    hs_fs_parse_out(&g_env.mem, 0x10000, 0, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 32);
    HS_VIRTIO_TEST_CHECK(err == (int32_t)HS_COMMON_VIRTIO_FS_NOTIFY_LOCK);
    HS_VIRTIO_TEST_CHECK(unique == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(g_env.mem.buf + 0x10000 + 16, payload, 16) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 0) == 32);
    /* 无消息：不 pop 缓冲，poll 返回 false */
    hs_fs_publish_next(&g_env.mem, 1, 0, 0, 0x10400, 64);
    uint32_t used = hs_vt_q_used_idx(&g_env.mem, 1);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == used);
    /* 消费遗留合法缓冲（补发一条消息），避免影响短缓冲断言 */
    hs_fs_test_push_notify(&g_mock, 7, payload, 16);
    hs_vt_notify(&g_dev.base, 1);
    used = hs_vt_q_used_idx(&g_env.mem, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_count == 0);
    /* 短缓冲 (<notify_buf_size) 不调用 poll，消费 used0 */
    uint32_t polls = g_mock.notify_poll_calls;
    hs_fs_test_push_notify(&g_mock, 7, payload, 16);
    hs_fs_publish_next(&g_env.mem, 1, 0, 0, 0x10800, 32);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_poll_calls == polls);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_count == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, used) == 0);
    /* 超长 payload -> ack false 不写 */
    hs_fs_test_clear_notify(&g_mock);
    uint8_t big[100];
    memset(big, 0x5a, sizeof(big));
    hs_fs_test_push_notify(&g_mock, 7, big, 100);
    hs_fs_publish_next(&g_env.mem, 1, 0, 0, 0x10c00, 64);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.notify_last_ack == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, used + 1) == 0);
    /* 大端会话通知头编码 */
    hs_common_virtio_device_reset(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_fs_negotiate_split_all(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    hs_fs_test_reset_pub_all();
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 16) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 2, 16) != NULL);
    /* reset 清空旧会话；新 INIT 大端 */
    hs_fs_send_init(&g_dev, &g_env, 2, 1);
    hs_fs_test_push_notify(&g_mock, 7, payload, 16);
    hs_fs_publish_next(&g_env.mem, 1, 0, 0, 0x11000, 64);
    hs_vt_notify(&g_dev.base, 1);
    hs_fs_parse_out(&g_env.mem, 0x11000, 1, &len, &err, &unique);
    HS_VIRTIO_TEST_CHECK(len == 32 && err == 7 && unique == 0);
    hs_common_virtio_fs_deinit(&g_dev);
    return true;
}
int main(void) { return run() ? 0 : 1; }
