#include "hs_virtio_scsi_test_common.h"

static bool test_scsi_runtime(void)
{
    static int mem_tag;
    static int lock_tag;
    static int irq_tag;
    hs_common_virtio_scsi_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_scsi_runtime_init(&rt);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.mem.write == NULL &&
            rt.mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.lock.lock == NULL && rt.lock.unlock == NULL &&
            rt.lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_runtime_get_transport_version(&rt) ==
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
    hs_common_virtio_scsi_runtime_set_io(&rt, &mem, &lock,
            hs_virtio_test_irq_cb, &irq_tag);
    hs_common_virtio_guest_mem_t mem2;
    hs_common_virtio_lock_t lock2;
    hs_common_virtio_irq_callback_t irq2 = NULL;
    void *irq_usr2 = NULL;
    memset(&mem2, 0xa5, sizeof(mem2));
    memset(&lock2, 0xa5, sizeof(lock2));
    hs_common_virtio_scsi_runtime_get_io(&rt, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(memcmp(&mem2, &mem, sizeof(mem)) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(&lock2, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(irq2 == hs_virtio_test_irq_cb);
    HS_VIRTIO_TEST_CHECK(irq_usr2 == &irq_tag);
    hs_common_virtio_scsi_runtime_set_transport_version(&rt,
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(rt.mem.usr == &mem_tag);
    hs_common_virtio_scsi_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_scsi_runtime_get_io(NULL, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(mem2.read == NULL && lock2.lock == NULL &&
            irq2 == NULL && irq_usr2 == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_runtime_get_transport_version(NULL) == 0);
    hs_common_virtio_scsi_runtime_get_io(&rt, NULL, NULL, NULL, NULL);
    hs_common_virtio_scsi_runtime_init(NULL);
    hs_common_virtio_scsi_runtime_set_io(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_scsi_runtime_set_transport_version(NULL, 1);
    return true;
}

static bool test_scsi_backend(void)
{
    static int tag;
    hs_common_virtio_scsi_backend_config_t cfg;
    hs_common_virtio_scsi_backend_config_init(&cfg);
    hs_common_virtio_scsi_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_scsi_backend_init(&backend);
    hs_common_virtio_scsi_backend_t zero;
    memset(&zero, 0, sizeof(zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&backend, &zero, sizeof(backend)) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_backend_get_usr(NULL) == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_backend_get_config(NULL) == NULL);

    hs_common_virtio_scsi_backend_set_usr(&backend, &tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_backend_get_usr(&backend) == &tag);
    hs_common_virtio_scsi_backend_set_config(&backend, &cfg);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_backend_get_config(&backend) == &cfg);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_backend_get_usr(&backend) == &tag);
    hs_common_virtio_scsi_backend_set_config(&backend, NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_backend_get_config(&backend) == NULL);
    hs_common_virtio_scsi_backend_set_usr(&backend, NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scsi_backend_get_usr(&backend) == NULL);

    hs_common_virtio_scsi_backend_set_request_callbacks(&backend, hs_scsi_mock_submit);
    decltype(hs_scsi_mock_submit) *submit = NULL;
    hs_common_virtio_scsi_backend_get_request_callbacks(&backend, &submit);
    HS_VIRTIO_TEST_CHECK(submit == hs_scsi_mock_submit);
    HS_VIRTIO_TEST_CHECK(backend.tmf == NULL && backend.an == NULL &&
            backend.lun_info == NULL && backend.cancel == NULL &&
            backend.reset == NULL && backend.poll == NULL && backend.deinit == NULL);

    hs_common_virtio_scsi_backend_set_ctrl_callbacks(&backend,
            hs_scsi_mock_tmf, hs_scsi_mock_an);
    decltype(hs_scsi_mock_tmf) *tmf = NULL;
    decltype(hs_scsi_mock_an) *an = NULL;
    hs_common_virtio_scsi_backend_get_ctrl_callbacks(&backend, &tmf, &an);
    HS_VIRTIO_TEST_CHECK(tmf == hs_scsi_mock_tmf && an == hs_scsi_mock_an);
    HS_VIRTIO_TEST_CHECK(backend.submit == hs_scsi_mock_submit &&
            backend.lun_info == NULL && backend.cancel == NULL &&
            backend.reset == NULL && backend.poll == NULL && backend.deinit == NULL);

    hs_common_virtio_scsi_backend_set_lun_callbacks(&backend, hs_scsi_mock_lun_info);
    decltype(hs_scsi_mock_lun_info) *lun_info = NULL;
    hs_common_virtio_scsi_backend_get_lun_callbacks(&backend, &lun_info);
    HS_VIRTIO_TEST_CHECK(lun_info == hs_scsi_mock_lun_info);
    HS_VIRTIO_TEST_CHECK(backend.tmf == hs_scsi_mock_tmf && backend.an == hs_scsi_mock_an &&
            backend.cancel == NULL && backend.reset == NULL &&
            backend.poll == NULL && backend.deinit == NULL);

    hs_common_virtio_scsi_backend_set_async_callbacks(&backend,
            hs_scsi_mock_cancel, hs_scsi_mock_poll);
    decltype(hs_scsi_mock_cancel) *cancel = NULL;
    decltype(hs_scsi_mock_poll) *poll = NULL;
    hs_common_virtio_scsi_backend_get_async_callbacks(&backend, &cancel, &poll);
    HS_VIRTIO_TEST_CHECK(cancel == hs_scsi_mock_cancel && poll == hs_scsi_mock_poll);
    HS_VIRTIO_TEST_CHECK(backend.lun_info == hs_scsi_mock_lun_info &&
            backend.reset == NULL && backend.deinit == NULL);

    hs_common_virtio_scsi_backend_set_lifecycle_callbacks(&backend,
            hs_scsi_mock_reset, hs_scsi_mock_deinit);
    decltype(hs_scsi_mock_reset) *reset = NULL;
    decltype(hs_scsi_mock_deinit) *deinit = NULL;
    hs_common_virtio_scsi_backend_get_lifecycle_callbacks(&backend, &reset, &deinit);
    HS_VIRTIO_TEST_CHECK(reset == hs_scsi_mock_reset && deinit == hs_scsi_mock_deinit);
    HS_VIRTIO_TEST_CHECK(backend.cancel == hs_scsi_mock_cancel &&
            backend.poll == hs_scsi_mock_poll);

    hs_common_virtio_scsi_backend_get_request_callbacks(NULL, &submit);
    HS_VIRTIO_TEST_CHECK(submit == NULL);
    hs_common_virtio_scsi_backend_get_ctrl_callbacks(NULL, &tmf, &an);
    HS_VIRTIO_TEST_CHECK(tmf == NULL && an == NULL);
    hs_common_virtio_scsi_backend_get_lun_callbacks(NULL, &lun_info);
    HS_VIRTIO_TEST_CHECK(lun_info == NULL);
    hs_common_virtio_scsi_backend_get_async_callbacks(NULL, &cancel, &poll);
    HS_VIRTIO_TEST_CHECK(cancel == NULL && poll == NULL);
    hs_common_virtio_scsi_backend_get_lifecycle_callbacks(NULL, &reset, &deinit);
    HS_VIRTIO_TEST_CHECK(reset == NULL && deinit == NULL);
    hs_common_virtio_scsi_backend_get_request_callbacks(&backend, NULL);
    hs_common_virtio_scsi_backend_get_ctrl_callbacks(&backend, NULL, NULL);
    hs_common_virtio_scsi_backend_get_lun_callbacks(&backend, NULL);
    hs_common_virtio_scsi_backend_get_async_callbacks(&backend, NULL, NULL);
    hs_common_virtio_scsi_backend_get_lifecycle_callbacks(&backend, NULL, NULL);

    hs_common_virtio_scsi_backend_init(NULL);
    hs_common_virtio_scsi_backend_set_usr(NULL, NULL);
    hs_common_virtio_scsi_backend_set_config(NULL, NULL);
    hs_common_virtio_scsi_backend_set_request_callbacks(NULL, NULL);
    hs_common_virtio_scsi_backend_set_ctrl_callbacks(NULL, NULL, NULL);
    hs_common_virtio_scsi_backend_set_lun_callbacks(NULL, NULL);
    hs_common_virtio_scsi_backend_set_async_callbacks(NULL, NULL, NULL);
    hs_common_virtio_scsi_backend_set_lifecycle_callbacks(NULL, NULL, NULL);
    return true;
}

static bool test_scsi_config(void)
{
    hs_common_virtio_scsi_backend_config_t cfg;
    memset(&cfg, 0xa5, sizeof(cfg));
    hs_common_virtio_scsi_backend_config_init(&cfg);

    uint32_t num_queues = 0;
    uint32_t cmd_per_lun = 0;
    hs_common_virtio_scsi_backend_config_get_queues(&cfg, &num_queues, &cmd_per_lun);
    HS_VIRTIO_TEST_CHECK(num_queues == 2u && cmd_per_lun == 1u);
    uint32_t seg_max = 0;
    uint32_t max_sectors = 0;
    hs_common_virtio_scsi_backend_config_get_limits(&cfg, &seg_max, &max_sectors);
    HS_VIRTIO_TEST_CHECK(seg_max == 32u && max_sectors == 1024u);
    uint16_t max_channel = 0xffu;
    uint16_t max_target = 0;
    uint32_t max_lun = 0;
    hs_common_virtio_scsi_backend_config_get_addressing(&cfg,
            &max_channel, &max_target, &max_lun);
    HS_VIRTIO_TEST_CHECK(max_channel == 0u && max_target == 255u && max_lun == 16383u);
    uint8_t supports_inout = 0xffu;
    uint8_t supports_hotplug = 0xffu;
    uint8_t supports_change = 0xffu;
    uint8_t supports_t10_pi = 0xffu;
    hs_common_virtio_scsi_backend_config_get_features(&cfg,
            &supports_inout, &supports_hotplug, &supports_change, &supports_t10_pi);
    HS_VIRTIO_TEST_CHECK(supports_inout == 0u && supports_hotplug == 0u &&
            supports_change == 0u && supports_t10_pi == 0u);

    hs_common_virtio_scsi_backend_config_set_queues(&cfg, 4u, 8u);
    hs_common_virtio_scsi_backend_config_get_queues(&cfg, &num_queues, &cmd_per_lun);
    HS_VIRTIO_TEST_CHECK(num_queues == 4u && cmd_per_lun == 8u);
    hs_common_virtio_scsi_backend_config_get_limits(&cfg, &seg_max, &max_sectors);
    HS_VIRTIO_TEST_CHECK(seg_max == 32u && max_sectors == 1024u);
    hs_common_virtio_scsi_backend_config_get_addressing(&cfg,
            &max_channel, &max_target, &max_lun);
    HS_VIRTIO_TEST_CHECK(max_channel == 0u && max_target == 255u && max_lun == 16383u);

    hs_common_virtio_scsi_backend_config_set_limits(&cfg, 64u, 2048u);
    hs_common_virtio_scsi_backend_config_get_limits(&cfg, &seg_max, &max_sectors);
    HS_VIRTIO_TEST_CHECK(seg_max == 64u && max_sectors == 2048u);
    hs_common_virtio_scsi_backend_config_get_queues(&cfg, &num_queues, &cmd_per_lun);
    HS_VIRTIO_TEST_CHECK(num_queues == 4u && cmd_per_lun == 8u);

    hs_common_virtio_scsi_backend_config_set_addressing(&cfg, 1u, 7u, 63u);
    hs_common_virtio_scsi_backend_config_get_addressing(&cfg,
            &max_channel, &max_target, &max_lun);
    HS_VIRTIO_TEST_CHECK(max_channel == 1u && max_target == 7u && max_lun == 63u);
    hs_common_virtio_scsi_backend_config_get_limits(&cfg, &seg_max, &max_sectors);
    HS_VIRTIO_TEST_CHECK(seg_max == 64u && max_sectors == 2048u);

    hs_common_virtio_scsi_backend_config_set_features(&cfg, 1u, 1u, 1u, 1u);
    hs_common_virtio_scsi_backend_config_get_features(&cfg,
            &supports_inout, &supports_hotplug, &supports_change, &supports_t10_pi);
    HS_VIRTIO_TEST_CHECK(supports_inout == 1u && supports_hotplug == 1u &&
            supports_change == 1u && supports_t10_pi == 1u);
    hs_common_virtio_scsi_backend_config_get_queues(&cfg, &num_queues, &cmd_per_lun);
    HS_VIRTIO_TEST_CHECK(num_queues == 4u && cmd_per_lun == 8u);

    hs_common_virtio_scsi_backend_config_get_queues(NULL, &num_queues, &cmd_per_lun);
    HS_VIRTIO_TEST_CHECK(num_queues == 0u && cmd_per_lun == 0u);
    hs_common_virtio_scsi_backend_config_get_limits(NULL, &seg_max, &max_sectors);
    HS_VIRTIO_TEST_CHECK(seg_max == 0u && max_sectors == 0u);
    hs_common_virtio_scsi_backend_config_get_addressing(NULL,
            &max_channel, &max_target, &max_lun);
    HS_VIRTIO_TEST_CHECK(max_channel == 0u && max_target == 0u && max_lun == 0u);
    hs_common_virtio_scsi_backend_config_get_features(NULL,
            &supports_inout, &supports_hotplug, &supports_change, &supports_t10_pi);
    HS_VIRTIO_TEST_CHECK(supports_inout == 0u && supports_hotplug == 0u &&
            supports_change == 0u && supports_t10_pi == 0u);

    hs_common_virtio_scsi_backend_config_get_queues(&cfg, NULL, NULL);
    hs_common_virtio_scsi_backend_config_get_limits(&cfg, NULL, NULL);
    hs_common_virtio_scsi_backend_config_get_addressing(&cfg, NULL, NULL, NULL);
    hs_common_virtio_scsi_backend_config_get_features(&cfg, NULL, NULL, NULL, NULL);
    hs_common_virtio_scsi_backend_config_init(NULL);
    hs_common_virtio_scsi_backend_config_set_queues(NULL, 1, 1);
    hs_common_virtio_scsi_backend_config_set_limits(NULL, 1, 1);
    hs_common_virtio_scsi_backend_config_set_addressing(NULL, 1, 1, 1);
    hs_common_virtio_scsi_backend_config_set_features(NULL, 1, 1, 1, 1);
    return true;
}

static bool test_scsi_data_structs(void)
{
    hs_common_virtio_scsi_lun_info_t lun_info;
    memset(&lun_info, 0xa5, sizeof(lun_info));
    hs_common_virtio_scsi_lun_info_init(&lun_info);
    hs_common_virtio_scsi_lun_info_t zero_lun;
    memset(&zero_lun, 0, sizeof(zero_lun));
    HS_VIRTIO_TEST_CHECK(memcmp(&lun_info, &zero_lun, sizeof(lun_info)) == 0);
    hs_common_virtio_scsi_lun_info_set(&lun_info, 1u, 2u);
    uint8_t exists = 0;
    uint8_t inquiry_type = 0;
    hs_common_virtio_scsi_lun_info_get(&lun_info, &exists, &inquiry_type);
    HS_VIRTIO_TEST_CHECK(exists == 1u && inquiry_type == 2u);
    HS_VIRTIO_TEST_CHECK(lun_info.reserved[0] == 0u && lun_info.reserved[1] == 0u);
    hs_common_virtio_scsi_lun_info_get(NULL, &exists, &inquiry_type);
    HS_VIRTIO_TEST_CHECK(exists == 0u && inquiry_type == 0u);
    hs_common_virtio_scsi_lun_info_get(&lun_info, NULL, NULL);
    hs_common_virtio_scsi_lun_info_init(NULL);
    hs_common_virtio_scsi_lun_info_set(NULL, 1, 1);

    hs_common_virtio_scsi_cmd_result_t result;
    memset(&result, 0xa5, sizeof(result));
    hs_common_virtio_scsi_cmd_result_init(&result);
    hs_common_virtio_scsi_cmd_result_t zero_result;
    memset(&zero_result, 0, sizeof(zero_result));
    HS_VIRTIO_TEST_CHECK(memcmp(&result, &zero_result, sizeof(result)) == 0);
    hs_common_virtio_scsi_cmd_result_set(&result, 0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u);
    uint32_t sense_len = 0;
    uint32_t residual = 0;
    uint16_t status_qualifier = 0;
    uint8_t status = 0;
    uint8_t response = 0;
    uint32_t data_in_len = 0;
    hs_common_virtio_scsi_cmd_result_get(&result, &sense_len, &residual,
            &status_qualifier, &status, &response, &data_in_len);
    HS_VIRTIO_TEST_CHECK(sense_len == 0x11u && residual == 0x22u &&
            status_qualifier == 0x33u && status == 0x44u &&
            response == 0x55u && data_in_len == 0x66u);
    hs_common_virtio_scsi_cmd_result_get(NULL, &sense_len, &residual,
            &status_qualifier, &status, &response, &data_in_len);
    HS_VIRTIO_TEST_CHECK(sense_len == 0u && residual == 0u &&
            status_qualifier == 0u && status == 0u &&
            response == 0u && data_in_len == 0u);
    hs_common_virtio_scsi_cmd_result_get(&result, NULL, NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_scsi_cmd_result_init(NULL);
    hs_common_virtio_scsi_cmd_result_set(NULL, 1, 1, 1, 1, 1, 1);

    hs_common_virtio_scsi_req_view_t view;
    memset(&view, 0xa5, sizeof(view));
    hs_common_virtio_scsi_req_view_init(&view);
    hs_common_virtio_scsi_req_view_t zero_view;
    memset(&zero_view, 0, sizeof(zero_view));
    HS_VIRTIO_TEST_CHECK(memcmp(&view, &zero_view, sizeof(view)) == 0);
    const uint8_t lun[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    hs_common_virtio_scsi_req_view_set_header(&view, lun, 0x1122334455667788ULL,
            3u, 4u, 5u);
    uint8_t lun_out[8];
    memset(lun_out, 0xa5, sizeof(lun_out));
    uint64_t id = 0;
    uint8_t task_attr = 0;
    uint8_t prio = 0;
    uint8_t crn = 0;
    hs_common_virtio_scsi_req_view_get_header(&view, lun_out, &id,
            &task_attr, &prio, &crn);
    HS_VIRTIO_TEST_CHECK(memcmp(lun_out, lun, 8) == 0);
    HS_VIRTIO_TEST_CHECK(id == 0x1122334455667788ULL && task_attr == 3u &&
            prio == 4u && crn == 5u);
    uint32_t cdb_size = 0xffu;
    uint32_t sense_size = 0xffu;
    uint32_t readable_len = 0xffu;
    uint32_t writable_len = 0xffu;
    uint32_t legacy = 0xffu;
    hs_common_virtio_scsi_req_view_get_layout(&view, &cdb_size, &sense_size,
            &readable_len, &writable_len, &legacy);
    HS_VIRTIO_TEST_CHECK(cdb_size == 0u && sense_size == 0u &&
            readable_len == 0u && writable_len == 0u && legacy == 0u);

    hs_common_virtio_scsi_req_view_set_layout(&view, 16u, 32u, 128u, 64u, 1u);
    hs_common_virtio_scsi_req_view_get_layout(&view, &cdb_size, &sense_size,
            &readable_len, &writable_len, &legacy);
    HS_VIRTIO_TEST_CHECK(cdb_size == 16u && sense_size == 32u &&
            readable_len == 128u && writable_len == 64u && legacy == 1u);
    hs_common_virtio_scsi_req_view_get_header(&view, lun_out, &id,
            &task_attr, &prio, &crn);
    HS_VIRTIO_TEST_CHECK(id == 0x1122334455667788ULL && task_attr == 3u);

    uint32_t pi_bytesout = 0;
    uint32_t pi_bytesin = 0;
    uint32_t dataout_len = 0;
    uint32_t datain_len = 0;
    uint32_t bidirectional = 0;
    uint32_t dataout_offset = 0;
    uint32_t datain_offset = 0;
    hs_common_virtio_scsi_req_view_set_transfer(&view, 8u, 16u, 32u, 64u,
            1u, 100u, 200u);
    hs_common_virtio_scsi_req_view_get_transfer(&view, &pi_bytesout, &pi_bytesin,
            &dataout_len, &datain_len, &bidirectional, &dataout_offset, &datain_offset);
    HS_VIRTIO_TEST_CHECK(pi_bytesout == 8u && pi_bytesin == 16u &&
            dataout_len == 32u && datain_len == 64u && bidirectional == 1u &&
            dataout_offset == 100u && datain_offset == 200u);
    hs_common_virtio_scsi_req_view_get_layout(&view, &cdb_size, &sense_size,
            &readable_len, &writable_len, &legacy);
    HS_VIRTIO_TEST_CHECK(cdb_size == 16u && sense_size == 32u &&
            readable_len == 128u && writable_len == 64u && legacy == 1u);

    hs_common_virtio_scsi_req_view_get_header(NULL, lun_out, &id,
            &task_attr, &prio, &crn);
    for(uint32_t i = 0; i < 8; i++)
    {
        HS_VIRTIO_TEST_CHECK(lun_out[i] == 0u);
    }
    HS_VIRTIO_TEST_CHECK(id == 0u && task_attr == 0u && prio == 0u && crn == 0u);
    hs_common_virtio_scsi_req_view_get_layout(NULL, &cdb_size, &sense_size,
            &readable_len, &writable_len, &legacy);
    HS_VIRTIO_TEST_CHECK(cdb_size == 0u && sense_size == 0u &&
            readable_len == 0u && writable_len == 0u && legacy == 0u);
    hs_common_virtio_scsi_req_view_get_transfer(NULL, &pi_bytesout, &pi_bytesin,
            &dataout_len, &datain_len, &bidirectional, &dataout_offset, &datain_offset);
    HS_VIRTIO_TEST_CHECK(pi_bytesout == 0u && pi_bytesin == 0u &&
            dataout_len == 0u && datain_len == 0u && bidirectional == 0u &&
            dataout_offset == 0u && datain_offset == 0u);
    hs_common_virtio_scsi_req_view_get_header(&view, NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_scsi_req_view_get_layout(&view, NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_scsi_req_view_get_transfer(&view, NULL, NULL, NULL,
            NULL, NULL, NULL, NULL);
    hs_common_virtio_scsi_req_view_init(NULL);
    hs_common_virtio_scsi_req_view_set_header(NULL, lun, 0, 0, 0, 0);
    hs_common_virtio_scsi_req_view_set_layout(NULL, 0, 0, 0, 0, 0);
    hs_common_virtio_scsi_req_view_set_transfer(NULL, 0, 0, 0, 0, 0, 0, 0);

    hs_common_virtio_scsi_ctrl_view_t ctrl;
    memset(&ctrl, 0xa5, sizeof(ctrl));
    hs_common_virtio_scsi_ctrl_view_init(&ctrl);
    hs_common_virtio_scsi_ctrl_view_t zero_ctrl;
    memset(&zero_ctrl, 0, sizeof(zero_ctrl));
    HS_VIRTIO_TEST_CHECK(memcmp(&ctrl, &zero_ctrl, sizeof(ctrl)) == 0);
    hs_common_virtio_scsi_ctrl_view_set(&ctrl, HS_COMMON_VIRTIO_SCSI_T_TMF,
            HS_COMMON_VIRTIO_SCSI_TMF_ABORT_TASK, lun, 0xdeadbeefULL, 0u, 1u);
    uint32_t ctrl_type = 0;
    uint32_t ctrl_subtype = 0;
    uint64_t ctrl_id = 0;
    uint32_t event_requested = 0;
    uint32_t ctrl_legacy = 0;
    memset(lun_out, 0xa5, sizeof(lun_out));
    hs_common_virtio_scsi_ctrl_view_get(&ctrl, &ctrl_type, &ctrl_subtype,
            lun_out, &ctrl_id, &event_requested, &ctrl_legacy);
    HS_VIRTIO_TEST_CHECK(ctrl_type == HS_COMMON_VIRTIO_SCSI_T_TMF &&
            ctrl_subtype == HS_COMMON_VIRTIO_SCSI_TMF_ABORT_TASK &&
            memcmp(lun_out, lun, 8) == 0 && ctrl_id == 0xdeadbeefULL &&
            event_requested == 0u && ctrl_legacy == 1u);
    hs_common_virtio_scsi_ctrl_view_get(NULL, &ctrl_type, &ctrl_subtype,
            lun_out, &ctrl_id, &event_requested, &ctrl_legacy);
    for(uint32_t i = 0; i < 8; i++)
    {
        HS_VIRTIO_TEST_CHECK(lun_out[i] == 0u);
    }
    HS_VIRTIO_TEST_CHECK(ctrl_type == 0u && ctrl_subtype == 0u && ctrl_id == 0u &&
            event_requested == 0u && ctrl_legacy == 0u);
    hs_common_virtio_scsi_ctrl_view_get(&ctrl, NULL, NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_scsi_ctrl_view_init(NULL);
    hs_common_virtio_scsi_ctrl_view_set(NULL, 0, 0, NULL, 0, 0, 0);

    hs_common_virtio_scsi_event_t event;
    memset(&event, 0xa5, sizeof(event));
    hs_common_virtio_scsi_event_init(&event);
    hs_common_virtio_scsi_event_t zero_event;
    memset(&zero_event, 0, sizeof(zero_event));
    HS_VIRTIO_TEST_CHECK(memcmp(&event, &zero_event, sizeof(event)) == 0);
    hs_common_virtio_scsi_event_set(&event, HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET,
            lun, HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD);
    uint32_t event_type = 0xffu;
    uint32_t event_reason = 0xffu;
    memset(lun_out, 0xa5, sizeof(lun_out));
    hs_common_virtio_scsi_event_get(&event, &event_type, lun_out, &event_reason);
    HS_VIRTIO_TEST_CHECK(event_type == HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET &&
            memcmp(lun_out, lun, 8) == 0 &&
            event_reason == HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD);
    hs_common_virtio_scsi_event_get(NULL, &event_type, lun_out, &event_reason);
    for(uint32_t i = 0; i < 8; i++)
    {
        HS_VIRTIO_TEST_CHECK(lun_out[i] == 0u);
    }
    HS_VIRTIO_TEST_CHECK(event_type == 0u && event_reason == 0u);
    hs_common_virtio_scsi_event_get(&event, NULL, NULL, NULL);
    hs_common_virtio_scsi_event_init(NULL);
    hs_common_virtio_scsi_event_set(NULL, 0, NULL, 0);

    hs_common_virtio_scsi_subscription_t sub;
    memset(&sub, 0xa5, sizeof(sub));
    hs_common_virtio_scsi_subscription_init(&sub);
    hs_common_virtio_scsi_subscription_t zero_sub;
    memset(&zero_sub, 0, sizeof(zero_sub));
    HS_VIRTIO_TEST_CHECK(memcmp(&sub, &zero_sub, sizeof(sub)) == 0);
    hs_common_virtio_scsi_subscription_set(&sub, lun, 0x3u, 1u);
    uint32_t mask = 0;
    uint32_t valid = 0;
    memset(lun_out, 0xa5, sizeof(lun_out));
    hs_common_virtio_scsi_subscription_get(&sub, lun_out, &mask, &valid);
    HS_VIRTIO_TEST_CHECK(memcmp(lun_out, lun, 8) == 0 && mask == 0x3u && valid == 1u);
    hs_common_virtio_scsi_subscription_get(NULL, lun_out, &mask, &valid);
    for(uint32_t i = 0; i < 8; i++)
    {
        HS_VIRTIO_TEST_CHECK(lun_out[i] == 0u);
    }
    HS_VIRTIO_TEST_CHECK(mask == 0u && valid == 0u);
    hs_common_virtio_scsi_subscription_get(&sub, NULL, NULL, NULL);
    hs_common_virtio_scsi_subscription_init(NULL);
    hs_common_virtio_scsi_subscription_set(NULL, NULL, 0, 0);
    return true;
}

static bool run(void)
{
    if(!test_scsi_runtime()) return false;
    if(!test_scsi_backend()) return false;
    if(!test_scsi_config()) return false;
    if(!test_scsi_data_structs()) return false;
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
