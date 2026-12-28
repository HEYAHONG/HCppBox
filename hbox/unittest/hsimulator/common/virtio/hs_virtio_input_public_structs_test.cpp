#include "hs_virtio_input_test_common.h"

static uint32_t g_tag = 0x1234u;

static bool test_event_helpers(void)
{
    hs_common_virtio_input_event_t ev;
    memset(&ev, 0xAA, sizeof(ev));
    hs_common_virtio_input_event_init(&ev);
    HS_VIRTIO_TEST_CHECK(ev.type == 0 && ev.code == 0 && ev.value == 0);

    uint16_t type = 99, code = 99;
    hs_common_virtio_input_event_get_type_code(&ev, &type, &code);
    HS_VIRTIO_TEST_CHECK(type == 0 && code == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_get_value(&ev) == 0);

    hs_common_virtio_input_event_set_type_code(&ev, 1u, 30u);
    hs_common_virtio_input_event_get_type_code(&ev, &type, &code);
    HS_VIRTIO_TEST_CHECK(type == 1u && code == 30u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_get_value(&ev) == 0);

    hs_common_virtio_input_event_set_value(&ev, 0xFFFFFFFFu);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_get_value(&ev) == 0xFFFFFFFFu);
    HS_VIRTIO_TEST_CHECK(ev.type == 1u && ev.code == 30u);

    type = 99;
    code = 99;
    hs_common_virtio_input_event_get_type_code(NULL, &type, &code);
    HS_VIRTIO_TEST_CHECK(type == 0 && code == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_event_get_value(NULL) == 0);
    hs_common_virtio_input_event_get_type_code(&ev, NULL, NULL);

    hs_common_virtio_input_event_init(NULL);
    hs_common_virtio_input_event_set_type_code(NULL, 1, 2);
    hs_common_virtio_input_event_set_value(NULL, 1);
    return true;
}

static bool test_cfg_entry_helpers(void)
{
    hs_common_virtio_input_cfg_entry_t entry;
    memset(&entry, 0xAA, sizeof(entry));
    hs_common_virtio_input_cfg_entry_init(&entry);
    HS_VIRTIO_TEST_CHECK(entry.select == 0 && entry.subsel == 0 && entry.size == 0);
    for(uint32_t i = 0; i < 128u; i++)
    {
        HS_VIRTIO_TEST_CHECK(entry.data[i] == 0);
    }

    uint8_t select = 99, subsel = 99;
    uint8_t data[128];
    uint8_t size = 99;
    hs_common_virtio_input_cfg_entry_get_key(&entry, &select, &subsel);
    HS_VIRTIO_TEST_CHECK(select == 0 && subsel == 0);
    memset(data, 0xAA, sizeof(data));
    hs_common_virtio_input_cfg_entry_get_data(&entry, data, &size);
    HS_VIRTIO_TEST_CHECK(size == 0);
    for(uint32_t i = 0; i < 128u; i++)
    {
        HS_VIRTIO_TEST_CHECK(data[i] == 0);
    }

    hs_common_virtio_input_cfg_entry_set_key(&entry,
            HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 1u);
    hs_common_virtio_input_cfg_entry_get_key(&entry, &select, &subsel);
    HS_VIRTIO_TEST_CHECK(select == HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME && subsel == 1u);
    HS_VIRTIO_TEST_CHECK(entry.size == 0 && entry.data[0] == 0);

    static const uint8_t short_data[3] = { 0x41u, 0x42u, 0x43u };
    memset(entry.data, 0xAA, sizeof(entry.data));
    entry.size = 99u;
    hs_common_virtio_input_cfg_entry_set_data(&entry, short_data, 3u);
    HS_VIRTIO_TEST_CHECK(entry.size == 3u && entry.data[0] == 0x41u &&
                         entry.data[1] == 0x42u && entry.data[2] == 0x43u);
    HS_VIRTIO_TEST_CHECK(entry.data[3] == 0 && entry.data[127] == 0);
    HS_VIRTIO_TEST_CHECK(entry.select == HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME &&
                         entry.subsel == 1u);

    memset(data, 0xAA, sizeof(data));
    size = 99;
    hs_common_virtio_input_cfg_entry_get_data(&entry, data, &size);
    HS_VIRTIO_TEST_CHECK(size == 3u && data[0] == 0x41u && data[1] == 0x42u &&
                         data[2] == 0x43u && data[3] == 0 && data[127] == 0);

    uint8_t full_data[128];
    for(uint32_t i = 0; i < 128u; i++)
    {
        full_data[i] = (uint8_t)(0x80u + i);
    }
    hs_common_virtio_input_cfg_entry_set_data(&entry, full_data, 200u);
    HS_VIRTIO_TEST_CHECK(entry.size == 128u && entry.data[0] == 0x80u &&
                         entry.data[127] == 0xFFu);
    memset(data, 0xAA, sizeof(data));
    size = 0;
    hs_common_virtio_input_cfg_entry_get_data(&entry, data, &size);
    HS_VIRTIO_TEST_CHECK(size == 128u && memcmp(data, full_data, 128u) == 0);

    hs_common_virtio_input_cfg_entry_set_data(&entry, NULL, 10u);
    HS_VIRTIO_TEST_CHECK(entry.size == 0 && entry.data[0] == 0 &&
                         entry.data[127] == 0);
    hs_common_virtio_input_cfg_entry_set_data(&entry, full_data, 0u);
    HS_VIRTIO_TEST_CHECK(entry.size == 0 && entry.data[0] == 0);
    HS_VIRTIO_TEST_CHECK(entry.select == HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME &&
                         entry.subsel == 1u);

    select = 99;
    subsel = 99;
    hs_common_virtio_input_cfg_entry_get_key(NULL, &select, &subsel);
    HS_VIRTIO_TEST_CHECK(select == 0 && subsel == 0);
    memset(data, 0xAA, sizeof(data));
    size = 99;
    hs_common_virtio_input_cfg_entry_get_data(NULL, data, &size);
    HS_VIRTIO_TEST_CHECK(size == 0);
    for(uint32_t i = 0; i < 128u; i++)
    {
        HS_VIRTIO_TEST_CHECK(data[i] == 0);
    }
    hs_common_virtio_input_cfg_entry_get_key(&entry, NULL, NULL);
    hs_common_virtio_input_cfg_entry_get_data(&entry, NULL, NULL);

    hs_common_virtio_input_cfg_entry_init(NULL);
    hs_common_virtio_input_cfg_entry_set_key(NULL, 1, 2);
    hs_common_virtio_input_cfg_entry_set_data(NULL, full_data, 4);
    return true;
}

static bool test_params_helpers(void)
{
    hs_common_virtio_input_params_t params;
    memset(&params, 0xAA, sizeof(params));
    hs_common_virtio_input_params_init(&params);
    HS_VIRTIO_TEST_CHECK(params.entries == NULL && params.entry_count == 0);

    const hs_common_virtio_input_cfg_entry_t *entries = NULL;
    uint32_t entry_count = 99;
    hs_common_virtio_input_params_get_entries(&params, &entries, &entry_count);
    HS_VIRTIO_TEST_CHECK(entries == NULL && entry_count == 0);

    hs_common_virtio_input_cfg_entry_t cfg_entries[2];
    hs_common_virtio_input_cfg_entry_init(&cfg_entries[0]);
    hs_common_virtio_input_cfg_entry_init(&cfg_entries[1]);
    hs_common_virtio_input_params_set_entries(&params, cfg_entries, 2u);
    hs_common_virtio_input_params_get_entries(&params, &entries, &entry_count);
    HS_VIRTIO_TEST_CHECK(entries == cfg_entries && entry_count == 2u);

    hs_common_virtio_input_params_set_entries(&params, NULL, 2u);
    hs_common_virtio_input_params_get_entries(&params, &entries, &entry_count);
    HS_VIRTIO_TEST_CHECK(entries == NULL && entry_count == 0);

    entries = cfg_entries;
    entry_count = 99;
    hs_common_virtio_input_params_get_entries(NULL, &entries, &entry_count);
    HS_VIRTIO_TEST_CHECK(entries == NULL && entry_count == 0);
    hs_common_virtio_input_params_get_entries(&params, NULL, NULL);

    hs_common_virtio_input_params_init(NULL);
    hs_common_virtio_input_params_set_entries(NULL, cfg_entries, 2u);
    return true;
}

static bool test_backend_helpers(void)
{
    hs_common_virtio_input_backend_t backend;
    memset(&backend, 0xAA, sizeof(backend));
    hs_common_virtio_input_backend_init(&backend);
    HS_VIRTIO_TEST_CHECK(backend.usr == NULL && backend.params.entries == NULL &&
                         backend.params.entry_count == 0);
    HS_VIRTIO_TEST_CHECK(backend.status == NULL && backend.active == NULL &&
                         backend.events_dropped == NULL && backend.queue_reset == NULL &&
                         backend.stop == NULL && backend.reset == NULL);

    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_backend_get_usr(&backend) == NULL);
    hs_common_virtio_input_backend_set_usr(&backend, &g_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_backend_get_usr(&backend) == &g_tag);
    HS_VIRTIO_TEST_CHECK(backend.params.entry_count == 0);

    hs_common_virtio_input_cfg_entry_t entries[2];
    hs_common_virtio_input_cfg_entry_init(&entries[0]);
    hs_common_virtio_input_cfg_entry_set_key(&entries[0],
            HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME, 0u);
    static const uint8_t name_data[4] = { 'k', 'b', 'd', 0 };
    hs_common_virtio_input_cfg_entry_set_data(&entries[0], name_data, 4u);
    hs_common_virtio_input_cfg_entry_init(&entries[1]);
    hs_common_virtio_input_params_t params;
    hs_common_virtio_input_params_init(&params);
    hs_common_virtio_input_params_set_entries(&params, entries, 2u);
    hs_common_virtio_input_backend_set_params(&backend, &params);
    hs_common_virtio_input_params_t out_params;
    hs_common_virtio_input_backend_get_params(&backend, &out_params);
    HS_VIRTIO_TEST_CHECK(out_params.entries == entries && out_params.entry_count == 2u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_backend_get_usr(&backend) == &g_tag &&
                         backend.status == NULL);
    hs_common_virtio_input_backend_set_params(&backend, NULL);
    hs_common_virtio_input_backend_get_params(&backend, &out_params);
    HS_VIRTIO_TEST_CHECK(out_params.entries == NULL && out_params.entry_count == 0);
    hs_common_virtio_input_backend_get_params(NULL, &out_params);
    HS_VIRTIO_TEST_CHECK(out_params.entries == NULL && out_params.entry_count == 0);

    void (*status_cb)(hs_common_virtio_input_t *,
            const hs_common_virtio_input_event_t *) = NULL;
    void (*dropped_cb)(hs_common_virtio_input_t *, uint32_t) = NULL;
    void (*active_cb)(hs_common_virtio_input_t *, bool) = NULL;
    void (*qreset_cb)(hs_common_virtio_input_t *, uint16_t) = NULL;
    void (*reset_cb)(hs_common_virtio_input_t *) = NULL;
    void (*stop_cb)(hs_common_virtio_input_t *) = NULL;

    hs_common_virtio_input_backend_get_event_callbacks(&backend, &status_cb,
            &dropped_cb);
    HS_VIRTIO_TEST_CHECK(status_cb == NULL && dropped_cb == NULL);
    hs_common_virtio_input_backend_get_active_callback(&backend, &active_cb);
    HS_VIRTIO_TEST_CHECK(active_cb == NULL);
    hs_common_virtio_input_backend_get_lifecycle_callbacks(&backend, &qreset_cb,
            &reset_cb, &stop_cb);
    HS_VIRTIO_TEST_CHECK(qreset_cb == NULL && reset_cb == NULL && stop_cb == NULL);

    hs_common_virtio_input_backend_set_event_callbacks(&backend,
            hs_input_mock_status, hs_input_mock_dropped);
    hs_common_virtio_input_backend_get_event_callbacks(&backend, &status_cb,
            &dropped_cb);
    HS_VIRTIO_TEST_CHECK(status_cb == hs_input_mock_status &&
                         dropped_cb == hs_input_mock_dropped);
    HS_VIRTIO_TEST_CHECK(backend.active == NULL && backend.queue_reset == NULL &&
                         backend.reset == NULL && backend.stop == NULL);

    hs_common_virtio_input_backend_set_active_callback(&backend,
            hs_input_mock_active);
    hs_common_virtio_input_backend_get_active_callback(&backend, &active_cb);
    HS_VIRTIO_TEST_CHECK(active_cb == hs_input_mock_active);
    HS_VIRTIO_TEST_CHECK(backend.status == hs_input_mock_status &&
                         backend.events_dropped == hs_input_mock_dropped &&
                         backend.queue_reset == NULL);

    hs_common_virtio_input_backend_set_lifecycle_callbacks(&backend,
            hs_input_mock_queue_reset, hs_input_mock_reset, hs_input_mock_stop);
    hs_common_virtio_input_backend_get_lifecycle_callbacks(&backend, &qreset_cb,
            &reset_cb, &stop_cb);
    HS_VIRTIO_TEST_CHECK(qreset_cb == hs_input_mock_queue_reset &&
                         reset_cb == hs_input_mock_reset &&
                         stop_cb == hs_input_mock_stop);
    HS_VIRTIO_TEST_CHECK(backend.active == hs_input_mock_active &&
                         backend.status == hs_input_mock_status &&
                         backend.events_dropped == hs_input_mock_dropped);

    hs_common_virtio_input_backend_set_event_callbacks(&backend, NULL, NULL);
    hs_common_virtio_input_backend_get_event_callbacks(&backend, &status_cb,
            &dropped_cb);
    HS_VIRTIO_TEST_CHECK(status_cb == NULL && dropped_cb == NULL);
    HS_VIRTIO_TEST_CHECK(backend.active == hs_input_mock_active &&
                         backend.queue_reset == hs_input_mock_queue_reset);

    HS_VIRTIO_TEST_CHECK(hs_common_virtio_input_backend_get_usr(NULL) == NULL);
    status_cb = hs_input_mock_status;
    dropped_cb = hs_input_mock_dropped;
    hs_common_virtio_input_backend_get_event_callbacks(NULL, &status_cb, &dropped_cb);
    HS_VIRTIO_TEST_CHECK(status_cb == NULL && dropped_cb == NULL);
    active_cb = hs_input_mock_active;
    hs_common_virtio_input_backend_get_active_callback(NULL, &active_cb);
    HS_VIRTIO_TEST_CHECK(active_cb == NULL);
    qreset_cb = hs_input_mock_queue_reset;
    reset_cb = hs_input_mock_reset;
    stop_cb = hs_input_mock_stop;
    hs_common_virtio_input_backend_get_lifecycle_callbacks(NULL, &qreset_cb,
            &reset_cb, &stop_cb);
    HS_VIRTIO_TEST_CHECK(qreset_cb == NULL && reset_cb == NULL && stop_cb == NULL);
    hs_common_virtio_input_backend_get_event_callbacks(&backend, NULL, NULL);
    hs_common_virtio_input_backend_get_active_callback(&backend, NULL);
    hs_common_virtio_input_backend_get_lifecycle_callbacks(&backend, NULL, NULL, NULL);

    hs_common_virtio_input_backend_init(NULL);
    hs_common_virtio_input_backend_set_usr(NULL, &g_tag);
    hs_common_virtio_input_backend_set_params(NULL, &params);
    hs_common_virtio_input_backend_set_event_callbacks(NULL,
            hs_input_mock_status, hs_input_mock_dropped);
    hs_common_virtio_input_backend_set_active_callback(NULL, hs_input_mock_active);
    hs_common_virtio_input_backend_set_lifecycle_callbacks(NULL,
            hs_input_mock_queue_reset, hs_input_mock_reset, hs_input_mock_stop);
    return true;
}

static bool test_runtime_helpers(void)
{
    hs_vt_env_t env;
    hs_vt_env_init(&env);
    hs_common_virtio_guest_mem_t mem = hs_vt_mem_get(&env.mem);
    hs_common_virtio_lock_t lock = hs_vt_lock_get(&env.lock);

    hs_common_virtio_input_runtime_t runtime;
    memset(&runtime, 0xAA, sizeof(runtime));
    hs_common_virtio_input_runtime_init(&runtime);
    HS_VIRTIO_TEST_CHECK(runtime.mem.read == NULL && runtime.mem.write == NULL &&
                         runtime.mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.lock.lock == NULL && runtime.lock.unlock == NULL &&
                         runtime.lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.irq == NULL && runtime.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_3);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 3u);
    HS_VIRTIO_TEST_CHECK(
            hs_common_virtio_input_runtime_get_transport_version(&runtime) == 3u);

    hs_common_virtio_input_runtime_set_transport_version(&runtime, 2u);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 2u);
    HS_VIRTIO_TEST_CHECK(
            hs_common_virtio_input_runtime_get_transport_version(&runtime) == 2u);
    HS_VIRTIO_TEST_CHECK(runtime.mem.read == NULL && runtime.irq == NULL);

    hs_common_virtio_input_runtime_set_io(&runtime, &mem, &lock,
            hs_virtio_test_irq_cb, &env.irq);
    hs_common_virtio_guest_mem_t out_mem;
    hs_common_virtio_lock_t out_lock;
    hs_common_virtio_irq_callback_t out_irq = NULL;
    void *out_irq_usr = NULL;
    hs_common_virtio_input_runtime_get_io(&runtime, &out_mem, &out_lock, &out_irq,
            &out_irq_usr);
    HS_VIRTIO_TEST_CHECK(out_mem.read == hs_virtio_test_mem_read_cb &&
                         out_mem.write == hs_virtio_test_mem_write_cb &&
                         out_mem.usr == &env.mem);
    HS_VIRTIO_TEST_CHECK(out_lock.lock == hs_virtio_test_lock_cb &&
                         out_lock.unlock == hs_virtio_test_unlock_cb &&
                         out_lock.usr == &env.lock);
    HS_VIRTIO_TEST_CHECK(out_irq == hs_virtio_test_irq_cb && out_irq_usr == &env.irq);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 2u);

    hs_common_virtio_input_runtime_set_transport_version(&runtime,
            HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 1u);
    HS_VIRTIO_TEST_CHECK(
            hs_common_virtio_input_runtime_get_transport_version(&runtime) == 1u);
    HS_VIRTIO_TEST_CHECK(runtime.mem.read == hs_virtio_test_mem_read_cb &&
                         runtime.mem.usr == &env.mem &&
                         runtime.lock.unlock == hs_virtio_test_unlock_cb &&
                         runtime.irq == hs_virtio_test_irq_cb &&
                         runtime.irq_usr == &env.irq);

    hs_common_virtio_input_runtime_set_io(&runtime, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(runtime.mem.read == NULL && runtime.mem.write == NULL &&
                         runtime.mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.lock.lock == NULL && runtime.lock.unlock == NULL &&
                         runtime.lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.irq == NULL && runtime.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 1u);

    hs_common_virtio_input_runtime_get_io(NULL, &out_mem, &out_lock, &out_irq,
            &out_irq_usr);
    HS_VIRTIO_TEST_CHECK(out_mem.read == NULL && out_mem.write == NULL &&
                         out_mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(out_lock.lock == NULL && out_lock.unlock == NULL &&
                         out_lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(out_irq == NULL && out_irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(
            hs_common_virtio_input_runtime_get_transport_version(NULL) == 0u);
    hs_common_virtio_input_runtime_get_io(&runtime, NULL, NULL, NULL, NULL);

    hs_common_virtio_input_runtime_init(NULL);
    hs_common_virtio_input_runtime_set_io(NULL, &mem, &lock, hs_virtio_test_irq_cb,
            &env.irq);
    hs_common_virtio_input_runtime_set_transport_version(NULL, 1u);
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(test_event_helpers());
    HS_VIRTIO_TEST_CHECK(test_cfg_entry_helpers());
    HS_VIRTIO_TEST_CHECK(test_params_helpers());
    HS_VIRTIO_TEST_CHECK(test_backend_helpers());
    HS_VIRTIO_TEST_CHECK(test_runtime_helpers());
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
