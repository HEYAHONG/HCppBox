#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev;
static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock;
static hs_common_virtio_net_backend_t g_backend;

static bool check_modern_hdr(uint32_t hdr_len, uint32_t payload_len)
{
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 8) != NULL);
    uint8_t hdr[32];
    memset(hdr, 0, sizeof(hdr));
    uint8_t payload[64];
    memset(payload, 0x5a, sizeof(payload));
    uint32_t used_len = 0xdead;
    HS_VIRTIO_TEST_CHECK(hs_net_publish_tx(&g_dev, &g_env.mem, 1, hdr, hdr_len,
            payload, payload_len, &used_len));
    HS_VIRTIO_TEST_CHECK(used_len == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_payload_len == payload_len);
    return true;
}

static bool check_legacy_hdr(uint32_t hdr_len, uint32_t payload_len)
{
    hs_common_virtio_net_deinit(&g_dev);
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_MRG_RXBUF});
    hs_vt_env_init(&g_env);
    hs_common_virtio_net_runtime_t rt;
    HS_VT_ENV_RUNTIME_INIT(rt, g_env, HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_net_init(&g_dev, &g_backend, &rt) == HS_COMMON_VIRTIO_OK);
    uint32_t w0 = (1u<<HS_COMMON_VIRTIO_NET_F_MAC);
    if(hdr_len > 10u) w0 |= (1u<<HS_COMMON_VIRTIO_NET_F_MRG_RXBUF);
    hs_vt_legacy_guest_features(&g_dev.base, w0);
    HS_VIRTIO_TEST_CHECK(hs_vt_queue_setup_legacy(&g_dev.base, 1, 4, 0x20, 0x1000, 0x1000) != NULL);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(q != NULL);
    uint64_t desc_addr = q->desc_addr, avail_addr = q->driver_addr, used_addr = q->device_addr;
    hs_common_virtio_device_unlock(&g_dev.base);
    uint64_t hdr_addr = 0x8000, pay_addr = 0x9000;
    uint8_t hdr[16], payload[64];
    memset(hdr, 0, sizeof(hdr));
    memset(payload, 0, sizeof(payload));
    hs_virtio_test_mem_store_bytes(&g_env.mem, hdr_addr, hdr, hdr_len);
    hs_virtio_test_mem_store_bytes(&g_env.mem, pay_addr, payload, payload_len);
    hs_virtio_test_split_desc(&g_env.mem, desc_addr, 0, hdr_addr, hdr_len,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_virtio_test_split_desc(&g_env.mem, desc_addr, 1, pay_addr, payload_len, 0, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, avail_addr + 4, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, avail_addr + 2, 1);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, used_addr + 2) == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_payload_len == payload_len);
    return true;
}

static bool run(void)
{
    /* 12 default */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_HASH_REPORT});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(check_modern_hdr(12, 14));
    hs_common_virtio_net_deinit(&g_dev);
    /* 20 hash report */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_HASH_REPORT, HS_COMMON_VIRTIO_NET_F_CTRL_VQ});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_HASH_REPORT}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(check_modern_hdr(20, 14));
    hs_common_virtio_net_deinit(&g_dev);
    /* 24 tunnel */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CSUM, HS_COMMON_VIRTIO_NET_F_HOST_TSO4,
             HS_COMMON_VIRTIO_NET_F_HOST_TSO6, HS_COMMON_VIRTIO_NET_F_HOST_USO,
             HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CSUM,
            HS_COMMON_VIRTIO_NET_F_HOST_TSO4, HS_COMMON_VIRTIO_NET_F_HOST_TSO6,
            HS_COMMON_VIRTIO_NET_F_HOST_USO, HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(check_modern_hdr(24, 14));
    hs_common_virtio_net_deinit(&g_dev);
    /* 32 out header */
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_OUT_NET_HEADER});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_OUT_NET_HEADER}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(check_modern_hdr(32, 14));
    hs_common_virtio_net_deinit(&g_dev);
    /* legacy 10/12 */
    HS_VIRTIO_TEST_CHECK(check_legacy_hdr(10, 14));
    hs_common_virtio_net_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(check_legacy_hdr(12, 14));
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
