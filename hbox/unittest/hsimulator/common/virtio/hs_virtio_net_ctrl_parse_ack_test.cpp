#include "hs_virtio_net_test_common.h"
static hs_common_virtio_net_t g_dev; static hs_vt_env_t g_env;
static hs_net_test_mock_t g_mock; static hs_common_virtio_net_backend_t g_backend;
static void next_slot(uint16_t *slot, uint16_t *next_idx, uint32_t *used_slot)
{
    hs_common_virtio_device_lock(&g_dev.base);
    hs_common_virtio_queue_t *q = hs_common_virtio_device_queue_get_locked(&g_dev.base, 2);
    *slot = (uint16_t)(q->last_avail_idx % q->size);
    *next_idx = (uint16_t)(q->last_avail_idx + 1u);
    *used_slot = q->used_idx % q->size;
    hs_common_virtio_device_unlock(&g_dev.base);
}
static bool run(void)
{
    hs_net_test_backend_prepare(&g_mock, &g_backend, HS_NET_TEST_CAPS_ALL, 1,
            {HS_COMMON_VIRTIO_NET_F_CTRL_VQ, HS_COMMON_VIRTIO_NET_F_CTRL_RX});
    HS_VIRTIO_TEST_CHECK(hs_net_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_negotiate(&g_dev, {HS_COMMON_VIRTIO_NET_F_CTRL_VQ,
            HS_COMMON_VIRTIO_NET_F_CTRL_RX}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_net_setup_q(&g_dev, 2, 4));
    uint8_t ack, res[8]; uint32_t rlen, used;
    uint8_t d[2] = {0xaa, 0xbb};
    /* 未知 class/cmd ERR */
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 0xee, 0x01, d, 2, 8,
            &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR && used == 1);
    HS_VIRTIO_TEST_CHECK(hs_net_ctrl_exchange(&g_dev, &g_env.mem, 2, 0, 9, d, 1, 8,
            &ack, res, &rlen, &used));
    HS_VIRTIO_TEST_CHECK(ack == HS_COMMON_VIRTIO_NET_ERR && used == 1);
    /* 多描述符 ANY_LAYOUT：class/cmd/数据分散 */
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x13000, 0);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x13001, 0);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x13002, 1);
    memset(hs_virtio_test_mem_buf + 0x14000, 0, 16);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q2_DESC, 0, 0x13000, 1,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q2_DESC, 1, 0x13001, 2,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 2);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q2_DESC, 2, 0x14000, 8,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    uint16_t slot, next_idx; uint32_t used_slot;
    next_slot(&slot, &next_idx, &used_slot);
    hs_vt_split_publish(&g_env.mem, HS_VT_Q2_AVAIL, HS_VT_Q2_USED, slot, 0, next_idx);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, HS_VT_Q2_USED, used_slot) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x14000) == HS_COMMON_VIRTIO_NET_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_mode_promisc == 1);
    /* 短链 (<2) 可写 ack 时回 ERR */
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x13010, 0x55);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q2_DESC, 0, 0x13010, 1,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q2_DESC, 1, 0x14010, 4,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    next_slot(&slot, &next_idx, &used_slot);
    hs_vt_split_publish(&g_env.mem, HS_VT_Q2_AVAIL, HS_VT_Q2_USED, slot, 0, next_idx);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, HS_VT_Q2_USED, used_slot) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u8(&g_env.mem, 0x14010) == HS_COMMON_VIRTIO_NET_ERR);
    /* 无 writable ack 链：used len0 不改变状态 */
    uint32_t promisc_before = g_dev.rx_mode_promisc;
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x13020, 0);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x13021, 0);
    hs_virtio_test_mem_store_u8(&g_env.mem, 0x13022, 0);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q2_DESC, 0, 0x13020, 3, 0, 0);
    next_slot(&slot, &next_idx, &used_slot);
    hs_vt_split_publish(&g_env.mem, HS_VT_Q2_AVAIL, HS_VT_Q2_USED, slot, 0, next_idx);
    hs_vt_notify(&g_dev.base, 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_split_used_len(&g_env.mem, HS_VT_Q2_USED, used_slot) == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.rx_mode_promisc == promisc_before);
    hs_common_virtio_net_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
