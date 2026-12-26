#include "hs_virtio_pmem_test_common.h"

static hs_common_virtio_pmem_t g_dev;
static hs_vt_env_t g_env;
static hs_pmem_test_mock_t g_mock;
static hs_common_virtio_pmem_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_pmem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, false, 0x1000ULL, 0x2000ULL) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);

    hs_pmem_make_req(&g_env.mem, 0, 0, 1, 0, 0, 1, 0, 4, 4, 0x10000, 0x10100);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(g_mock.flush_calls == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.flush_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_token != 0 && g_mock.last_ctx != NULL);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_id(&g_env.mem, 0, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 0) == 4);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x10100) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&g_dev.base) == 1);

    /* ERROR -> ret=-1 */
    g_mock.flush_mode = HS_PMEM_MOCK_ERROR;
    hs_pmem_make_req(&g_env.mem, 0, 0, 1, 0, 1, 2, 0, 4, 4, 0x10000, 0x10100);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.flush_calls == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x10100) == 0xffffffffu);

    /* 未知 type 不调用后端 */
    g_mock.flush_mode = HS_PMEM_MOCK_OK;
    hs_pmem_make_req(&g_env.mem, 0, 0, 1, 0, 2, 3, 7, 4, 4, 0x10000, 0x10100);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.flush_calls == 2);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x10100) == 0xffffffffu);

    /* 多描述符 ANY_LAYOUT/offset 映射 */
    hs_virtio_test_mem_store_u32(&g_env.mem, 0x10200, 0);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 0, 0x10200, 2,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 2);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 2, 0x10202, 2,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 1, 0x10300, 1,
            HS_COMMON_VIRTIO_DESC_F_WRITE | HS_COMMON_VIRTIO_DESC_F_NEXT, 3);
    hs_vt_split_desc(&g_env.mem, HS_VT_Q0_DESC, 3, 0x10301, 3,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(&g_env.mem, 0, 3, 0, 4);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_mock.flush_calls == 3);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 4);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_len(&g_env.mem, 0, 3) == 4);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&g_env.mem, 0x10300) == 0);
    hs_common_virtio_pmem_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
