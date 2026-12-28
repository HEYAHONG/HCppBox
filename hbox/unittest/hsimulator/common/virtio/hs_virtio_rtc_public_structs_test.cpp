#include "hs_virtio_rtc_test_common.h"

static bool run(void)
{
    static int mem_tag;
    static int lock_tag;
    static int irq_tag;
    hs_common_virtio_rtc_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_rtc_runtime_init(&rt);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rtc_runtime_get_transport_version(&rt) ==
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
    hs_common_virtio_rtc_runtime_set_io(&rt, &mem, &lock, hs_virtio_test_irq_cb,
            &irq_tag);
    hs_common_virtio_guest_mem_t mem2;
    hs_common_virtio_lock_t lock2;
    hs_common_virtio_irq_callback_t irq2 = NULL;
    void *irq_usr2 = NULL;
    hs_common_virtio_rtc_runtime_get_io(&rt, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(memcmp(&mem2, &mem, sizeof(mem)) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(&lock2, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(irq2 == hs_virtio_test_irq_cb && irq_usr2 == &irq_tag);
    hs_common_virtio_rtc_runtime_set_transport_version(&rt,
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rtc_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(rt.mem.usr == &mem_tag);
    hs_common_virtio_rtc_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_rtc_runtime_get_io(NULL, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(mem2.read == NULL && lock2.lock == NULL &&
            irq2 == NULL && irq_usr2 == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rtc_runtime_get_transport_version(NULL) == 0);
    hs_common_virtio_rtc_runtime_init(NULL);
    hs_common_virtio_rtc_runtime_set_io(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_rtc_runtime_set_transport_version(NULL, 1);
    hs_common_virtio_rtc_runtime_get_io(NULL, NULL, NULL, NULL, NULL);

    hs_common_virtio_rtc_clock_info_t info;
    memset(&info, 0xa5, sizeof(info));
    hs_common_virtio_rtc_clock_info_init(&info);
    hs_common_virtio_rtc_clock_info_t info_zero;
    memset(&info_zero, 0, sizeof(info_zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&info, &info_zero, sizeof(info)) == 0);
    uint8_t type = 0;
    uint8_t smearing = 0;
    hs_common_virtio_rtc_clock_info_set_type(&info, 2, 1);
    hs_common_virtio_rtc_clock_info_get_type(&info, &type, &smearing);
    HS_VIRTIO_TEST_CHECK(type == 2 && smearing == 1);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_rtc_clock_info_get_alarm_capable(&info));
    hs_common_virtio_rtc_clock_info_set_alarm_capable(&info, true);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rtc_clock_info_get_alarm_capable(&info));
    hs_common_virtio_rtc_clock_info_set_cross_counter_mask(&info, 0x55aa55aau);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rtc_clock_info_get_cross_counter_mask(&info) ==
            0x55aa55aau);
    hs_common_virtio_rtc_clock_info_get_type(&info, &type, &smearing);
    HS_VIRTIO_TEST_CHECK(type == 2 && smearing == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rtc_clock_info_get_alarm_capable(&info));
    hs_common_virtio_rtc_clock_info_get_type(NULL, &type, &smearing);
    HS_VIRTIO_TEST_CHECK(type == 0 && smearing == 0);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_rtc_clock_info_get_alarm_capable(NULL));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rtc_clock_info_get_cross_counter_mask(NULL) == 0);
    hs_common_virtio_rtc_clock_info_init(NULL);
    hs_common_virtio_rtc_clock_info_set_type(NULL, 1, 1);
    hs_common_virtio_rtc_clock_info_set_alarm_capable(NULL, true);
    hs_common_virtio_rtc_clock_info_set_cross_counter_mask(NULL, 1);

    hs_common_virtio_rtc_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_rtc_backend_init(&backend);
    hs_common_virtio_rtc_backend_t zero;
    memset(&zero, 0, sizeof(zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&backend, &zero, sizeof(backend)) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rtc_backend_get_usr(NULL) == NULL);
    hs_common_virtio_rtc_backend_set_usr(&backend, &mem_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rtc_backend_get_usr(&backend) == &mem_tag);
    hs_common_virtio_rtc_clock_info_t clocks[2];
    hs_common_virtio_rtc_clock_info_init(&clocks[0]);
    hs_common_virtio_rtc_clock_info_init(&clocks[1]);
    hs_common_virtio_rtc_backend_set_clocks(&backend, clocks, 2);
    const hs_common_virtio_rtc_clock_info_t *clocks_out = NULL;
    uint16_t num_clocks = 0;
    hs_common_virtio_rtc_backend_get_clocks(&backend, &clocks_out, &num_clocks);
    HS_VIRTIO_TEST_CHECK(clocks_out == clocks && num_clocks == 2);
    HS_VIRTIO_TEST_CHECK(backend.read_clock_snapshot == NULL &&
            backend.read_clock == NULL && backend.read_cross == NULL &&
            backend.cross_cap == NULL);
    hs_common_virtio_rtc_backend_set_clock_callbacks(&backend,
            hs_rtc_mock_snapshot, hs_rtc_mock_read, hs_rtc_mock_read_cross,
            hs_rtc_mock_cross_cap);
    decltype(hs_rtc_mock_snapshot) *snapshot = NULL;
    decltype(hs_rtc_mock_read) *read_clock = NULL;
    decltype(hs_rtc_mock_read_cross) *read_cross = NULL;
    decltype(hs_rtc_mock_cross_cap) *cross_cap = NULL;
    hs_common_virtio_rtc_backend_get_clock_callbacks(&backend, &snapshot, &read_clock,
            &read_cross, &cross_cap);
    HS_VIRTIO_TEST_CHECK(snapshot == hs_rtc_mock_snapshot);
    HS_VIRTIO_TEST_CHECK(read_clock == hs_rtc_mock_read);
    HS_VIRTIO_TEST_CHECK(read_cross == hs_rtc_mock_read_cross);
    HS_VIRTIO_TEST_CHECK(cross_cap == hs_rtc_mock_cross_cap);
    HS_VIRTIO_TEST_CHECK(backend.cancel == NULL && backend.suspend == NULL &&
            backend.deinit == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rtc_backend_get_usr(&backend) == &mem_tag);
    hs_common_virtio_rtc_backend_set_lifecycle(&backend, hs_rtc_mock_cancel,
            hs_rtc_mock_suspend, hs_rtc_mock_deinit);
    decltype(hs_rtc_mock_cancel) *cancel = NULL;
    decltype(hs_rtc_mock_suspend) *suspend = NULL;
    decltype(hs_rtc_mock_deinit) *deinit = NULL;
    hs_common_virtio_rtc_backend_get_lifecycle(&backend, &cancel, &suspend, &deinit);
    HS_VIRTIO_TEST_CHECK(cancel == hs_rtc_mock_cancel);
    HS_VIRTIO_TEST_CHECK(suspend == hs_rtc_mock_suspend);
    HS_VIRTIO_TEST_CHECK(deinit == hs_rtc_mock_deinit);
    HS_VIRTIO_TEST_CHECK(backend.read_clock == hs_rtc_mock_read);
    HS_VIRTIO_TEST_CHECK(backend.clocks == clocks && backend.num_clocks == 2);
    hs_common_virtio_rtc_backend_get_clocks(NULL, &clocks_out, &num_clocks);
    HS_VIRTIO_TEST_CHECK(clocks_out == NULL && num_clocks == 0);
    hs_common_virtio_rtc_backend_get_clock_callbacks(NULL, &snapshot, &read_clock,
            &read_cross, &cross_cap);
    HS_VIRTIO_TEST_CHECK(snapshot == NULL && read_clock == NULL &&
            read_cross == NULL && cross_cap == NULL);
    hs_common_virtio_rtc_backend_get_lifecycle(NULL, &cancel, &suspend, &deinit);
    HS_VIRTIO_TEST_CHECK(cancel == NULL && suspend == NULL && deinit == NULL);
    hs_common_virtio_rtc_backend_init(NULL);
    hs_common_virtio_rtc_backend_set_usr(NULL, NULL);
    hs_common_virtio_rtc_backend_set_clocks(NULL, NULL, 0);
    hs_common_virtio_rtc_backend_set_clock_callbacks(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_rtc_backend_set_lifecycle(NULL, NULL, NULL, NULL);
    hs_common_virtio_rtc_backend_get_clock_callbacks(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_rtc_backend_get_lifecycle(NULL, NULL, NULL, NULL);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
