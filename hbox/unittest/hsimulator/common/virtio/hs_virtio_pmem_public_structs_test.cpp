#include "hs_virtio_pmem_test_common.h"

static bool run(void)
{
    static int mem_tag;
    static int lock_tag;
    static int irq_tag;
    hs_common_virtio_pmem_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_pmem_runtime_init(&rt);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_pmem_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_3);
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    memset(&mem, 0, sizeof(mem));
    memset(&lock, 0, sizeof(lock));
    mem.read = hs_virtio_test_mem_read_cb;
    mem.write = hs_virtio_test_mem_write_cb;
    mem.usr = &mem_tag;
    lock.lock = hs_virtio_test_lock_cb;
    lock.unlock = hs_virtio_test_unlock_cb;
    lock.usr = &lock_tag;
    hs_common_virtio_pmem_runtime_set_io(&rt, &mem, &lock, hs_virtio_test_irq_cb,
            &irq_tag);
    hs_common_virtio_guest_mem_t mem2;
    hs_common_virtio_lock_t lock2;
    hs_common_virtio_irq_callback_t irq2 = NULL;
    void *irq_usr2 = NULL;
    hs_common_virtio_pmem_runtime_get_io(&rt, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(memcmp(&mem2, &mem, sizeof(mem)) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(&lock2, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(irq2 == hs_virtio_test_irq_cb);
    HS_VIRTIO_TEST_CHECK(irq_usr2 == &irq_tag);
    hs_common_virtio_pmem_runtime_set_transport_version(&rt,
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_pmem_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(rt.mem.usr == &mem_tag);
    hs_common_virtio_pmem_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_pmem_runtime_get_io(NULL, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(mem2.read == NULL && lock2.lock == NULL &&
            irq2 == NULL && irq_usr2 == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_pmem_runtime_get_transport_version(NULL) == 0);
    hs_common_virtio_pmem_runtime_init(NULL);
    hs_common_virtio_pmem_runtime_set_io(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_pmem_runtime_set_transport_version(NULL, 1);
    hs_common_virtio_pmem_runtime_get_io(NULL, NULL, NULL, NULL, NULL);

    hs_common_virtio_pmem_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_pmem_backend_init(&backend);
    hs_common_virtio_pmem_backend_t zero;
    memset(&zero, 0, sizeof(zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&backend, &zero, sizeof(backend)) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_pmem_backend_get_usr(NULL) == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_pmem_backend_get_shmem_supported(NULL) == false);

    hs_common_virtio_pmem_backend_set_usr(&backend, &mem_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_pmem_backend_get_usr(&backend) == &mem_tag);
    hs_common_virtio_pmem_backend_set_region(&backend, 0x1000u, 0x2000u);
    uint64_t start = 0;
    uint64_t size = 0;
    hs_common_virtio_pmem_backend_get_region(&backend, &start, &size);
    HS_VIRTIO_TEST_CHECK(start == 0x1000u && size == 0x2000u);
    hs_common_virtio_pmem_backend_set_shmem_supported(&backend, true);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_pmem_backend_get_shmem_supported(&backend));
    uint64_t start2 = 0;
    uint64_t size2 = 0;
    hs_common_virtio_pmem_backend_get_region(&backend, &start2, &size2);
    HS_VIRTIO_TEST_CHECK(start2 == 0x1000u && size2 == 0x2000u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_pmem_backend_get_usr(&backend) == &mem_tag);
    hs_common_virtio_pmem_backend_set_callbacks(&backend, hs_pmem_mock_flush);
    decltype(hs_pmem_mock_flush) *flush = NULL;
    hs_common_virtio_pmem_backend_get_callbacks(&backend, &flush);
    HS_VIRTIO_TEST_CHECK(flush == hs_pmem_mock_flush);
    HS_VIRTIO_TEST_CHECK(backend.cancel == NULL && backend.suspend == NULL &&
            backend.deinit == NULL);
    hs_common_virtio_pmem_backend_set_lifecycle(&backend, hs_pmem_mock_cancel,
            hs_pmem_mock_suspend, hs_pmem_mock_deinit);
    decltype(hs_pmem_mock_cancel) *cancel = NULL;
    decltype(hs_pmem_mock_suspend) *suspend = NULL;
    decltype(hs_pmem_mock_deinit) *deinit = NULL;
    hs_common_virtio_pmem_backend_get_lifecycle(&backend, &cancel, &suspend, &deinit);
    HS_VIRTIO_TEST_CHECK(cancel == hs_pmem_mock_cancel);
    HS_VIRTIO_TEST_CHECK(suspend == hs_pmem_mock_suspend);
    HS_VIRTIO_TEST_CHECK(deinit == hs_pmem_mock_deinit);
    HS_VIRTIO_TEST_CHECK(backend.flush == hs_pmem_mock_flush);
    HS_VIRTIO_TEST_CHECK(backend.start == 0x1000u && backend.size == 0x2000u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_pmem_backend_get_shmem_supported(&backend));
    hs_common_virtio_pmem_backend_get_region(NULL, &start2, &size2);
    HS_VIRTIO_TEST_CHECK(start2 == 0 && size2 == 0);
    hs_common_virtio_pmem_backend_get_callbacks(NULL, &flush);
    HS_VIRTIO_TEST_CHECK(flush == NULL);
    hs_common_virtio_pmem_backend_get_lifecycle(NULL, &cancel, &suspend, &deinit);
    HS_VIRTIO_TEST_CHECK(cancel == NULL && suspend == NULL && deinit == NULL);
    hs_common_virtio_pmem_backend_init(NULL);
    hs_common_virtio_pmem_backend_set_usr(NULL, NULL);
    hs_common_virtio_pmem_backend_set_region(NULL, 1, 2);
    hs_common_virtio_pmem_backend_set_callbacks(NULL, NULL);
    hs_common_virtio_pmem_backend_set_lifecycle(NULL, NULL, NULL, NULL);
    hs_common_virtio_pmem_backend_get_callbacks(NULL, NULL);
    hs_common_virtio_pmem_backend_get_lifecycle(NULL, NULL, NULL, NULL);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
