#include "hs_virtio_gpio_test_common.h"

static bool run(void)
{
    static int mem_tag;
    static int lock_tag;
    static int irq_tag;
    hs_common_virtio_gpio_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_gpio_runtime_init(&rt);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpio_runtime_get_transport_version(&rt) ==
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
    hs_common_virtio_gpio_runtime_set_io(&rt, &mem, &lock, hs_virtio_test_irq_cb,
            &irq_tag);
    hs_common_virtio_guest_mem_t mem2;
    hs_common_virtio_lock_t lock2;
    hs_common_virtio_irq_callback_t irq2 = NULL;
    void *irq_usr2 = NULL;
    hs_common_virtio_gpio_runtime_get_io(&rt, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(memcmp(&mem2, &mem, sizeof(mem)) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(&lock2, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(irq2 == hs_virtio_test_irq_cb);
    HS_VIRTIO_TEST_CHECK(irq_usr2 == &irq_tag);
    hs_common_virtio_gpio_runtime_set_transport_version(&rt,
            HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpio_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(rt.mem.write == hs_virtio_test_mem_write_cb);
    hs_common_virtio_gpio_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_1);
    hs_common_virtio_gpio_runtime_get_io(NULL, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(mem2.read == NULL && lock2.lock == NULL &&
            irq2 == NULL && irq_usr2 == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpio_runtime_get_transport_version(NULL) == 0);
    hs_common_virtio_gpio_runtime_init(NULL);
    hs_common_virtio_gpio_runtime_set_io(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_gpio_runtime_set_transport_version(NULL, 2);
    hs_common_virtio_gpio_runtime_get_io(NULL, NULL, NULL, NULL, NULL);

    hs_common_virtio_gpio_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_gpio_backend_init(&backend);
    hs_common_virtio_gpio_backend_t zero;
    memset(&zero, 0, sizeof(zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&backend, &zero, sizeof(backend)) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpio_backend_get_usr(NULL) == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpio_backend_get_irq_supported(NULL) == false);
    static const uint8_t names[] = { 'G', 'P', 'I', 'O', 0 };
    hs_common_virtio_gpio_backend_set_usr(&backend, &mem_tag);
    hs_common_virtio_gpio_backend_set_config(&backend, 4, names, sizeof(names));
    uint16_t ngpio = 0;
    const uint8_t *names_out = NULL;
    uint32_t names_size = 0;
    hs_common_virtio_gpio_backend_get_config(&backend, &ngpio, &names_out, &names_size);
    HS_VIRTIO_TEST_CHECK(ngpio == 4 && names_out == names &&
            names_size == sizeof(names));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpio_backend_get_usr(&backend) == &mem_tag);
    hs_common_virtio_gpio_backend_set_irq_supported(&backend, true);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpio_backend_get_irq_supported(&backend));
    hs_common_virtio_gpio_backend_set_io_callbacks(&backend,
            hs_gpio_mock_get_value, hs_gpio_mock_set_value,
            hs_gpio_mock_set_direction);
    decltype(hs_gpio_mock_get_value) *get_value = NULL;
    decltype(hs_gpio_mock_set_value) *set_value = NULL;
    decltype(hs_gpio_mock_set_direction) *set_direction = NULL;
    hs_common_virtio_gpio_backend_get_io_callbacks(&backend, &get_value, &set_value,
            &set_direction);
    HS_VIRTIO_TEST_CHECK(get_value == hs_gpio_mock_get_value);
    HS_VIRTIO_TEST_CHECK(set_value == hs_gpio_mock_set_value);
    HS_VIRTIO_TEST_CHECK(set_direction == hs_gpio_mock_set_direction);
    HS_VIRTIO_TEST_CHECK(backend.set_irq_type == NULL);
    hs_common_virtio_gpio_backend_get_config(&backend, &ngpio, NULL, &names_size);
    HS_VIRTIO_TEST_CHECK(ngpio == 4 && names_size == sizeof(names));
    hs_common_virtio_gpio_backend_set_irq_callback(&backend,
            hs_gpio_mock_set_irq_type);
    decltype(hs_gpio_mock_set_irq_type) *set_irq_type = NULL;
    hs_common_virtio_gpio_backend_get_irq_callback(&backend, &set_irq_type);
    HS_VIRTIO_TEST_CHECK(set_irq_type == hs_gpio_mock_set_irq_type);
    HS_VIRTIO_TEST_CHECK(backend.get_value == hs_gpio_mock_get_value);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpio_backend_get_irq_supported(&backend));
    hs_common_virtio_gpio_backend_set_lifecycle(&backend, hs_gpio_mock_reset,
            hs_gpio_mock_suspend, hs_gpio_mock_deinit);
    decltype(hs_gpio_mock_reset) *reset = NULL;
    decltype(hs_gpio_mock_suspend) *suspend = NULL;
    decltype(hs_gpio_mock_deinit) *deinit = NULL;
    hs_common_virtio_gpio_backend_get_lifecycle(&backend, &reset, &suspend, &deinit);
    HS_VIRTIO_TEST_CHECK(reset == hs_gpio_mock_reset);
    HS_VIRTIO_TEST_CHECK(suspend == hs_gpio_mock_suspend);
    HS_VIRTIO_TEST_CHECK(deinit == hs_gpio_mock_deinit);
    HS_VIRTIO_TEST_CHECK(backend.set_irq_type == hs_gpio_mock_set_irq_type);
    HS_VIRTIO_TEST_CHECK(backend.ngpio == 4 && backend.names == names);
    hs_common_virtio_gpio_backend_get_config(NULL, &ngpio, &names_out, &names_size);
    HS_VIRTIO_TEST_CHECK(ngpio == 0 && names_out == NULL && names_size == 0);
    hs_common_virtio_gpio_backend_get_io_callbacks(NULL, &get_value, &set_value,
            &set_direction);
    HS_VIRTIO_TEST_CHECK(get_value == NULL && set_value == NULL && set_direction == NULL);
    hs_common_virtio_gpio_backend_get_irq_callback(NULL, &set_irq_type);
    HS_VIRTIO_TEST_CHECK(set_irq_type == NULL);
    hs_common_virtio_gpio_backend_get_lifecycle(NULL, &reset, &suspend, &deinit);
    HS_VIRTIO_TEST_CHECK(reset == NULL && suspend == NULL && deinit == NULL);
    hs_common_virtio_gpio_backend_init(NULL);
    hs_common_virtio_gpio_backend_set_usr(NULL, NULL);
    hs_common_virtio_gpio_backend_set_config(NULL, 0, NULL, 0);
    hs_common_virtio_gpio_backend_set_io_callbacks(NULL, NULL, NULL, NULL);
    hs_common_virtio_gpio_backend_set_irq_callback(NULL, NULL);
    hs_common_virtio_gpio_backend_set_lifecycle(NULL, NULL, NULL, NULL);
    hs_common_virtio_gpio_backend_get_io_callbacks(NULL, NULL, NULL, NULL);
    hs_common_virtio_gpio_backend_get_irq_callback(NULL, NULL);
    hs_common_virtio_gpio_backend_get_lifecycle(NULL, NULL, NULL, NULL);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
