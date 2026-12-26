#include "hs_virtio_balloon_test_common.h"

static hs_common_virtio_balloon_t g_dev;
static hs_vt_env_t g_env;
static hs_balloon_test_mock_t g_mock;
static hs_common_virtio_balloon_backend_t g_backend;
static uint16_t g_idx;

static void publish_deflate(uint64_t addr, uint32_t len, uint16_t slot, uint16_t new_idx)
{
    hs_vt_split_desc(&g_env.mem, HS_VT_Q1_DESC, 0, addr, len, 0, 0);
    hs_vt_q_split_publish(&g_env.mem, 1, slot, 0, new_idx);
}

static bool run(void)
{
    g_idx = 0;
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 2,
            1u << 0, false, false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_BALLOON_F_MUST_TELL_HOST }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 1, 4) != NULL);
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10000, 0xa1);
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10004, 0xa2);
    publish_deflate(0x10000, 8, 0, 1);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.deflate_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.deflate_calls == 2);
    HS_VIRTIO_TEST_CHECK(g_mock.deflate_pfns[0] == 0xa1);
    HS_VIRTIO_TEST_CHECK(g_mock.deflate_pfns[1] == 0xa2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 1);

    /* 后端失败页仍确认（忽略失败） */
    g_mock.inflate_fail_enabled = 1;
    g_mock.fail_pfn = 0xb2;
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10100, 0xb1);
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10104, 0xb2);
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10108, 0xb3);
    publish_deflate(0x10100, 12, 1, 2);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.deflate_calls == 5);
    HS_VIRTIO_TEST_CHECK(g_mock.deflate_pfns[2] == 0xb1);
    HS_VIRTIO_TEST_CHECK(g_mock.deflate_pfns[3] == 0xb2);
    HS_VIRTIO_TEST_CHECK(g_mock.deflate_pfns[4] == 0xb3);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 2);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 1, 1) == 0);
    g_mock.inflate_fail_enabled = 0;

    /* 尾部不足4忽略 */
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10200, 0xc1);
    publish_deflate(0x10200, 6, 2, 3);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.deflate_calls == 6);
    HS_VIRTIO_TEST_CHECK(g_mock.deflate_pfns[5] == 0xc1);

    /* queue_reset(1) 清理 FIFO 不写 used/IRQ */
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10300, 0xd1);
    publish_deflate(0x10300, 4, 3, 4);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_dev.deflate_count == 1);
    hs_common_virtio_device_interrupt_ack(&g_dev.base, 0x3);
    hs_vt_mmio_queue_reset(&g_dev.mmio, 1);
    HS_VIRTIO_TEST_CHECK(g_dev.deflate_count == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.deflate_calls == 6);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 1) == 3);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 0);
    hs_common_virtio_balloon_deinit(&g_dev);

    /* legacy 未协商 bit0 容忍且允许提前复用，仍处理后确认 */
    HS_VIRTIO_TEST_CHECK(hs_balloon_setup(&g_dev, &g_env, &g_mock, &g_backend, 1,
            1u, false, false) == HS_COMMON_VIRTIO_OK);
    hs_vt_legacy_guest_features(&g_dev.base, 0);
    hs_common_virtio_queue_t *q = hs_vt_queue_setup_legacy(&g_dev.base, 1, 4, 2, 0, 4096);
    HS_VIRTIO_TEST_CHECK(q != NULL);
    hs_vt_split_desc(&g_env.mem, q->desc_addr, 0, 0x10000, 4, 0, 0);
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10000, 0xe1);
    hs_virtio_test_mem_store_u16(&g_env.mem, q->driver_addr + 4, 0);
    hs_virtio_test_mem_store_u16(&g_env.mem, q->driver_addr + 2, 1);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.deflate_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.deflate_pfns[0] == 0xe1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&g_env.mem, q->device_addr + 2) == 1);
    hs_common_virtio_balloon_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
