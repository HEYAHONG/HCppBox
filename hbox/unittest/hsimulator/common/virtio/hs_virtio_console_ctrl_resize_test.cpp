#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static bool recv_discard(void)
{
    uint32_t id, ev, val, plen; uint8_t pay[128];
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) > 0);
    return true;
}
static bool run(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            (1u<<HS_COMMON_VIRTIO_CONSOLE_F_SIZE)|(1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT),
            2, 80, 24);
    hs_console_test_config_port(&g_mock, 0, true, true, false, "ttyS0", 5);
    hs_console_test_config_port(&g_mock, 1, true, true, false, "vport1", 6);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {
            HS_COMMON_VIRTIO_CONSOLE_F_SIZE, HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(recv_discard());
    HS_VIRTIO_TEST_CHECK(recv_discard());
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_PORT_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(recv_discard());
    HS_VIRTIO_TEST_CHECK(recv_discard());
    /* port0 resize 改变配置+generation+IRQ+控制消息 payload */
    uint32_t gen = hs_common_virtio_device_config_generation_get(&g_dev.base);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 3u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_resize_event(&g_dev, 0, 100, 50));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    HS_VIRTIO_TEST_CHECK(g_dev.cols == 100 && g_dev.rows == 50);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&g_dev.base) & 2u) != 0);
    uint32_t id, ev, val, plen; uint8_t pay[128];
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 12);
    HS_VIRTIO_TEST_CHECK(id == 0 && ev == HS_COMMON_VIRTIO_CONSOLE_RESIZE && val == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(pay, false) == 100);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(pay + 2, false) == 50);
    /* 无变化不 bump */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_resize_event(&g_dev, 0, 100, 50));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 1u);
    /* 多次 resize 合并保留最新 */
    uint32_t used_before = hs_console_used_idx(&g_dev, 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_resize_event(&g_dev, 0, 120, 60));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_resize_event(&g_dev, 0, 130, 70));
    HS_VIRTIO_TEST_CHECK(g_dev.cols == 130 && g_dev.rows == 70);
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_recv(&g_dev, 128, &id, &ev, &val, pay, &plen, false) == 12);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(pay, false) == 130);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(pay + 2, false) == 70);
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 2) == used_before + 1u);
    /* 非 console 端口 resize 不改配置 */
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_resize_event(&g_dev, 1, 33, 44));
    HS_VIRTIO_TEST_CHECK(g_dev.cols == 130 && g_dev.rows == 70);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].cols == 33 && g_dev.ports[1].rows == 44);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen + 3u);
    hs_common_virtio_console_deinit(&g_dev);
    /* 未提供 F_SIZE：cols/rows 读0且 resize 不改变配置/不通知 */
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT, 1, 80, 24);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    uint32_t ng = hs_common_virtio_device_config_generation_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_resize_event(&g_dev, 0, 200, 100));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == ng);
    uint8_t b[2];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 0, b, 2, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(b, false) == 0);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
