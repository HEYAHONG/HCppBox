#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static const uint8_t g_mac[6] = {0x02,0,0,0,0,1};
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_OUT_NET_HEADER});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_MAC,
            HS_COMMON_VIRTIO_NET_F_OUT_NET_HEADER}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 0, 8));
    uint8_t frame[32]; memset(frame, 0x33, sizeof(frame)); memcpy(frame, g_mac, 6);
    hs_net_add_rx(&g_mock, frame, sizeof(frame), 0, 0, 0, 0, 0, 0, 0, 0, false, false);
    /* 后端在未协商 tunnel GSO 时填充偏移字段，输出头必须保留 0 */
    g_mock.rx[0].pkt.outer_th_offset = 7;
    g_mock.rx[0].pkt.inner_nh_offset = 8;
    g_mock.rx[0].pkt.outer_nh_offset = 9;
    hs_net_publish_rx(&g_env, 0, 0, 0x15000u, 512, 0, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_net_loop_dev(&g_dev) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x15000u + 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x15000u + 1) == 0);
    /* OUT_NET_HEADER => 头长32；@20/@22 未协商 tunnel 保留0；@24 outer_nh_offset=9 有效 */
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x15000u + 20) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x15000u + 22) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, 0x15000u + 24) == 9);
    for(uint32_t i = 26; i < 32u; i++)
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x15000u + i) == 0);
    /* payload 从 @32 开始，前6字节与过滤帧一致 */
    for(uint32_t i = 0; i < 6u; i++)
        HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x15000u + 32u + i) ==
                frame[i]);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
