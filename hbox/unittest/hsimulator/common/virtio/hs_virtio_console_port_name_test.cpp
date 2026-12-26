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
static bool ready_and_add(void)
{
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY, 1, false) == 0);
    uint32_t id, ev, val, plen; uint8_t pay[128];
    HS_VIRTIO_TEST_CHECK(deliver_ctrl(128, 8, &id, &ev, &val, pay, &plen));
    HS_VIRTIO_TEST_CHECK(id == 0 && ev == HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD);
    return true;
}
static bool run(void)
{
    /* name_len=0 不发 NAME */
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT, 1, 80, 24);
    hs_console_test_config_port(&g_mock, 0, true, true, false, NULL, 0);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    HS_VIRTIO_TEST_CHECK(ready_and_add());
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_PORT_READY, 1, false) == 0);
    uint32_t id, ev, val, plen; uint8_t pay[128];
    HS_VIRTIO_TEST_CHECK(deliver_ctrl(128, 8, &id, &ev, &val, pay, &plen));
    HS_VIRTIO_TEST_CHECK(ev == HS_COMMON_VIRTIO_CONSOLE_CONSOLE_PORT);
    HS_VIRTIO_TEST_CHECK(g_dev.events_count == 0); /* 无 PORT_NAME */
    hs_common_virtio_console_deinit(&g_dev);

    /* 有名字只发一次、无 NUL、复位清 name_sent */
    hs_console_test_backend_prepare(&g_mock, &g_backend,
            1u<<HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT, 1, 80, 24);
    hs_console_test_config_port(&g_mock, 0, true, false, false, "abc", 3);
    HS_VIRTIO_TEST_CHECK(hs_console_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_negotiate(&g_dev, {HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 2, 4));
    HS_VIRTIO_TEST_CHECK(hs_console_setup_q(&g_dev, 3, 4));
    HS_VIRTIO_TEST_CHECK(ready_and_add());
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_PORT_READY, 1, false) == 0);
    HS_VIRTIO_TEST_CHECK(deliver_ctrl(128, 8 + 3, &id, &ev, &val, pay, &plen));
    HS_VIRTIO_TEST_CHECK(id == 0 && ev == HS_COMMON_VIRTIO_CONSOLE_PORT_NAME && plen == 3);
    HS_VIRTIO_TEST_CHECK(memcmp(pay, "abc", 3) == 0);
    /* 重复 PORT_READY 不重复发 */
    HS_VIRTIO_TEST_CHECK(hs_console_ctrl_tx(&g_dev, &g_env.mem, 3, 0,
            HS_COMMON_VIRTIO_CONSOLE_PORT_READY, 1, false) == 0);
    uint32_t used = hs_console_used_idx(&g_dev, 2);
    hs_console_publish(&g_mock, &g_dev, 2, 0, 0x12200, 128, true, 0, 0);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_console_used_idx(&g_dev, 2) == used);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].name_sent == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.ports[0].name_sent == 0);
    hs_common_virtio_console_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
