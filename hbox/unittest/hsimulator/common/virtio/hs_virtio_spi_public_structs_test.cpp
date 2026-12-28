#include "hs_virtio_spi_test_common.h"

static bool dummy_read(hs_common_virtio_spi_req_ctx_t *ctx, uint64_t token,
        uint32_t generation, size_t off, uint8_t *data, size_t len)
{
    (void)ctx;
    (void)token;
    (void)generation;
    (void)off;
    (void)data;
    (void)len;
    return false;
}

static bool dummy_write(hs_common_virtio_spi_req_ctx_t *ctx, uint64_t token,
        uint32_t generation, size_t off, const uint8_t *data, size_t len)
{
    (void)ctx;
    (void)token;
    (void)generation;
    (void)off;
    (void)data;
    (void)len;
    return false;
}

static bool run(void)
{
    static int mem_tag;
    static int lock_tag;
    static int irq_tag;
    hs_common_virtio_spi_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_spi_runtime_init(&rt);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_spi_runtime_get_transport_version(&rt) ==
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
    hs_common_virtio_spi_runtime_set_io(&rt, &mem, &lock, hs_virtio_test_irq_cb,
            &irq_tag);
    hs_common_virtio_guest_mem_t mem2;
    hs_common_virtio_lock_t lock2;
    hs_common_virtio_irq_callback_t irq2 = NULL;
    void *irq_usr2 = NULL;
    hs_common_virtio_spi_runtime_get_io(&rt, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(memcmp(&mem2, &mem, sizeof(mem)) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(&lock2, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(irq2 == hs_virtio_test_irq_cb && irq_usr2 == &irq_tag);
    hs_common_virtio_spi_runtime_set_transport_version(&rt,
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_spi_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(rt.lock.usr == &lock_tag);
    hs_common_virtio_spi_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_spi_runtime_get_io(NULL, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(mem2.read == NULL && lock2.lock == NULL &&
            irq2 == NULL && irq_usr2 == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_spi_runtime_get_transport_version(NULL) == 0);
    hs_common_virtio_spi_runtime_init(NULL);
    hs_common_virtio_spi_runtime_set_io(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_spi_runtime_set_transport_version(NULL, 1);
    hs_common_virtio_spi_runtime_get_io(NULL, NULL, NULL, NULL, NULL);

    hs_common_virtio_spi_req_ctx_t ctx;
    memset(&ctx, 0, sizeof(ctx));
    hs_common_virtio_spi_buf_t buf;
    memset(&buf, 0xa5, sizeof(buf));
    hs_common_virtio_spi_buf_init(&buf);
    hs_common_virtio_spi_buf_t buf_zero;
    memset(&buf_zero, 0, sizeof(buf_zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&buf, &buf_zero, sizeof(buf)) == 0);
    hs_common_virtio_spi_buf_set_accessor(&buf, &ctx, 21, dummy_read, dummy_write);
    hs_common_virtio_spi_buf_set_kind(&buf, 2);
    hs_common_virtio_spi_req_ctx_t *ctx_out = NULL;
    size_t len_out = 0;
    decltype(dummy_read) *read_out = NULL;
    decltype(dummy_write) *write_out = NULL;
    hs_common_virtio_spi_buf_get_accessor(&buf, &ctx_out, &len_out, &read_out,
            &write_out);
    HS_VIRTIO_TEST_CHECK(ctx_out == &ctx && len_out == 21);
    HS_VIRTIO_TEST_CHECK(read_out == dummy_read && write_out == dummy_write);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_spi_buf_get_kind(&buf) == 2);
    hs_common_virtio_spi_buf_set_kind(&buf, 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_spi_buf_get_kind(&buf) == 1);
    hs_common_virtio_spi_buf_get_accessor(&buf, &ctx_out, &len_out, &read_out,
            &write_out);
    HS_VIRTIO_TEST_CHECK(ctx_out == &ctx && len_out == 21 && read_out == dummy_read);
    hs_common_virtio_spi_buf_get_accessor(NULL, &ctx_out, &len_out, &read_out,
            &write_out);
    HS_VIRTIO_TEST_CHECK(ctx_out == NULL && len_out == 0 &&
            read_out == NULL && write_out == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_spi_buf_get_kind(NULL) == 0);
    hs_common_virtio_spi_buf_init(NULL);
    hs_common_virtio_spi_buf_set_accessor(NULL, NULL, 0, NULL, NULL);
    hs_common_virtio_spi_buf_set_kind(NULL, 1);

    hs_common_virtio_spi_transfer_head_cfg_t head;
    memset(&head, 0xa5, sizeof(head));
    hs_common_virtio_spi_transfer_head_cfg_init(&head);
    hs_common_virtio_spi_transfer_head_cfg_set_chip_select(&head, 2, 1);
    uint8_t chip_select_id = 0;
    uint8_t cs_change = 0;
    hs_common_virtio_spi_transfer_head_cfg_get_chip_select(&head, &chip_select_id,
            &cs_change);
    HS_VIRTIO_TEST_CHECK(chip_select_id == 2 && cs_change == 1);
    hs_common_virtio_spi_transfer_head_cfg_set_format(&head, 16, 3, 2, 4);
    uint8_t bits_per_word = 0;
    uint32_t mode = 0;
    uint8_t tx_nbits = 0;
    uint8_t rx_nbits = 0;
    hs_common_virtio_spi_transfer_head_cfg_get_format(&head, &bits_per_word, &mode,
            &tx_nbits, &rx_nbits);
    HS_VIRTIO_TEST_CHECK(bits_per_word == 16 && mode == 3 &&
            tx_nbits == 2 && rx_nbits == 4);
    hs_common_virtio_spi_transfer_head_cfg_get_chip_select(&head, &chip_select_id,
            &cs_change);
    HS_VIRTIO_TEST_CHECK(chip_select_id == 2 && cs_change == 1);
    hs_common_virtio_spi_transfer_head_cfg_set_timing(&head, 1000000, 10, 20, 30, 40);
    uint32_t freq = 0, word_delay = 0, cs_setup = 0, cs_hold = 0, cs_inactive = 0;
    hs_common_virtio_spi_transfer_head_cfg_get_timing(&head, &freq, &word_delay,
            &cs_setup, &cs_hold, &cs_inactive);
    HS_VIRTIO_TEST_CHECK(freq == 1000000 && word_delay == 10 && cs_setup == 20 &&
            cs_hold == 30 && cs_inactive == 40);
    HS_VIRTIO_TEST_CHECK(head.bits_per_word == 16 && head.mode == 3);
    hs_common_virtio_spi_transfer_head_cfg_get_chip_select(NULL, &chip_select_id,
            &cs_change);
    HS_VIRTIO_TEST_CHECK(chip_select_id == 0 && cs_change == 0);
    hs_common_virtio_spi_transfer_head_cfg_get_format(NULL, &bits_per_word, &mode,
            &tx_nbits, &rx_nbits);
    HS_VIRTIO_TEST_CHECK(bits_per_word == 0 && mode == 0 && tx_nbits == 0 &&
            rx_nbits == 0);
    hs_common_virtio_spi_transfer_head_cfg_get_timing(NULL, &freq, &word_delay,
            &cs_setup, &cs_hold, &cs_inactive);
    HS_VIRTIO_TEST_CHECK(freq == 0 && word_delay == 0 && cs_setup == 0 &&
            cs_hold == 0 && cs_inactive == 0);
    hs_common_virtio_spi_transfer_head_cfg_init(NULL);
    hs_common_virtio_spi_transfer_head_cfg_set_chip_select(NULL, 1, 1);
    hs_common_virtio_spi_transfer_head_cfg_set_format(NULL, 1, 1, 1, 1);
    hs_common_virtio_spi_transfer_head_cfg_set_timing(NULL, 1, 1, 1, 1, 1);

    hs_common_virtio_spi_config_t config;
    memset(&config, 0xa5, sizeof(config));
    hs_common_virtio_spi_config_init(&config);
    hs_common_virtio_spi_config_t config_zero;
    memset(&config_zero, 0, sizeof(config_zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&config, &config_zero, sizeof(config)) == 0);
    hs_common_virtio_spi_config_set_chip_select(&config, 4, true);
    uint8_t cs_max = 0;
    bool cs_change_supported = false;
    hs_common_virtio_spi_config_get_chip_select(&config, &cs_max, &cs_change_supported);
    HS_VIRTIO_TEST_CHECK(cs_max == 4 && cs_change_supported);
    hs_common_virtio_spi_config_set_nbits(&config, 0x07, 0x03);
    uint8_t tx_sup = 0, rx_sup = 0;
    hs_common_virtio_spi_config_get_nbits(&config, &tx_sup, &rx_sup);
    HS_VIRTIO_TEST_CHECK(tx_sup == 0x07 && rx_sup == 0x03);
    hs_common_virtio_spi_config_get_chip_select(&config, &cs_max, &cs_change_supported);
    HS_VIRTIO_TEST_CHECK(cs_max == 4 && cs_change_supported);
    hs_common_virtio_spi_config_set_format(&config, 0x20, 0x7f);
    uint32_t bpw_mask = 0, mode_sup = 0;
    hs_common_virtio_spi_config_get_format(&config, &bpw_mask, &mode_sup);
    HS_VIRTIO_TEST_CHECK(bpw_mask == 0x20 && mode_sup == 0x7f);
    hs_common_virtio_spi_config_set_limits(&config, 1000000, 100, 200, 300, 400);
    uint32_t max_freq = 0, max_wd = 0, max_setup = 0, max_hold = 0, max_inactive = 0;
    hs_common_virtio_spi_config_get_limits(&config, &max_freq, &max_wd, &max_setup,
            &max_hold, &max_inactive);
    HS_VIRTIO_TEST_CHECK(max_freq == 1000000 && max_wd == 100 && max_setup == 200 &&
            max_hold == 300 && max_inactive == 400);
    HS_VIRTIO_TEST_CHECK(config.tx_nbits_supported == 0x07 &&
            config.bits_per_word_mask == 0x20 && config.cs_max_number == 4);
    hs_common_virtio_spi_config_get_chip_select(NULL, &cs_max, &cs_change_supported);
    HS_VIRTIO_TEST_CHECK(cs_max == 0 && !cs_change_supported);
    hs_common_virtio_spi_config_get_nbits(NULL, &tx_sup, &rx_sup);
    HS_VIRTIO_TEST_CHECK(tx_sup == 0 && rx_sup == 0);
    hs_common_virtio_spi_config_get_format(NULL, &bpw_mask, &mode_sup);
    HS_VIRTIO_TEST_CHECK(bpw_mask == 0 && mode_sup == 0);
    hs_common_virtio_spi_config_get_limits(NULL, &max_freq, &max_wd, &max_setup,
            &max_hold, &max_inactive);
    HS_VIRTIO_TEST_CHECK(max_freq == 0 && max_wd == 0 && max_setup == 0 &&
            max_hold == 0 && max_inactive == 0);
    hs_common_virtio_spi_config_init(NULL);
    hs_common_virtio_spi_config_set_chip_select(NULL, 1, true);
    hs_common_virtio_spi_config_set_nbits(NULL, 1, 1);
    hs_common_virtio_spi_config_set_format(NULL, 1, 1);
    hs_common_virtio_spi_config_set_limits(NULL, 1, 1, 1, 1, 1);

    hs_common_virtio_spi_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_spi_backend_init(&backend);
    hs_common_virtio_spi_backend_t bzero;
    memset(&bzero, 0, sizeof(bzero));
    HS_VIRTIO_TEST_CHECK(memcmp(&backend, &bzero, sizeof(backend)) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_spi_backend_get_usr(NULL) == NULL);
    hs_common_virtio_spi_backend_set_usr(&backend, &mem_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_spi_backend_get_usr(&backend) == &mem_tag);
    hs_common_virtio_spi_backend_set_config(&backend, &config);
    hs_common_virtio_spi_config_t config_out;
    hs_common_virtio_spi_backend_get_config(&backend, &config_out);
    HS_VIRTIO_TEST_CHECK(memcmp(&config_out, &config, sizeof(config)) == 0);
    hs_common_virtio_spi_backend_set_callbacks(&backend, hs_spi_mock_transfer);
    decltype(hs_spi_mock_transfer) *transfer = NULL;
    hs_common_virtio_spi_backend_get_callbacks(&backend, &transfer);
    HS_VIRTIO_TEST_CHECK(transfer == hs_spi_mock_transfer);
    HS_VIRTIO_TEST_CHECK(backend.cancel == NULL && backend.suspend == NULL &&
            backend.deinit == NULL);
    hs_common_virtio_spi_backend_set_lifecycle(&backend, hs_spi_mock_cancel,
            hs_spi_mock_suspend, hs_spi_mock_deinit);
    decltype(hs_spi_mock_cancel) *cancel = NULL;
    decltype(hs_spi_mock_suspend) *suspend = NULL;
    decltype(hs_spi_mock_deinit) *deinit = NULL;
    hs_common_virtio_spi_backend_get_lifecycle(&backend, &cancel, &suspend, &deinit);
    HS_VIRTIO_TEST_CHECK(cancel == hs_spi_mock_cancel);
    HS_VIRTIO_TEST_CHECK(suspend == hs_spi_mock_suspend);
    HS_VIRTIO_TEST_CHECK(deinit == hs_spi_mock_deinit);
    HS_VIRTIO_TEST_CHECK(backend.transfer == hs_spi_mock_transfer);
    HS_VIRTIO_TEST_CHECK(memcmp(&backend.config, &config, sizeof(config)) == 0);
    hs_common_virtio_spi_backend_set_config(&backend, NULL);
    HS_VIRTIO_TEST_CHECK(memcmp(&backend.config, &bzero.config, sizeof(config)) == 0 ||
            backend.config.cs_max_number == 0);
    hs_common_virtio_spi_backend_get_config(NULL, &config_out);
    HS_VIRTIO_TEST_CHECK(config_out.cs_max_number == 0 && config_out.max_freq_hz == 0);
    hs_common_virtio_spi_backend_get_callbacks(NULL, &transfer);
    HS_VIRTIO_TEST_CHECK(transfer == NULL);
    hs_common_virtio_spi_backend_get_lifecycle(NULL, &cancel, &suspend, &deinit);
    HS_VIRTIO_TEST_CHECK(cancel == NULL && suspend == NULL && deinit == NULL);
    hs_common_virtio_spi_backend_init(NULL);
    hs_common_virtio_spi_backend_set_usr(NULL, NULL);
    hs_common_virtio_spi_backend_set_config(NULL, NULL);
    hs_common_virtio_spi_backend_set_callbacks(NULL, NULL);
    hs_common_virtio_spi_backend_set_lifecycle(NULL, NULL, NULL, NULL);
    hs_common_virtio_spi_backend_get_callbacks(NULL, NULL);
    hs_common_virtio_spi_backend_get_lifecycle(NULL, NULL, NULL, NULL);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
