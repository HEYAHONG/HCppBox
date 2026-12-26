#include "hs_virtio_console_test_common.h"
static hs_common_virtio_console_t g_dev; static hs_vt_env_t g_env;
static hs_console_test_mock_t g_mock; static hs_common_virtio_console_backend_t g_backend;
static bool deliver_ctrl(uint32_t cap, uint32_t expected_len, uint32_t *id,
        uint32_t *event, uint32_t *value, uint8_t *payload, uint32_t *plen)
{
    uint64_t addr = 0x12000;
    memset(hs_virtio_test_mem_buf + addr, 0, 512);
    hs_console_publish(&g_mock, &g_dev, 2, 0, addr, cap, true, 0, 0);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint32_t len = hs_console_ctrl_rx_read(&g_dev, 2, addr, id, event, value,
            payload, 128, false);
    if(expected_len != 0xffffffffu) HS_VIRTIO_TEST_CHECK(len == expected_len);
    if(plen != NULL) *plen = len > 8u ? len - 8u : 0u;
    return true;
}
static bool send_ready(uint32_t value)
{
    return hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, value, false) == 0;
}
static bool run(void)
{
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT, 3, 80, 24);
    hs_console_test_config_port(&g_mock, 1, true, false, false, "p1", 2);
    /* port2 不存在 */
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    /* value=0 失败，不发 ADD */
    HS_VIRTIO_TEST_CHECK(send_ready(0));
    HS_VIRTIO_TEST_CHECK(g_dev.driver_device_ready == 0);
    /* value!=0 成功，按 id 升序入队 ADD(exists) */
    HS_VIRTIO_TEST_CHECK(send_ready(1));
    HS_VIRTIO_TEST_CHECK(g_dev.driver_device_ready == 1);
    uint32_t id, ev, val, plen; uint8_t pay[128];
    HS_VIRTIO_TEST_CHECK(deliver_ctrl(128, 8, &id, &ev, &val, pay, &plen));
    HS_VIRTIO_TEST_CHECK(id == 0 && ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].added == 1 && g_dev.ports[1].added == 0);
    HS_VIRTIO_TEST_CHECK(deliver_ctrl(128, 8, &id, &ev, &val, pay, &plen));
    HS_VIRTIO_TEST_CHECK(id == 1 && ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[1].added == 1);
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 0);
    /* 重复 ready 不重复 ADD */
    uint32_t used_before = hs_console_used_idx(&g_dev, 2);
    HS_VIRTIO_TEST_CHECK(send_ready(1));
    hs_console_publish(&g_mock, &g_dev, 2, 0, 0x12100, 128, true, 0, 0);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 2) == used_before);
    /* 缓冲不足 used0 跳过，事件保留待新缓冲 */
    hs_common_virtio_console_deinit(&g_dev);
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT, 1, 80, 24);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    HS_VIRTIO_TEST_CHECK(send_ready(1));
    /* cap4 < 8 跳过 */
    uint64_t addr = 0x12000;
    hs_console_publish(&g_mock, &g_dev, 2, 0, addr, 4, true, 0, 0);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 2) == 1);
    HS_VIRTIO_TEST_CHECK(hs_console_last_used_len(&g_dev, 2) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 1);
    /* 新缓冲足够正常发送 */
    HS_VIRTIO_TEST_CHECK(deliver_ctrl(128, 8, &id, &ev, &val, pay, &plen));
    HS_VIRTIO_TEST_CHECK(id == 0 && ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
