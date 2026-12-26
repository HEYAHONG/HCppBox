#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static bool run(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            (1u<<HS_COMMON_VIRTIO_CONSOLE_F_SIZE)|(1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT),
            1, 0x1234, 0x5678);
    hs_console_test_config_port(&g_mock, 0, true, true, false, "ttyS0", 5);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *h = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_NOTIFY_ON_EMPTY));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_CONSOLE_F_SIZE));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_RING_PACKED));
    uint32_t w0 = (1u<<HS_COMMON_VIRTIO_CONSOLE_F_SIZE)|(1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT);
    hs_vt_legacy_guest_features(&g_dev.base, w0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_write(&g_dev.base,
            HS_COMMON_VIRTIO_STATUS_ACKNOWLEDGE | HS_COMMON_VIRTIO_STATUS_DRIVER) == HS_COMMON_VIRTIO_OK);
    uint8_t cfg[2];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, cfg, 2, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(cfg, true) == 0x1234);
    HS_VIRTIO_TEST_CHECK(hs_vt_queue_setup_legacy(&g_dev.base, 1, 4, 0x16, 0x1000, 0x1000) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_queue_setup_legacy(&g_dev.base, 2, 4, 0x12, 0x1000, 0x1000) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_queue_setup_legacy(&g_dev.base, 3, 4, 0x14, 0x1000, 0x1000) != NULL);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_queue_t *q1 = hs_common_virtio_device_queue_get_locked(&g_dev.base, 1);
    hs_common_virtio_queue_t *q2 = hs_common_virtio_device_queue_get_locked(&g_dev.base, 2);
    hs_common_virtio_queue_t *q3 = hs_common_virtio_device_queue_get_locked(&g_dev.base, 3);
    uint64_t q1d=q1->desc_addr,q1a=q1->driver_addr,q1u=q1->device_addr;
    uint64_t q2d=q2->desc_addr,q2a=q2->driver_addr,q2u=q2->device_addr;
    uint64_t q3d=q3->desc_addr,q3a=q3->driver_addr,q3u=q3->device_addr;
    hs_common_virtio_device_unlock(&g_dev.base);
    /* legacy 单描述符控制消息 DEVICE_READY（native 字段） */
    uint8_t msg[8];
    hs_common_virtio_encode_u32(msg, 0x11223344u, true);
    hs_common_virtio_encode_u16(msg + 4, HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, true);
    hs_common_virtio_encode_u16(msg + 6, 1, true);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x30000, msg, 8);
    hs_virtio_test_split_desc(&g_env.mem, q3d, 0, 0x30000, 8, 0, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, q3a + 4, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, q3a + 2, 1);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_device_queue_notify_locked(&g_dev.base, 3);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_dev.driver_device_ready == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, q3u + 2) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, q3u + 8) == 0);
    /* legacy 控制接收单描述符 ADD native */
    memset(hs_virtio_test_mem_buf + 0x31000, 0, 64);
    hs_virtio_test_split_desc(&g_env.mem, q2d, 0, 0x31000, 64,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, q2a + 4, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, q2a + 2, 1);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_device_queue_notify_locked(&g_dev.base, 2);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, q2u + 2) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, q2u + 8) == 8);
    uint8_t rh[8]; hs_virtio_test_mem_load_bytes(&g_env.mem, 0x31000, rh, 8);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(rh, true) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(rh + 4, true) == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(rh + 6, true) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].added == 1);
    /* DRIVER_OK 前（仅 ACK/DRIVER）数据队列可用 && used len 写0 */
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == 0);
    const uint8_t payload[3] = {'x','y','z'};
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x32000, payload, 3);
    hs_virtio_test_split_desc(&g_env.mem, q1d, 0, 0x32000, 3, 0, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, q1a + 4, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, q1a + 2, 1);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_device_queue_notify_locked(&g_dev.base, 1);
    hs_common_virtio_device_unlock_and_flush(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1 && g_mock.tx_accept_total == 3);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_captured_len == 3 && memcmp(g_mock.tx_captured, "xyz", 3) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, q1u + 2) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, q1u + 8) == 0);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
