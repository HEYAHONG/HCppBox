#include "hs_virtio_fs_test_common.h"

static bool test_fs_runtime(void)
{
    static int mem_tag;
    static int lock_tag;
    static int irq_tag;
    hs_common_virtio_fs_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_fs_runtime_init(&rt);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.mem.write == NULL &&
            rt.mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.lock.lock == NULL && rt.lock.unlock == NULL &&
            rt.lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_runtime_get_transport_version(&rt) ==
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
    hs_common_virtio_fs_runtime_set_io(&rt, &mem, &lock,
            hs_virtio_test_irq_cb, &irq_tag);
    hs_common_virtio_guest_mem_t mem2;
    hs_common_virtio_lock_t lock2;
    hs_common_virtio_irq_callback_t irq2 = NULL;
    void *irq_usr2 = NULL;
    memset(&mem2, 0xa5, sizeof(mem2));
    memset(&lock2, 0xa5, sizeof(lock2));
    hs_common_virtio_fs_runtime_get_io(&rt, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(memcmp(&mem2, &mem, sizeof(mem)) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(&lock2, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(irq2 == hs_virtio_test_irq_cb);
    HS_VIRTIO_TEST_CHECK(irq_usr2 == &irq_tag);
    hs_common_virtio_fs_runtime_set_transport_version(&rt,
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(rt.mem.usr == &mem_tag);
    hs_common_virtio_fs_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_fs_runtime_get_io(NULL, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(mem2.read == NULL && lock2.lock == NULL &&
            irq2 == NULL && irq_usr2 == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_runtime_get_transport_version(NULL) == 0);
    hs_common_virtio_fs_runtime_get_io(&rt, NULL, NULL, NULL, NULL);
    hs_common_virtio_fs_runtime_init(NULL);
    hs_common_virtio_fs_runtime_set_io(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_fs_runtime_set_transport_version(NULL, 1);
    return true;
}

static bool test_fs_backend(void)
{
    static int tag;
    hs_common_virtio_fs_backend_config_t cfg;
    hs_common_virtio_fs_backend_config_init(&cfg);
    hs_common_virtio_fs_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_fs_backend_init(&backend);
    hs_common_virtio_fs_backend_t zero;
    memset(&zero, 0, sizeof(zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&backend, &zero, sizeof(backend)) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_backend_get_usr(NULL) == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_backend_get_config(NULL) == NULL);

    hs_common_virtio_fs_backend_set_usr(&backend, &tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_backend_get_usr(&backend) == &tag);
    hs_common_virtio_fs_backend_set_config(&backend, &cfg);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_backend_get_config(&backend) == &cfg);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_backend_get_usr(&backend) == &tag);
    hs_common_virtio_fs_backend_set_config(&backend, NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_backend_get_config(&backend) == NULL);
    hs_common_virtio_fs_backend_set_usr(&backend, NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_backend_get_usr(&backend) == NULL);

    hs_common_virtio_fs_backend_set_request_callbacks(&backend, hs_fs_mock_submit);
    decltype(hs_fs_mock_submit) *submit = NULL;
    hs_common_virtio_fs_backend_get_request_callbacks(&backend, &submit);
    HS_VIRTIO_TEST_CHECK(submit == hs_fs_mock_submit);
    HS_VIRTIO_TEST_CHECK(backend.session_reset == NULL && backend.cancel == NULL &&
            backend.notify_poll == NULL && backend.notify_ack == NULL &&
            backend.poll == NULL && backend.reset == NULL && backend.deinit == NULL);

    hs_common_virtio_fs_backend_set_session_callbacks(&backend,
            hs_fs_mock_session_reset);
    decltype(hs_fs_mock_session_reset) *session_reset = NULL;
    hs_common_virtio_fs_backend_get_session_callbacks(&backend, &session_reset);
    HS_VIRTIO_TEST_CHECK(session_reset == hs_fs_mock_session_reset);
    HS_VIRTIO_TEST_CHECK(backend.submit == hs_fs_mock_submit);
    HS_VIRTIO_TEST_CHECK(backend.cancel == NULL && backend.notify_poll == NULL &&
            backend.notify_ack == NULL && backend.poll == NULL &&
            backend.reset == NULL && backend.deinit == NULL);

    hs_common_virtio_fs_backend_set_async_callbacks(&backend,
            hs_fs_mock_cancel, hs_fs_mock_poll);
    decltype(hs_fs_mock_cancel) *cancel = NULL;
    decltype(hs_fs_mock_poll) *poll = NULL;
    hs_common_virtio_fs_backend_get_async_callbacks(&backend, &cancel, &poll);
    HS_VIRTIO_TEST_CHECK(cancel == hs_fs_mock_cancel && poll == hs_fs_mock_poll);
    HS_VIRTIO_TEST_CHECK(backend.session_reset == hs_fs_mock_session_reset);
    HS_VIRTIO_TEST_CHECK(backend.notify_poll == NULL && backend.notify_ack == NULL &&
            backend.reset == NULL && backend.deinit == NULL);

    hs_common_virtio_fs_backend_set_notify_callbacks(&backend,
            hs_fs_mock_notify_poll, hs_fs_mock_notify_ack);
    decltype(hs_fs_mock_notify_poll) *notify_poll = NULL;
    decltype(hs_fs_mock_notify_ack) *notify_ack = NULL;
    hs_common_virtio_fs_backend_get_notify_callbacks(&backend,
            &notify_poll, &notify_ack);
    HS_VIRTIO_TEST_CHECK(notify_poll == hs_fs_mock_notify_poll);
    HS_VIRTIO_TEST_CHECK(notify_ack == hs_fs_mock_notify_ack);
    HS_VIRTIO_TEST_CHECK(backend.cancel == hs_fs_mock_cancel &&
            backend.poll == hs_fs_mock_poll);
    HS_VIRTIO_TEST_CHECK(backend.reset == NULL && backend.deinit == NULL);

    hs_common_virtio_fs_backend_set_lifecycle_callbacks(&backend,
            hs_fs_mock_reset, hs_fs_mock_deinit);
    decltype(hs_fs_mock_reset) *reset = NULL;
    decltype(hs_fs_mock_deinit) *deinit = NULL;
    hs_common_virtio_fs_backend_get_lifecycle_callbacks(&backend, &reset, &deinit);
    HS_VIRTIO_TEST_CHECK(reset == hs_fs_mock_reset && deinit == hs_fs_mock_deinit);
    HS_VIRTIO_TEST_CHECK(backend.notify_poll == hs_fs_mock_notify_poll &&
            backend.notify_ack == hs_fs_mock_notify_ack);

    hs_common_virtio_fs_backend_get_request_callbacks(NULL, &submit);
    HS_VIRTIO_TEST_CHECK(submit == NULL);
    hs_common_virtio_fs_backend_get_session_callbacks(NULL, &session_reset);
    HS_VIRTIO_TEST_CHECK(session_reset == NULL);
    hs_common_virtio_fs_backend_get_async_callbacks(NULL, &cancel, &poll);
    HS_VIRTIO_TEST_CHECK(cancel == NULL && poll == NULL);
    hs_common_virtio_fs_backend_get_notify_callbacks(NULL,
            &notify_poll, &notify_ack);
    HS_VIRTIO_TEST_CHECK(notify_poll == NULL && notify_ack == NULL);
    hs_common_virtio_fs_backend_get_lifecycle_callbacks(NULL, &reset, &deinit);
    HS_VIRTIO_TEST_CHECK(reset == NULL && deinit == NULL);
    hs_common_virtio_fs_backend_get_request_callbacks(&backend, NULL);
    hs_common_virtio_fs_backend_get_session_callbacks(&backend, NULL);
    hs_common_virtio_fs_backend_get_async_callbacks(&backend, NULL, NULL);
    hs_common_virtio_fs_backend_get_notify_callbacks(&backend, NULL, NULL);
    hs_common_virtio_fs_backend_get_lifecycle_callbacks(&backend, NULL, NULL);

    hs_common_virtio_fs_backend_init(NULL);
    hs_common_virtio_fs_backend_set_usr(NULL, NULL);
    hs_common_virtio_fs_backend_set_config(NULL, NULL);
    hs_common_virtio_fs_backend_set_request_callbacks(NULL, NULL);
    hs_common_virtio_fs_backend_set_session_callbacks(NULL, NULL);
    hs_common_virtio_fs_backend_set_async_callbacks(NULL, NULL, NULL);
    hs_common_virtio_fs_backend_set_notify_callbacks(NULL, NULL, NULL);
    hs_common_virtio_fs_backend_set_lifecycle_callbacks(NULL, NULL, NULL);
    return true;
}

static bool test_fs_config(void)
{
    hs_common_virtio_fs_backend_config_t cfg;
    memset(&cfg, 0xa5, sizeof(cfg));
    hs_common_virtio_fs_backend_config_init(&cfg);
    uint8_t tag[36];
    memset(tag, 0xa5, sizeof(tag));
    hs_common_virtio_fs_backend_config_get_tag(&cfg, tag);
    HS_VIRTIO_TEST_CHECK(memcmp(tag, "virtio-fs", 9) == 0);
    for(uint32_t i = 9; i < 36; i++)
    {
        HS_VIRTIO_TEST_CHECK(tag[i] == 0u);
    }
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_backend_config_get_queues(&cfg) == 1u);
    uint8_t supports_notification = 0xffu;
    uint32_t notify_buf_size = 0xffffffffu;
    hs_common_virtio_fs_backend_config_get_notification(&cfg,
            &supports_notification, &notify_buf_size);
    HS_VIRTIO_TEST_CHECK(supports_notification == 0u && notify_buf_size == 64u);

    uint8_t custom_tag[36];
    memset(custom_tag, 0, sizeof(custom_tag));
    memcpy(custom_tag, "custom-fs-tag", 13);
    hs_common_virtio_fs_backend_config_set_tag(&cfg, custom_tag);
    memset(tag, 0xa5, sizeof(tag));
    hs_common_virtio_fs_backend_config_get_tag(&cfg, tag);
    HS_VIRTIO_TEST_CHECK(memcmp(tag, custom_tag, sizeof(tag)) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_backend_config_get_queues(&cfg) == 1u);
    hs_common_virtio_fs_backend_config_get_notification(&cfg,
            &supports_notification, &notify_buf_size);
    HS_VIRTIO_TEST_CHECK(supports_notification == 0u && notify_buf_size == 64u);

    hs_common_virtio_fs_backend_config_set_queues(&cfg, 4u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_backend_config_get_queues(&cfg) == 4u);
    memset(tag, 0xa5, sizeof(tag));
    hs_common_virtio_fs_backend_config_get_tag(&cfg, tag);
    HS_VIRTIO_TEST_CHECK(memcmp(tag, custom_tag, sizeof(tag)) == 0);

    hs_common_virtio_fs_backend_config_set_notification(&cfg, 1u, 128u);
    hs_common_virtio_fs_backend_config_get_notification(&cfg,
            &supports_notification, &notify_buf_size);
    HS_VIRTIO_TEST_CHECK(supports_notification == 1u && notify_buf_size == 128u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_backend_config_get_queues(&cfg) == 4u);
    memset(tag, 0xa5, sizeof(tag));
    hs_common_virtio_fs_backend_config_get_tag(&cfg, tag);
    HS_VIRTIO_TEST_CHECK(memcmp(tag, custom_tag, sizeof(tag)) == 0);

    hs_common_virtio_fs_backend_config_set_tag(&cfg, NULL);
    memset(tag, 0xa5, sizeof(tag));
    hs_common_virtio_fs_backend_config_get_tag(&cfg, tag);
    for(uint32_t i = 0; i < 36; i++)
    {
        HS_VIRTIO_TEST_CHECK(tag[i] == 0u);
    }
    memset(tag, 0xa5, sizeof(tag));
    hs_common_virtio_fs_backend_config_get_tag(NULL, tag);
    for(uint32_t i = 0; i < 36; i++)
    {
        HS_VIRTIO_TEST_CHECK(tag[i] == 0u);
    }
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_fs_backend_config_get_queues(NULL) == 0u);
    hs_common_virtio_fs_backend_config_get_notification(NULL,
            &supports_notification, &notify_buf_size);
    HS_VIRTIO_TEST_CHECK(supports_notification == 0u && notify_buf_size == 0u);
    hs_common_virtio_fs_backend_config_get_tag(&cfg, NULL);
    hs_common_virtio_fs_backend_config_get_notification(&cfg, NULL, NULL);
    hs_common_virtio_fs_backend_config_init(NULL);
    hs_common_virtio_fs_backend_config_set_tag(NULL, custom_tag);
    hs_common_virtio_fs_backend_config_set_queues(NULL, 1);
    hs_common_virtio_fs_backend_config_set_notification(NULL, 1, 1);
    return true;
}

static bool test_fs_req_view(void)
{
    hs_common_virtio_fs_req_view_t view;
    memset(&view, 0xa5, sizeof(view));
    hs_common_virtio_fs_req_view_init(&view);
    hs_common_virtio_fs_req_view_t zero_view;
    memset(&zero_view, 0, sizeof(zero_view));
    HS_VIRTIO_TEST_CHECK(memcmp(&view, &zero_view, sizeof(view)) == 0);

    hs_common_virtio_fs_req_view_set_request(&view, HS_COMMON_VIRTIO_FS_FUSE_LOOKUP,
            0x1122334455667788ULL, 0x2000ULL, 1000u, 2000u, 3000u, 0x40u);
    uint32_t opcode = 0xffu;
    uint64_t unique = 0;
    uint64_t nodeid = 0;
    uint32_t uid = 0;
    uint32_t gid = 0;
    uint32_t pid = 0;
    uint16_t total_extlen = 0xffffu;
    hs_common_virtio_fs_req_view_get_request(&view, &opcode, &unique, &nodeid,
            &uid, &gid, &pid, &total_extlen);
    HS_VIRTIO_TEST_CHECK(opcode == HS_COMMON_VIRTIO_FS_FUSE_LOOKUP &&
            unique == 0x1122334455667788ULL && nodeid == 0x2000ULL &&
            uid == 1000u && gid == 2000u && pid == 3000u && total_extlen == 0x40u);
    uint32_t in_len = 0xffu;
    uint32_t datain_len = 0xffu;
    uint32_t writable_len = 0xffu;
    uint32_t payload_capacity = 0xffu;
    hs_common_virtio_fs_req_view_get_layout(&view, &in_len, &datain_len,
            &writable_len, &payload_capacity);
    HS_VIRTIO_TEST_CHECK(in_len == 0u && datain_len == 0u &&
            writable_len == 0u && payload_capacity == 0u);

    hs_common_virtio_fs_req_view_set_layout(&view, 16u, 32u, 64u, 128u);
    hs_common_virtio_fs_req_view_get_layout(&view, &in_len, &datain_len,
            &writable_len, &payload_capacity);
    HS_VIRTIO_TEST_CHECK(in_len == 16u && datain_len == 32u &&
            writable_len == 64u && payload_capacity == 128u);
    hs_common_virtio_fs_req_view_get_request(&view, &opcode, &unique, &nodeid,
            &uid, &gid, &pid, &total_extlen);
    HS_VIRTIO_TEST_CHECK(opcode == HS_COMMON_VIRTIO_FS_FUSE_LOOKUP &&
            unique == 0x1122334455667788ULL && total_extlen == 0x40u);

    uint32_t big_endian = 0;
    uint32_t is_init = 0;
    uint32_t from_hiprio = 0;
    uint32_t legacy = 0;
    hs_common_virtio_fs_req_view_set_flags(&view, 1u, 1u, 0u, 1u);
    hs_common_virtio_fs_req_view_get_flags(&view, &big_endian, &is_init,
            &from_hiprio, &legacy);
    HS_VIRTIO_TEST_CHECK(big_endian == 1u && is_init == 1u &&
            from_hiprio == 0u && legacy == 1u);
    hs_common_virtio_fs_req_view_get_layout(&view, &in_len, &datain_len,
            &writable_len, &payload_capacity);
    HS_VIRTIO_TEST_CHECK(in_len == 16u && datain_len == 32u &&
            writable_len == 64u && payload_capacity == 128u);

    uint32_t queue_index = 0;
    uint32_t queue_role = 0;
    hs_common_virtio_fs_req_view_set_queue(&view, 3u, HS_COMMON_VIRTIO_FS_ROLE_REQUEST);
    hs_common_virtio_fs_req_view_get_queue(&view, &queue_index, &queue_role);
    HS_VIRTIO_TEST_CHECK(queue_index == 3u &&
            queue_role == HS_COMMON_VIRTIO_FS_ROLE_REQUEST);
    hs_common_virtio_fs_req_view_get_flags(&view, &big_endian, &is_init,
            &from_hiprio, &legacy);
    HS_VIRTIO_TEST_CHECK(big_endian == 1u && is_init == 1u &&
            from_hiprio == 0u && legacy == 1u);

    hs_common_virtio_fs_req_view_get_request(NULL, &opcode, &unique, &nodeid,
            &uid, &gid, &pid, &total_extlen);
    HS_VIRTIO_TEST_CHECK(opcode == 0u && unique == 0u && nodeid == 0u &&
            uid == 0u && gid == 0u && pid == 0u && total_extlen == 0u);
    hs_common_virtio_fs_req_view_get_layout(NULL, &in_len, &datain_len,
            &writable_len, &payload_capacity);
    HS_VIRTIO_TEST_CHECK(in_len == 0u && datain_len == 0u &&
            writable_len == 0u && payload_capacity == 0u);
    hs_common_virtio_fs_req_view_get_flags(NULL, &big_endian, &is_init,
            &from_hiprio, &legacy);
    HS_VIRTIO_TEST_CHECK(big_endian == 0u && is_init == 0u &&
            from_hiprio == 0u && legacy == 0u);
    hs_common_virtio_fs_req_view_get_queue(NULL, &queue_index, &queue_role);
    HS_VIRTIO_TEST_CHECK(queue_index == 0u && queue_role == 0u);
    hs_common_virtio_fs_req_view_get_request(&view, NULL, NULL, NULL,
            NULL, NULL, NULL, NULL);
    hs_common_virtio_fs_req_view_get_layout(&view, NULL, NULL, NULL, NULL);
    hs_common_virtio_fs_req_view_get_flags(&view, NULL, NULL, NULL, NULL);
    hs_common_virtio_fs_req_view_get_queue(&view, NULL, NULL);
    hs_common_virtio_fs_req_view_init(NULL);
    hs_common_virtio_fs_req_view_set_request(NULL, 0, 0, 0, 0, 0, 0, 0);
    hs_common_virtio_fs_req_view_set_layout(NULL, 0, 0, 0, 0);
    hs_common_virtio_fs_req_view_set_flags(NULL, 0, 0, 0, 0);
    hs_common_virtio_fs_req_view_set_queue(NULL, 0, 0);
    return true;
}

static bool run(void)
{
    if(!test_fs_runtime()) return false;
    if(!test_fs_backend()) return false;
    if(!test_fs_config()) return false;
    if(!test_fs_req_view()) return false;
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
