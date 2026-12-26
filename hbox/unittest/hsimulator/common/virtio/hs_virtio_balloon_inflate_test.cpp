#include "hs_virtio_balloon_test_common.h"

static hs_common_virtio_balloon_t g_dev;
static hs_vt_env_t g_env;
static hs_balloon_test_mock_t g_mock;
static hs_common_virtio_balloon_backend_t g_backend;
static uint16_t g_idx;

static void publish_chain(uint64_t desc_base, uint64_t addr, uint32_t len,
        uint16_t slot, uint16_t new_idx, bool multi)
{
    if(!multi)
    {
        hs_vt_split_desc(&g_env.mem, desc_base, 0, addr, len, 0, 0);
    }
    else
    {
        hs_vt_split_desc(&g_env.mem, desc_base, 0, addr, 4,
                HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
        hs_vt_split_desc(&g_env.mem, desc_base, 1, addr + 4, len > 4 ? len - 4 : 0, 0, 0);
    }
    hs_vt_q_split_publish(&g_env.mem, 0, slot, 0, new_idx);
}

static bool run(void)
{
    g_idx = 0;
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            0u, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);

    /* 单描述符 PFN 数组 + 尾部不足4忽略 + 失败页忽略仍确认 */
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10000, 0x11);
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10004, 0x22);
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10008, 0x33);
    g_mock.inflate_fail_enabled = 1;
    g_mock.fail_pfn = 0x22;
    publish_chain(HS_VT_Q0_DESC, 0x10000, 14, 0, 1, false);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_calls == 3);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_pfns[0] == 0x11);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_pfns[1] == 0x22);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_pfns[2] == 0x33);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 1);
    g_mock.inflate_fail_enabled = 0;

    /* 多描述符链 */
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10100, 0x44);
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10104, 0x55);
    publish_chain(HS_VT_Q0_DESC, 0x10100, 8, 1, 2, true);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_calls == 5);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_pfns[3] == 0x44);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_pfns[4] == 0x55);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 1) == 0);

    /* 多链 FIFO */
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10200, 0x66);
    publish_chain(HS_VT_Q0_DESC, 0x10200, 4, 2, 3, false);
    hs_vt_notify(&g_dev.base, 0);
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10210, 0x77);
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10214, 0x88);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x10210, 4,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 1, 0x10214, 4, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 3, 0, 4);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_calls == 8);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_pfns[5] == 0x66);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_pfns[6] == 0x77);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_pfns[7] == 0x88);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 4);

    /* queue_reset(0) 清 FIFO 不写 used/IRQ */
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10300, 0x99);
    publish_chain(HS_VT_Q0_DESC, 0x10300, 4, 0, 5, false);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.inflate_count == 1);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 0);
    HS_VIRTIO_TEST_CHECK(g_dev.inflate_count == 0);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_calls == 8);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_calls == 8);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 4);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    hs_common_virtio_balloon_deinit(&g_dev);

    /* legacy 页式队列 PFN native */
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 1,
            0u, false, false) == HS_COMMON_VIRTIO_OK);
    hs_common_virtio_queue_t *q = hs_vt_queue_setup_legacy(&g_dev.base, 0, 4, 1, 0, 4096);
    HS_VIRTIO_TEST_CHECK(q != NULL);
    hs_virtio_test_mem_store_u32(&g_env.mem, q->desc_addr, 0x123);
    hs_vt_split_desc(&g_env.mem, q->desc_addr, 0, 0x10000, 4, 0, 0);
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10000, 0x123);
    hs_virtio_test_mem_store_u16(&g_env.mem, q->driver_addr + 4, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, q->driver_addr + 2, 1);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.inflate_pfns[0] == 0x123);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, q->device_addr + 2) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, q->device_addr + 4) == 0);
    hs_common_virtio_balloon_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
