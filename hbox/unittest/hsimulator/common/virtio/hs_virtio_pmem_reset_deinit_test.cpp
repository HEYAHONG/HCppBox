#include "hs_virtio_pmem_test_common.h"

static hs_common_virtio_pmem_t g_dev;
static hs_vt_env_t g_env;
static hs_pmem_test_mock_t g_mock;
static hs_common_virtio_pmem_backend_t g_backend;

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(hs_pmem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, true, 0x1000ULL, 0x2000ULL) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_PMEM_F_SHMEM_REGION }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.shmem_negotiated == 1);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    g_mock.flush_mode = HS_PMEM_MOCK_PENDING;
    hs_pmem_make_req(&g_env.mem, 0, 0, 1, 0, 0, 1, 0, 4, 4, 0x10000, 0x10100);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint64_t token = g_mock.last_token;
    void *ctx = g_mock.last_ctx;
    uint32_t gen0 = hs_common_virtio_device_config_generation_get(&g_dev.base);
    uint32_t irq0 = g_env.irq.calls;
    hs_common_virtio_device_reset(&g_dev.base);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 0);
    HS_VIRTIO_TEST_CHECK(g_dev.shmem_negotiated == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&g_dev.base) == gen0 + 1);
    HS_VIRTIO_TEST_CHECK(g_env.irq.calls == irq0);
    uint8_t retbuf[4];
    hs_common_virtio_pmem_flush_complete(&g_dev, ctx, token, true);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_vt_q_used_idx(&g_env.mem, 0) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_read(&g_dev.base, 8, retbuf, 4,
            false) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_decode_u32(retbuf, false) == 0x2000u);

    /* queue_reset 保留 shmem_negotiated，清队列缓存 */
    HS_VIRTIO_TEST_CHECK(hs_vt_negotiate_split(&g_dev.base,
            { HS_COMMON_VIRTIO_PMEM_F_SHMEM_REGION }) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(g_dev.shmem_negotiated == 1);
    /* deinit 在途 PENDING token 时调用 backend cancel */
    HS_VIRTIO_TEST_CHECK(hs_vt_q_setup_split(&g_dev.base, 0, 4) != NULL);
    g_mock.flush_mode = HS_PMEM_MOCK_PENDING;
    hs_pmem_make_req(&g_env.mem, 0, 0, 1, 0, 0, 1, 0, 4, 4, 0x10000, 0x10100);
    hs_vt_notify(&g_dev.base, 0);
    HS_VIRTIO_TEST_CHECK(hs_vt_loop(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    uint32_t cancels = g_mock.cancel_calls;
    hs_common_virtio_pmem_deinit(&g_dev);
    HS_VIRTIO_TEST_CHECK(g_mock.cancel_calls == cancels + 1);
    HS_VIRTIO_TEST_CHECK(g_mock.deinit_calls == 1);

    HS_VIRTIO_TEST_CHECK(hs_pmem_setup(&g_dev, &g_env, &g_mock, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_1, true, 0x1000ULL, 0x2000ULL) ==
            HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_reset(&g_dev.base) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_status_get(&g_dev.base) == 0);
    hs_common_virtio_pmem_deinit(&g_dev);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
