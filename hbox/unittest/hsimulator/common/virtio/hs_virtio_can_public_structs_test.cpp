#include "hs_virtio_can_test_common.h"

static bool run(void)
{
    static int mem_tag;
    static int lock_tag;
    static int irq_tag;
    hs_common_virtio_can_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_can_runtime_init(&rt);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_runtime_get_transport_version(&rt) ==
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
    hs_common_virtio_can_runtime_set_io(&rt, &mem, &lock, hs_virtio_test_irq_cb,
            &irq_tag);
    hs_common_virtio_guest_mem_t mem2;
    hs_common_virtio_lock_t lock2;
    hs_common_virtio_irq_callback_t irq2 = NULL;
    void *irq_usr2 = NULL;
    hs_common_virtio_can_runtime_get_io(&rt, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(memcmp(&mem2, &mem, sizeof(mem)) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(&lock2, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(irq2 == hs_virtio_test_irq_cb);
    HS_VIRTIO_TEST_CHECK(irq_usr2 == &irq_tag);
    hs_common_virtio_can_runtime_set_transport_version(&rt,
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(rt.lock.unlock == hs_virtio_test_unlock_cb);
    hs_common_virtio_can_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.unlock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_can_runtime_get_io(NULL, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(mem2.read == NULL && lock2.lock == NULL &&
            irq2 == NULL && irq_usr2 == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_runtime_get_transport_version(NULL) == 0);
    hs_common_virtio_can_runtime_init(NULL);
    hs_common_virtio_can_runtime_set_io(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_can_runtime_set_transport_version(NULL, 1);
    hs_common_virtio_can_runtime_get_io(NULL, NULL, NULL, NULL, NULL);

    hs_common_virtio_can_frame_t frame;
    memset(&frame, 0xa5, sizeof(frame));
    hs_common_virtio_can_frame_init(&frame);
    hs_common_virtio_can_frame_t frame_zero;
    memset(&frame_zero, 0, sizeof(frame_zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&frame, &frame_zero, sizeof(frame)) == 0);
    hs_common_virtio_can_frame_set_identifier(&frame, 0x1234567u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_frame_get_identifier(&frame) == 0x1234567u);
    hs_common_virtio_can_frame_set_flags(&frame, 0x6000u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_frame_get_flags(&frame) == 0x6000u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_frame_get_identifier(&frame) == 0x1234567u);
    hs_common_virtio_can_frame_set_length(&frame, 8, 0x5a);
    uint16_t length = 0;
    uint8_t classic_dlc = 0;
    hs_common_virtio_can_frame_get_length(&frame, &length, &classic_dlc);
    HS_VIRTIO_TEST_CHECK(length == 8 && classic_dlc == 0x5a);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_frame_get_flags(&frame) == 0x6000u);
    hs_common_virtio_can_frame_set_reserved(&frame, 0x33, 0x4455);
    uint8_t padding = 0;
    uint16_t priority = 0;
    hs_common_virtio_can_frame_get_reserved(&frame, &padding, &priority);
    HS_VIRTIO_TEST_CHECK(padding == 0x33 && priority == 0x4455);
    HS_VIRTIO_TEST_CHECK(frame.length == 8 && frame.reserved_classic_dlc == 0x5a);
    HS_VIRTIO_TEST_CHECK(frame.can_id == 0x1234567u && frame.flags == 0x6000u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_frame_get_identifier(NULL) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_frame_get_flags(NULL) == 0);
    hs_common_virtio_can_frame_get_length(NULL, &length, &classic_dlc);
    HS_VIRTIO_TEST_CHECK(length == 0 && classic_dlc == 0);
    hs_common_virtio_can_frame_get_reserved(NULL, &padding, &priority);
    HS_VIRTIO_TEST_CHECK(padding == 0 && priority == 0);
    hs_common_virtio_can_frame_init(NULL);
    hs_common_virtio_can_frame_set_identifier(NULL, 1);
    hs_common_virtio_can_frame_set_flags(NULL, 1);
    hs_common_virtio_can_frame_set_length(NULL, 1, 1);
    hs_common_virtio_can_frame_set_reserved(NULL, 1, 1);

    hs_common_virtio_can_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_can_backend_init(&backend);
    hs_common_virtio_can_backend_t zero;
    memset(&zero, 0, sizeof(zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&backend, &zero, sizeof(backend)) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_backend_get_usr(NULL) == NULL);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_can_backend_get_supports_classic(NULL));
    hs_common_virtio_can_backend_set_usr(&backend, &mem_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_backend_get_usr(&backend) == &mem_tag);
    hs_common_virtio_can_backend_set_capabilities(&backend, true, false, true, false);
    bool classic = false, fd = true, rtr = false, late = true;
    hs_common_virtio_can_backend_get_capabilities(&backend, &classic, &fd, &rtr, &late);
    HS_VIRTIO_TEST_CHECK(classic && !fd && rtr && !late);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_backend_get_supports_classic(&backend));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_can_backend_get_supports_fd(&backend));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_backend_get_supports_rtr(&backend));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_can_backend_get_supports_late_tx_ack(&backend));
    hs_common_virtio_can_backend_set_supports_fd(&backend, true);
    hs_common_virtio_can_backend_set_supports_late_tx_ack(&backend, true);
    hs_common_virtio_can_backend_get_capabilities(&backend, &classic, &fd, &rtr, &late);
    HS_VIRTIO_TEST_CHECK(classic && fd && rtr && late);
    hs_common_virtio_can_backend_set_io_callbacks(&backend, hs_can_mock_start,
            hs_can_mock_stop, hs_can_mock_transmit, hs_can_mock_receive);
    decltype(hs_can_mock_start) *start = NULL;
    decltype(hs_can_mock_stop) *stop = NULL;
    decltype(hs_can_mock_transmit) *transmit = NULL;
    decltype(hs_can_mock_receive) *receive = NULL;
    hs_common_virtio_can_backend_get_io_callbacks(&backend, &start, &stop, &transmit,
            &receive);
    HS_VIRTIO_TEST_CHECK(start == hs_can_mock_start);
    HS_VIRTIO_TEST_CHECK(stop == hs_can_mock_stop);
    HS_VIRTIO_TEST_CHECK(transmit == hs_can_mock_transmit);
    HS_VIRTIO_TEST_CHECK(receive == hs_can_mock_receive);
    HS_VIRTIO_TEST_CHECK(backend.cancel == NULL && backend.reset == NULL &&
            backend.suspend == NULL && backend.deinit == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_can_backend_get_usr(&backend) == &mem_tag);
    hs_common_virtio_can_backend_set_lifecycle(&backend, hs_can_mock_cancel,
            hs_can_mock_suspend, hs_can_mock_reset, hs_can_mock_deinit);
    decltype(hs_can_mock_cancel) *cancel = NULL;
    decltype(hs_can_mock_suspend) *suspend = NULL;
    decltype(hs_can_mock_reset) *reset = NULL;
    decltype(hs_can_mock_deinit) *deinit = NULL;
    hs_common_virtio_can_backend_get_lifecycle(&backend, &cancel, &suspend, &reset,
            &deinit);
    HS_VIRTIO_TEST_CHECK(cancel == hs_can_mock_cancel);
    HS_VIRTIO_TEST_CHECK(suspend == hs_can_mock_suspend);
    HS_VIRTIO_TEST_CHECK(reset == hs_can_mock_reset);
    HS_VIRTIO_TEST_CHECK(deinit == hs_can_mock_deinit);
    HS_VIRTIO_TEST_CHECK(backend.start == hs_can_mock_start);
    HS_VIRTIO_TEST_CHECK(backend.receive == hs_can_mock_receive);
    hs_common_virtio_can_backend_get_capabilities(NULL, &classic, &fd, &rtr, &late);
    HS_VIRTIO_TEST_CHECK(!classic && !fd && !rtr && !late);
    hs_common_virtio_can_backend_get_io_callbacks(NULL, &start, &stop, &transmit,
            &receive);
    HS_VIRTIO_TEST_CHECK(start == NULL && stop == NULL && transmit == NULL &&
            receive == NULL);
    hs_common_virtio_can_backend_get_lifecycle(NULL, &cancel, &suspend, &reset,
            &deinit);
    HS_VIRTIO_TEST_CHECK(cancel == NULL && suspend == NULL && reset == NULL &&
            deinit == NULL);
    hs_common_virtio_can_backend_init(NULL);
    hs_common_virtio_can_backend_set_usr(NULL, NULL);
    hs_common_virtio_can_backend_set_capabilities(NULL, true, true, true, true);
    hs_common_virtio_can_backend_set_io_callbacks(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_can_backend_set_lifecycle(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_can_backend_get_io_callbacks(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_can_backend_get_lifecycle(NULL, NULL, NULL, NULL, NULL);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
