#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static bool legacy_publish_one(hs_common_virtio_queue_t *q, hs_virtio_test_mem_t *mem,
        uint64_t addr, uint32_t len, uint16_t slot, uint16_t new_idx,
        bool is_write, const uint8_t *dat, uint32_t dlen)
{
    (void)len;
    hs_virtio_test_mem_store_bytes(mem, addr, dat, dlen);
    hs_virtio_test_split_desc(mem, q->desc_addr, 0, addr, dlen,
            is_write ? HS_COMMON_VIRTIO_DESC_F_WRITE : 0, 0);
    hs_virtio_test_mem_store_u16(mem, q->driver_addr + 4u + 2u * slot, 0);
    hs_virtio_test_mem_store_u16(mem, q->driver_addr + 2u, new_idx);
    return true;
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_MAC, HS_COMMON_VIRTIO_NET_F_STATUS,
             HS_COMMON_VIRTIO_NET_F_MTU, HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
             HS_COMMON_VIRTIO_NET_F_CTRL_RX, HS_COMMON_VIRTIO_NET_F_CTRL_VLAN,
             HS_COMMON_VIRTIO_NET_F_RSS, HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX});
    g_backend.params.mtu = 1200;
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1) == HS_COMMON_VIRTIO_OK);
    const hs_common_virtio_features_t *h = hs_common_virtio_device_host_features_get(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_ANY_LAYOUT));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_BAD_FEATURE));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_VERSION_1));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_RING_EVENT_IDX));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_RING_PACKED));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_RING_RESET));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_SUSPEND));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_F_NOTIFY_ON_EMPTY));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_RSS));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(h, HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_host_features_read(&g_dev.base, 1) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_size_get(&g_dev.base) <= 12);
    uint32_t w0 = (1u<<HS_COMMON_VIRTIO_NET_F_MAC)|(1u<<HS_COMMON_VIRTIO_NET_F_STATUS)|
            (1u<<HS_COMMON_VIRTIO_NET_F_MTU)|(1u<<HS_COMMON_VIRTIO_NET_F_CTRL_VQ)|
            (1u<<HS_COMMON_VIRTIO_NET_F_CTRL_RX)|(1u<<HS_COMMON_VIRTIO_NET_F_CTRL_VLAN);
    hs_vt_legacy_guest_features(&g_dev.base, w0);
    /* legacy 配置 native */
    uint8_t b[2];
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 10, b, 2, true) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u16(b, true) == 1200);
    /* DRIVER_OK 之前激活队列可用，任意段布局 */
    HS_VIRTIO_TEST_CHECK(hs_vt_queue_setup_legacy(&g_dev.base, 1, 4, 0x10, 0x1000, 0x1000) != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_queue_setup_legacy(&g_dev.base, 2, 4, 0x14, 0x1000, 0x1000) != NULL);
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_queue_t *qtx = hs_common_virtio_device_queue_get_locked(&g_dev.base, 1);
    hs_common_virtio_queue_t *qctl = hs_common_virtio_device_queue_get_locked(&g_dev.base, 2);
    uint64_t tx_desc = qtx->desc_addr, tx_avail = qtx->driver_addr, tx_used = qtx->device_addr;
    uint64_t ctl_desc = qctl->desc_addr, ctl_avail = qctl->driver_addr, ctl_used = qctl->device_addr;
    hs_common_virtio_device_unlock(&g_dev.base);
    uint8_t hdr[32]; uint8_t payload[16]; memset(payload, 0x77, sizeof(payload));
    hs_net_make_tx_hdr(hdr, true, false, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x30000, hdr, 10);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x31000, payload, sizeof(payload));
    hs_virtio_test_split_desc(&g_env.mem, tx_desc, 0, 0x30000, 10,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_virtio_test_split_desc(&g_env.mem, tx_desc, 1, 0x31000, sizeof(payload), 0, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, tx_avail + 4, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, tx_avail + 2, 1);
    HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&g_dev.base) & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.tx_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_pkt.meta.payload_len == sizeof(payload));
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, tx_used + 2) == 1);
    /* legacy 控制字段 native：VLAN ADD */
    uint8_t ctrl_data[4] = {2, 0, 0, 0};
    uint8_t vlan[2]; hs_common_virtio_encode_u16(vlan, 10, true);
    memcpy(ctrl_data + 2, vlan, 2);
    hs_virtio_test_mem_store_bytes(&g_env.mem, 0x32000, ctrl_data, 4);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x33000, 0xff);
    hs_virtio_test_split_desc(&g_env.mem, ctl_desc, 0, 0x32000, 4,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_virtio_test_split_desc(&g_env.mem, ctl_desc, 1, 0x33000, 8,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, ctl_avail + 4, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, ctl_avail + 2, 1);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x33000) == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK((g_dev.vlan_bitmap[0] & (1u << 10)) != 0);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
