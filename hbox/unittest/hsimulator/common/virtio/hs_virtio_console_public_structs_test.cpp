#include "hs_virtio_console_test_common.h"

static uint32_t g_tag = 0x1234u;

static bool test_port_cfg_helpers(void)
{
    hs_common_virtio_console_port_cfg_t cfg;
    memset(&cfg, 0xAA, sizeof(cfg));
    hs_common_virtio_console_port_cfg_init(&cfg);
    HS_VIRTIO_TEST_CHECK(cfg.cols == 0 && cfg.rows == 0 && cfg.name == NULL &&
                         cfg.name_len == 0 && cfg.is_console == 0 && cfg.exists == 0 &&
                         cfg.host_open == 0 && cfg.reserved == 0);

    uint16_t cols = 99, rows = 99;
    hs_common_virtio_console_port_cfg_get_size(&cfg, &cols, &rows);
    HS_VIRTIO_TEST_CHECK(cols == 0 && rows == 0);
    hs_common_virtio_console_port_cfg_set_size(&cfg, 120u, 40u);
    hs_common_virtio_console_port_cfg_get_size(&cfg, &cols, &rows);
    HS_VIRTIO_TEST_CHECK(cols == 120u && rows == 40u);
    HS_VIRTIO_TEST_CHECK(cfg.name == NULL && cfg.name_len == 0 &&
                         cfg.is_console == 0 && cfg.exists == 0 && cfg.host_open == 0);

    const char *name = NULL;
    uint8_t name_len = 99;
    hs_common_virtio_console_port_cfg_get_name(&cfg, &name, &name_len);
    HS_VIRTIO_TEST_CHECK(name == NULL && name_len == 0);
    static const char port_name[] = "console0";
    hs_common_virtio_console_port_cfg_set_name(&cfg, port_name, 8u);
    hs_common_virtio_console_port_cfg_get_name(&cfg, &name, &name_len);
    HS_VIRTIO_TEST_CHECK(name == port_name && name_len == 8u);
    HS_VIRTIO_TEST_CHECK(cfg.cols == 120u && cfg.rows == 40u &&
                         cfg.is_console == 0 && cfg.exists == 0 && cfg.host_open == 0);

    bool is_console = true, exists = true, host_open = true;
    hs_common_virtio_console_port_cfg_get_flags(&cfg, &is_console, &exists, &host_open);
    HS_VIRTIO_TEST_CHECK(!is_console && !exists && !host_open);
    hs_common_virtio_console_port_cfg_set_flags(&cfg, true, true, false);
    hs_common_virtio_console_port_cfg_get_flags(&cfg, &is_console, &exists, &host_open);
    HS_VIRTIO_TEST_CHECK(is_console && exists && !host_open);
    HS_VIRTIO_TEST_CHECK(cfg.cols == 120u && cfg.rows == 40u &&
                         cfg.name == port_name && cfg.name_len == 8u);

    hs_common_virtio_console_port_cfg_set_name(&cfg, NULL, 0u);
    hs_common_virtio_console_port_cfg_get_name(&cfg, &name, &name_len);
    HS_VIRTIO_TEST_CHECK(name == NULL && name_len == 0);
    HS_VIRTIO_TEST_CHECK(cfg.is_console == 1u && cfg.exists == 1u && cfg.host_open == 0);

    hs_common_virtio_console_port_cfg_set_name(&cfg, port_name, 8u);
    hs_common_virtio_console_port_cfg_set_name(&cfg, port_name,
            (uint8_t)(HS_COMMON_VIRTIO_CONSOLE_MAX_NAME + 1u));
    HS_VIRTIO_TEST_CHECK(cfg.name == NULL && cfg.name_len == 0);

    cols = 99;
    rows = 99;
    hs_common_virtio_console_port_cfg_get_size(NULL, &cols, &rows);
    HS_VIRTIO_TEST_CHECK(cols == 0 && rows == 0);
    name = port_name;
    name_len = 99;
    hs_common_virtio_console_port_cfg_get_name(NULL, &name, &name_len);
    HS_VIRTIO_TEST_CHECK(name == NULL && name_len == 0);
    is_console = true;
    exists = true;
    host_open = true;
    hs_common_virtio_console_port_cfg_get_flags(NULL, &is_console, &exists, &host_open);
    HS_VIRTIO_TEST_CHECK(!is_console && !exists && !host_open);
    hs_common_virtio_console_port_cfg_get_size(&cfg, NULL, NULL);
    hs_common_virtio_console_port_cfg_get_name(&cfg, NULL, NULL);
    hs_common_virtio_console_port_cfg_get_flags(&cfg, NULL, NULL, NULL);

    hs_common_virtio_console_port_cfg_init(NULL);
    hs_common_virtio_console_port_cfg_set_size(NULL, 1, 2);
    hs_common_virtio_console_port_cfg_set_name(NULL, port_name, 8);
    hs_common_virtio_console_port_cfg_set_flags(NULL, true, true, true);
    return true;
}

static bool test_params_helpers(void)
{
    hs_common_virtio_console_params_t params;
    memset(&params, 0xAA, sizeof(params));
    hs_common_virtio_console_params_init(&params);
    HS_VIRTIO_TEST_CHECK(params.features == 0 && params.cols == 80 && params.rows == 24 &&
                         params.max_nr_ports == 1 && params.cols_rows_valid == 1 &&
                         params.reserved == 0 && params.ports == NULL);

    uint16_t features = 0xFFFFu;
    hs_common_virtio_console_params_get_features(&params, &features);
    HS_VIRTIO_TEST_CHECK(features == 0);
    hs_common_virtio_console_params_set_features(&params, 0x5u);
    hs_common_virtio_console_params_get_features(&params, &features);
    HS_VIRTIO_TEST_CHECK(features == 0x5u);
    HS_VIRTIO_TEST_CHECK(params.cols == 80 && params.rows == 24 &&
                         params.max_nr_ports == 1 && params.ports == NULL);

    uint16_t cols = 0, rows = 0;
    bool valid = false;
    hs_common_virtio_console_params_get_size(&params, &cols, &rows, &valid);
    HS_VIRTIO_TEST_CHECK(cols == 80u && rows == 24u && valid);
    hs_common_virtio_console_params_set_size(&params, 100u, 50u);
    hs_common_virtio_console_params_get_size(&params, &cols, &rows, &valid);
    HS_VIRTIO_TEST_CHECK(cols == 100u && rows == 50u && valid);
    HS_VIRTIO_TEST_CHECK(params.features == 0x5u && params.max_nr_ports == 1 &&
                         params.ports == NULL);

    hs_common_virtio_console_port_cfg_t ports[2];
    for(uint32_t i = 0; i < 2u; i++)
    {
        hs_common_virtio_console_port_cfg_init(&ports[i]);
    }
    hs_common_virtio_console_port_cfg_set_size(&ports[0], 100u, 50u);
    const hs_common_virtio_console_port_cfg_t *out_ports = NULL;
    uint32_t max_nr_ports = 0;
    hs_common_virtio_console_params_get_ports(&params, &out_ports, &max_nr_ports);
    HS_VIRTIO_TEST_CHECK(out_ports == NULL && max_nr_ports == 1u);
    hs_common_virtio_console_params_set_ports(&params, ports, 2u);
    hs_common_virtio_console_params_get_ports(&params, &out_ports, &max_nr_ports);
    HS_VIRTIO_TEST_CHECK(out_ports == ports && max_nr_ports == 2u);
    HS_VIRTIO_TEST_CHECK(params.cols == 100u && params.rows == 50u &&
                         params.features == 0x5u && params.cols_rows_valid == 1u);

    hs_common_virtio_console_params_set_ports(&params, NULL, 4u);
    hs_common_virtio_console_params_get_ports(&params, &out_ports, &max_nr_ports);
    HS_VIRTIO_TEST_CHECK(out_ports == NULL && max_nr_ports == 0);
    HS_VIRTIO_TEST_CHECK(params.cols == 100u && params.rows == 50u &&
                         params.features == 0x5u);

    hs_common_virtio_console_params_get_features(NULL, &features);
    HS_VIRTIO_TEST_CHECK(features == 0);
    cols = 99;
    rows = 99;
    valid = true;
    hs_common_virtio_console_params_get_size(NULL, &cols, &rows, &valid);
    HS_VIRTIO_TEST_CHECK(cols == 0 && rows == 0 && !valid);
    out_ports = ports;
    max_nr_ports = 99;
    hs_common_virtio_console_params_get_ports(NULL, &out_ports, &max_nr_ports);
    HS_VIRTIO_TEST_CHECK(out_ports == NULL && max_nr_ports == 0);
    hs_common_virtio_console_params_get_features(&params, NULL);
    hs_common_virtio_console_params_get_size(&params, NULL, NULL, NULL);
    hs_common_virtio_console_params_get_ports(&params, NULL, NULL);

    hs_common_virtio_console_params_init(NULL);
    hs_common_virtio_console_params_set_features(NULL, 1);
    hs_common_virtio_console_params_set_size(NULL, 1, 2);
    hs_common_virtio_console_params_set_ports(NULL, ports, 2);
    return true;
}

static bool test_backend_helpers(void)
{
    hs_common_virtio_console_backend_t backend;
    memset(&backend, 0xAA, sizeof(backend));
    hs_common_virtio_console_backend_init(&backend);
    HS_VIRTIO_TEST_CHECK(backend.usr == NULL && backend.params.features == 0 &&
                         backend.params.cols == 80 && backend.params.rows == 24 &&
                         backend.params.max_nr_ports == 1 &&
                         backend.params.cols_rows_valid == 1 &&
                         backend.params.ports == NULL);
    HS_VIRTIO_TEST_CHECK(backend.emerg_write == NULL && backend.port_tx == NULL &&
                         backend.port_tx_cancel == NULL && backend.rx_poll == NULL &&
                         backend.rx_consume == NULL && backend.port_open == NULL &&
                         backend.port_ready == NULL && backend.port_removed == NULL &&
                         backend.queue_reset == NULL && backend.reset == NULL &&
                         backend.stop == NULL);

    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_backend_get_usr(&backend) == NULL);
    hs_common_virtio_console_backend_set_usr(&backend, &g_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_backend_get_usr(&backend) == &g_tag);
    HS_VIRTIO_TEST_CHECK(backend.params.max_nr_ports == 1);

    hs_common_virtio_console_port_cfg_t port;
    hs_common_virtio_console_port_cfg_init(&port);
    hs_common_virtio_console_port_cfg_set_size(&port, 80u, 25u);
    static const char port_name[] = "tty";
    hs_common_virtio_console_port_cfg_set_name(&port, port_name, 3u);
    hs_common_virtio_console_port_cfg_set_flags(&port, true, true, false);
    hs_common_virtio_console_params_t params;
    hs_common_virtio_console_params_init(&params);
    hs_common_virtio_console_params_set_features(&params, 0x1u);
    hs_common_virtio_console_params_set_size(&params, 80u, 25u);
    hs_common_virtio_console_params_set_ports(&params, &port, 1u);
    hs_common_virtio_console_backend_set_params(&backend, &params);
    hs_common_virtio_console_params_t out_params;
    hs_common_virtio_console_backend_get_params(&backend, &out_params);
    HS_VIRTIO_TEST_CHECK(out_params.features == 0x1u && out_params.cols == 80u &&
                         out_params.rows == 25u && out_params.max_nr_ports == 1u &&
                         out_params.ports == &port);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_backend_get_usr(&backend) == &g_tag &&
                         backend.emerg_write == NULL);
    hs_common_virtio_console_backend_set_params(&backend, NULL);
    hs_common_virtio_console_backend_get_params(&backend, &out_params);
    HS_VIRTIO_TEST_CHECK(out_params.features == 0 && out_params.cols == 80 &&
                         out_params.rows == 24 && out_params.max_nr_ports == 1 &&
                         out_params.ports == NULL);
    hs_common_virtio_console_backend_get_params(NULL, &out_params);
    HS_VIRTIO_TEST_CHECK(out_params.features == 0 && out_params.cols == 80 &&
                         out_params.rows == 24 && out_params.max_nr_ports == 1);

    void (*emerg_cb)(hs_common_virtio_console_t *, uint8_t) = NULL;
    void (*open_cb)(hs_common_virtio_console_t *, uint32_t, bool) = NULL;
    void (*ready_cb)(hs_common_virtio_console_t *, uint32_t) = NULL;
    void (*removed_cb)(hs_common_virtio_console_t *, uint32_t) = NULL;
    size_t (*tx_cb)(hs_common_virtio_console_t *, uint32_t, const uint8_t *, size_t,
            uint64_t, void *) = NULL;
    void (*cancel_cb)(hs_common_virtio_console_t *, uint64_t, void *) = NULL;
    int (*rx_poll_cb)(hs_common_virtio_console_t *, uint32_t, const uint8_t **,
            size_t *) = NULL;
    void (*consume_cb)(hs_common_virtio_console_t *, uint32_t, size_t) = NULL;
    void (*qreset_cb)(hs_common_virtio_console_t *, uint16_t) = NULL;
    void (*reset_cb)(hs_common_virtio_console_t *) = NULL;
    void (*stop_cb)(hs_common_virtio_console_t *) = NULL;

    hs_common_virtio_console_backend_get_event_callbacks(&backend, &emerg_cb, &open_cb,
            &ready_cb, &removed_cb);
    HS_VIRTIO_TEST_CHECK(emerg_cb == NULL && open_cb == NULL && ready_cb == NULL &&
                         removed_cb == NULL);
    hs_common_virtio_console_backend_get_tx_callbacks(&backend, &tx_cb, &cancel_cb);
    HS_VIRTIO_TEST_CHECK(tx_cb == NULL && cancel_cb == NULL);
    hs_common_virtio_console_backend_get_rx_callbacks(&backend, &rx_poll_cb, &consume_cb);
    HS_VIRTIO_TEST_CHECK(rx_poll_cb == NULL && consume_cb == NULL);
    hs_common_virtio_console_backend_get_lifecycle_callbacks(&backend, &qreset_cb,
            &reset_cb, &stop_cb);
    HS_VIRTIO_TEST_CHECK(qreset_cb == NULL && reset_cb == NULL && stop_cb == NULL);

    hs_common_virtio_console_backend_set_event_callbacks(&backend,
            hs_console_mock_emerg, hs_console_mock_port_open,
            hs_console_mock_port_ready, hs_console_mock_port_removed);
    hs_common_virtio_console_backend_get_event_callbacks(&backend, &emerg_cb, &open_cb,
            &ready_cb, &removed_cb);
    HS_VIRTIO_TEST_CHECK(emerg_cb == hs_console_mock_emerg &&
                         open_cb == hs_console_mock_port_open &&
                         ready_cb == hs_console_mock_port_ready &&
                         removed_cb == hs_console_mock_port_removed);
    HS_VIRTIO_TEST_CHECK(backend.port_tx == NULL && backend.rx_poll == NULL &&
                         backend.queue_reset == NULL && backend.stop == NULL);

    hs_common_virtio_console_backend_set_tx_callbacks(&backend,
            hs_console_mock_port_tx, hs_console_mock_tx_cancel);
    hs_common_virtio_console_backend_get_tx_callbacks(&backend, &tx_cb, &cancel_cb);
    HS_VIRTIO_TEST_CHECK(tx_cb == hs_console_mock_port_tx &&
                         cancel_cb == hs_console_mock_tx_cancel);
    HS_VIRTIO_TEST_CHECK(backend.emerg_write == hs_console_mock_emerg &&
                         backend.rx_poll == NULL && backend.reset == NULL);

    hs_common_virtio_console_backend_set_rx_callbacks(&backend,
            hs_console_mock_rx_poll, hs_console_mock_rx_consume);
    hs_common_virtio_console_backend_get_rx_callbacks(&backend, &rx_poll_cb, &consume_cb);
    HS_VIRTIO_TEST_CHECK(rx_poll_cb == hs_console_mock_rx_poll &&
                         consume_cb == hs_console_mock_rx_consume);
    HS_VIRTIO_TEST_CHECK(backend.port_tx == hs_console_mock_port_tx &&
                         backend.port_ready == hs_console_mock_port_ready &&
                         backend.queue_reset == NULL && backend.reset == NULL &&
                         backend.stop == NULL);

    hs_common_virtio_console_backend_set_lifecycle_callbacks(&backend,
            hs_console_mock_queue_reset, hs_console_mock_reset, hs_console_mock_stop);
    hs_common_virtio_console_backend_get_lifecycle_callbacks(&backend, &qreset_cb,
            &reset_cb, &stop_cb);
    HS_VIRTIO_TEST_CHECK(qreset_cb == hs_console_mock_queue_reset &&
                         reset_cb == hs_console_mock_reset &&
                         stop_cb == hs_console_mock_stop);
    HS_VIRTIO_TEST_CHECK(backend.rx_poll == hs_console_mock_rx_poll &&
                         backend.emerg_write == hs_console_mock_emerg &&
                         backend.port_tx_cancel == hs_console_mock_tx_cancel);

    hs_common_virtio_console_backend_set_event_callbacks(&backend, NULL, NULL, NULL, NULL);
    hs_common_virtio_console_backend_get_event_callbacks(&backend, &emerg_cb, &open_cb,
            &ready_cb, &removed_cb);
    HS_VIRTIO_TEST_CHECK(emerg_cb == NULL && open_cb == NULL && ready_cb == NULL &&
                         removed_cb == NULL);
    HS_VIRTIO_TEST_CHECK(backend.port_tx == hs_console_mock_port_tx &&
                         backend.stop == hs_console_mock_stop);

    HS_VIRTIO_TEST_CHECK(hs_common_virtio_console_backend_get_usr(NULL) == NULL);
    emerg_cb = hs_console_mock_emerg;
    open_cb = hs_console_mock_port_open;
    ready_cb = hs_console_mock_port_ready;
    removed_cb = hs_console_mock_port_removed;
    hs_common_virtio_console_backend_get_event_callbacks(NULL, &emerg_cb, &open_cb,
            &ready_cb, &removed_cb);
    HS_VIRTIO_TEST_CHECK(emerg_cb == NULL && open_cb == NULL && ready_cb == NULL &&
                         removed_cb == NULL);
    tx_cb = hs_console_mock_port_tx;
    cancel_cb = hs_console_mock_tx_cancel;
    hs_common_virtio_console_backend_get_tx_callbacks(NULL, &tx_cb, &cancel_cb);
    HS_VIRTIO_TEST_CHECK(tx_cb == NULL && cancel_cb == NULL);
    rx_poll_cb = hs_console_mock_rx_poll;
    consume_cb = hs_console_mock_rx_consume;
    hs_common_virtio_console_backend_get_rx_callbacks(NULL, &rx_poll_cb, &consume_cb);
    HS_VIRTIO_TEST_CHECK(rx_poll_cb == NULL && consume_cb == NULL);
    qreset_cb = hs_console_mock_queue_reset;
    reset_cb = hs_console_mock_reset;
    stop_cb = hs_console_mock_stop;
    hs_common_virtio_console_backend_get_lifecycle_callbacks(NULL, &qreset_cb,
            &reset_cb, &stop_cb);
    HS_VIRTIO_TEST_CHECK(qreset_cb == NULL && reset_cb == NULL && stop_cb == NULL);
    hs_common_virtio_console_backend_get_event_callbacks(&backend, NULL, NULL, NULL, NULL);
    hs_common_virtio_console_backend_get_tx_callbacks(&backend, NULL, NULL);
    hs_common_virtio_console_backend_get_rx_callbacks(&backend, NULL, NULL);
    hs_common_virtio_console_backend_get_lifecycle_callbacks(&backend, NULL, NULL,
            NULL);

    hs_common_virtio_console_backend_init(NULL);
    hs_common_virtio_console_backend_set_usr(NULL, &g_tag);
    hs_common_virtio_console_backend_set_params(NULL, &params);
    hs_common_virtio_console_backend_set_event_callbacks(NULL,
            hs_console_mock_emerg, hs_console_mock_port_open,
            hs_console_mock_port_ready, hs_console_mock_port_removed);
    hs_common_virtio_console_backend_set_tx_callbacks(NULL,
            hs_console_mock_port_tx, hs_console_mock_tx_cancel);
    hs_common_virtio_console_backend_set_rx_callbacks(NULL,
            hs_console_mock_rx_poll, hs_console_mock_rx_consume);
    hs_common_virtio_console_backend_set_lifecycle_callbacks(NULL,
            hs_console_mock_queue_reset, hs_console_mock_reset, hs_console_mock_stop);
    return true;
}

static bool test_runtime_helpers(void)
{
    hs_vt_env_t env;
    hs_vt_env_init(&env);
    hs_common_virtio_guest_mem_t mem = hs_vt_mem_get(&env.mem);
    hs_common_virtio_lock_t lock = hs_vt_lock_get(&env.lock);

    hs_common_virtio_console_runtime_t runtime;
    memset(&runtime, 0xAA, sizeof(runtime));
    hs_common_virtio_console_runtime_init(&runtime);
    HS_VIRTIO_TEST_CHECK(runtime.mem.read == NULL && runtime.mem.write == NULL &&
                         runtime.mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.lock.lock == NULL && runtime.lock.unlock == NULL &&
                         runtime.lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.irq == NULL && runtime.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_3);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 3u);
    HS_VIRTIO_TEST_CHECK(
            hs_common_virtio_console_runtime_get_transport_version(&runtime) == 3u);

    hs_common_virtio_console_runtime_set_transport_version(&runtime, 2u);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 2u);
    HS_VIRTIO_TEST_CHECK(
            hs_common_virtio_console_runtime_get_transport_version(&runtime) == 2u);
    HS_VIRTIO_TEST_CHECK(runtime.mem.read == NULL && runtime.irq == NULL);

    hs_common_virtio_console_runtime_set_io(&runtime, &mem, &lock,
            hs_virtio_test_irq_cb, &env.irq);
    hs_common_virtio_guest_mem_t out_mem;
    hs_common_virtio_lock_t out_lock;
    hs_common_virtio_irq_callback_t out_irq = NULL;
    void *out_irq_usr = NULL;
    hs_common_virtio_console_runtime_get_io(&runtime, &out_mem, &out_lock, &out_irq,
            &out_irq_usr);
    HS_VIRTIO_TEST_CHECK(out_mem.read == hs_virtio_test_mem_read_cb &&
                         out_mem.write == hs_virtio_test_mem_write_cb &&
                         out_mem.usr == &env.mem);
    HS_VIRTIO_TEST_CHECK(out_lock.lock == hs_virtio_test_lock_cb &&
                         out_lock.unlock == hs_virtio_test_unlock_cb &&
                         out_lock.usr == &env.lock);
    HS_VIRTIO_TEST_CHECK(out_irq == hs_virtio_test_irq_cb && out_irq_usr == &env.irq);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 2u);

    hs_common_virtio_console_runtime_set_transport_version(&runtime,
            HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 1u);
    HS_VIRTIO_TEST_CHECK(
            hs_common_virtio_console_runtime_get_transport_version(&runtime) == 1u);
    HS_VIRTIO_TEST_CHECK(runtime.mem.read == hs_virtio_test_mem_read_cb &&
                         runtime.mem.usr == &env.mem &&
                         runtime.lock.unlock == hs_virtio_test_unlock_cb &&
                         runtime.irq == hs_virtio_test_irq_cb &&
                         runtime.irq_usr == &env.irq);

    hs_common_virtio_console_runtime_set_io(&runtime, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(runtime.mem.read == NULL && runtime.mem.write == NULL &&
                         runtime.mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.lock.lock == NULL && runtime.lock.unlock == NULL &&
                         runtime.lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.irq == NULL && runtime.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 1u);

    hs_common_virtio_console_runtime_get_io(NULL, &out_mem, &out_lock, &out_irq,
            &out_irq_usr);
    HS_VIRTIO_TEST_CHECK(out_mem.read == NULL && out_mem.write == NULL &&
                         out_mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(out_lock.lock == NULL && out_lock.unlock == NULL &&
                         out_lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(out_irq == NULL && out_irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(
            hs_common_virtio_console_runtime_get_transport_version(NULL) == 0u);
    hs_common_virtio_console_runtime_get_io(&runtime, NULL, NULL, NULL, NULL);

    hs_common_virtio_console_runtime_init(NULL);
    hs_common_virtio_console_runtime_set_io(NULL, &mem, &lock, hs_virtio_test_irq_cb,
            &env.irq);
    hs_common_virtio_console_runtime_set_transport_version(NULL, 1u);
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(test_port_cfg_helpers());
    HS_VIRTIO_TEST_CHECK(test_params_helpers());
    HS_VIRTIO_TEST_CHECK(test_backend_helpers());
    HS_VIRTIO_TEST_CHECK(test_runtime_helpers());
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
