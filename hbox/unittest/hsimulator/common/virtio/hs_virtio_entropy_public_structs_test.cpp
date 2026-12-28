#include "hs_virtio_entropy_test_common.h"

static bool run(void)
{
    static int mem_tag;
    static int lock_tag;
    static int irq_tag;
    hs_common_virtio_entropy_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_entropy_runtime_init(&rt);
    hs_common_virtio_entropy_runtime_t rt_zero;
    memset(&rt_zero, 0, sizeof(rt_zero));
    rt_zero.transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
    HS_VIRTIO_TEST_CHECK(memcmp(&rt, &rt_zero, sizeof(rt)) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_entropy_runtime_get_transport_version(&rt) ==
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
    hs_common_virtio_entropy_runtime_set_io(&rt, &mem, &lock,
            hs_virtio_test_irq_cb, &irq_tag);
    hs_common_virtio_guest_mem_t mem2;
    hs_common_virtio_lock_t lock2;
    hs_common_virtio_irq_callback_t irq2 = NULL;
    void *irq_usr2 = NULL;
    hs_common_virtio_entropy_runtime_get_io(&rt, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(memcmp(&mem2, &mem, sizeof(mem)) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(&lock2, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(irq2 == hs_virtio_test_irq_cb);
    HS_VIRTIO_TEST_CHECK(irq_usr2 == &irq_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_entropy_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_3);
    hs_common_virtio_entropy_runtime_set_transport_version(&rt,
            HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_entropy_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == hs_virtio_test_mem_read_cb);
    hs_common_virtio_entropy_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.mem.write == NULL &&
            rt.mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.lock.lock == NULL && rt.lock.unlock == NULL &&
            rt.lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_1);
    hs_common_virtio_entropy_runtime_get_io(NULL, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(mem2.read == NULL && mem2.write == NULL && mem2.usr == NULL);
    HS_VIRTIO_TEST_CHECK(lock2.lock == NULL && lock2.unlock == NULL && lock2.usr == NULL);
    HS_VIRTIO_TEST_CHECK(irq2 == NULL && irq_usr2 == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_entropy_runtime_get_transport_version(NULL) == 0);
    hs_common_virtio_entropy_runtime_init(NULL);
    hs_common_virtio_entropy_runtime_set_io(NULL, &mem, &lock,
            hs_virtio_test_irq_cb, &irq_tag);
    hs_common_virtio_entropy_runtime_set_transport_version(NULL, 2);
    hs_common_virtio_entropy_runtime_get_io(NULL, NULL, NULL, NULL, NULL);

    hs_common_virtio_entropy_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_entropy_backend_init(&backend);
    hs_common_virtio_entropy_backend_t zero;
    memset(&zero, 0, sizeof(zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&backend, &zero, sizeof(backend)) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_entropy_backend_get_usr(NULL) == NULL);

    hs_common_virtio_entropy_backend_set_usr(&backend, &mem_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_entropy_backend_get_usr(&backend) == &mem_tag);
    hs_common_virtio_entropy_backend_set_callbacks(&backend,
            hs_entropy_mock_fill, hs_entropy_mock_cancel);
    decltype(hs_entropy_mock_fill) *fill = NULL;
    decltype(hs_entropy_mock_cancel) *cancel = NULL;
    hs_common_virtio_entropy_backend_get_callbacks(&backend, &fill, &cancel);
    HS_VIRTIO_TEST_CHECK(fill == hs_entropy_mock_fill);
    HS_VIRTIO_TEST_CHECK(cancel == hs_entropy_mock_cancel);
    HS_VIRTIO_TEST_CHECK(backend.suspend == NULL && backend.deinit == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_entropy_backend_get_usr(&backend) == &mem_tag);
    hs_common_virtio_entropy_backend_set_lifecycle(&backend,
            hs_entropy_mock_suspend, hs_entropy_mock_deinit);
    decltype(hs_entropy_mock_suspend) *suspend = NULL;
    decltype(hs_entropy_mock_deinit) *deinit = NULL;
    hs_common_virtio_entropy_backend_get_lifecycle(&backend, &suspend, &deinit);
    HS_VIRTIO_TEST_CHECK(suspend == hs_entropy_mock_suspend);
    HS_VIRTIO_TEST_CHECK(deinit == hs_entropy_mock_deinit);
    HS_VIRTIO_TEST_CHECK(backend.fill == hs_entropy_mock_fill);
    HS_VIRTIO_TEST_CHECK(backend.cancel == hs_entropy_mock_cancel);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_entropy_backend_get_usr(&backend) == &mem_tag);
    hs_common_virtio_entropy_backend_get_callbacks(NULL, &fill, &cancel);
    HS_VIRTIO_TEST_CHECK(fill == NULL && cancel == NULL);
    hs_common_virtio_entropy_backend_get_lifecycle(NULL, &suspend, &deinit);
    HS_VIRTIO_TEST_CHECK(suspend == NULL && deinit == NULL);
    hs_common_virtio_entropy_backend_init(NULL);
    hs_common_virtio_entropy_backend_set_usr(NULL, &mem_tag);
    hs_common_virtio_entropy_backend_set_callbacks(NULL, NULL, NULL);
    hs_common_virtio_entropy_backend_set_lifecycle(NULL, NULL, NULL);
    hs_common_virtio_entropy_backend_get_callbacks(NULL, NULL, NULL);
    hs_common_virtio_entropy_backend_get_lifecycle(NULL, NULL, NULL);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
