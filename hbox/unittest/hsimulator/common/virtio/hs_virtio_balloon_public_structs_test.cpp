#include "hs_virtio_balloon_test_common.h"

static bool dummy_get(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
        uint32_t generation, uint16_t index, uint64_t *gpa, size_t *len)
{
    (void)ctx;
    (void)token;
    (void)generation;
    (void)index;
    (void)gpa;
    (void)len;
    return false;
}

static bool dummy_write(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
        uint32_t generation, uint16_t index, size_t off, const uint8_t *data,
        size_t len)
{
    (void)ctx;
    (void)token;
    (void)generation;
    (void)index;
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
    hs_common_virtio_balloon_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_balloon_runtime_init(&rt);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_runtime_get_transport_version(&rt) ==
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
    hs_common_virtio_balloon_runtime_set_io(&rt, &mem, &lock, hs_virtio_test_irq_cb,
            &irq_tag);
    hs_common_virtio_guest_mem_t mem2;
    hs_common_virtio_lock_t lock2;
    hs_common_virtio_irq_callback_t irq2 = NULL;
    void *irq_usr2 = NULL;
    hs_common_virtio_balloon_runtime_get_io(&rt, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(memcmp(&mem2, &mem, sizeof(mem)) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(&lock2, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(irq2 == hs_virtio_test_irq_cb && irq_usr2 == &irq_tag);
    hs_common_virtio_balloon_runtime_set_transport_version(&rt,
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(rt.mem.usr == &mem_tag);
    hs_common_virtio_balloon_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_balloon_runtime_get_io(NULL, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(mem2.read == NULL && lock2.lock == NULL &&
            irq2 == NULL && irq_usr2 == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_runtime_get_transport_version(NULL) == 0);
    hs_common_virtio_balloon_runtime_init(NULL);
    hs_common_virtio_balloon_runtime_set_io(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_balloon_runtime_set_transport_version(NULL, 1);
    hs_common_virtio_balloon_runtime_get_io(NULL, NULL, NULL, NULL, NULL);

    hs_common_virtio_balloon_page_ctx_t page_ctx;
    memset(&page_ctx, 0, sizeof(page_ctx));
    hs_common_virtio_balloon_pages_t pages;
    memset(&pages, 0xa5, sizeof(pages));
    hs_common_virtio_balloon_pages_init(&pages);
    hs_common_virtio_balloon_pages_t pages_zero;
    memset(&pages_zero, 0, sizeof(pages_zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&pages, &pages_zero, sizeof(pages)) == 0);
    hs_common_virtio_balloon_pages_set_accessor(&pages, &page_ctx, 3, dummy_get,
            dummy_write);
    hs_common_virtio_balloon_page_ctx_t *page_ctx_out = NULL;
    uint16_t page_count = 0;
    decltype(dummy_get) *get_out = NULL;
    decltype(dummy_write) *write_out = NULL;
    hs_common_virtio_balloon_pages_get_accessor(&pages, &page_ctx_out, &page_count,
            &get_out, &write_out);
    HS_VIRTIO_TEST_CHECK(page_ctx_out == &page_ctx && page_count == 3);
    HS_VIRTIO_TEST_CHECK(get_out == dummy_get && write_out == dummy_write);
    hs_common_virtio_balloon_pages_get_accessor(NULL, &page_ctx_out, &page_count,
            &get_out, &write_out);
    HS_VIRTIO_TEST_CHECK(page_ctx_out == NULL && page_count == 0 &&
            get_out == NULL && write_out == NULL);
    hs_common_virtio_balloon_pages_init(NULL);
    hs_common_virtio_balloon_pages_set_accessor(NULL, NULL, 0, NULL, NULL);
    hs_common_virtio_balloon_pages_get_accessor(NULL, NULL, NULL, NULL, NULL);

    hs_common_virtio_balloon_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_balloon_backend_init(&backend);
    hs_common_virtio_balloon_backend_t zero;
    memset(&zero, 0, sizeof(zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&backend, &zero, sizeof(backend)) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_backend_get_usr(NULL) == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_backend_get_feature_capabilities(NULL) == 0);
    hs_common_virtio_balloon_backend_set_usr(&backend, &mem_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_backend_get_usr(&backend) == &mem_tag);
    hs_common_virtio_balloon_backend_set_policy(&backend, 0x3fu, true, true);
    uint32_t caps = 0;
    bool must_tell = false;
    bool reporting_poison = false;
    hs_common_virtio_balloon_backend_get_policy(&backend, &caps, &must_tell,
            &reporting_poison);
    HS_VIRTIO_TEST_CHECK(caps == 0x3fu && must_tell && reporting_poison);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_backend_get_feature_capabilities(&backend) ==
            0x3fu);
    hs_common_virtio_balloon_backend_set_feature_capabilities(&backend, 0x01u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_backend_get_feature_capabilities(&backend) ==
            0x01u);
    hs_common_virtio_balloon_backend_get_policy(&backend, &caps, &must_tell,
            &reporting_poison);
    HS_VIRTIO_TEST_CHECK(caps == 0x01u && must_tell && reporting_poison);
    hs_common_virtio_balloon_backend_set_page_callbacks(&backend,
            hs_balloon_mock_inflate_pfn, hs_balloon_mock_deflate_pfn);
    decltype(hs_balloon_mock_inflate_pfn) *inflate = NULL;
    decltype(hs_balloon_mock_deflate_pfn) *deflate = NULL;
    hs_common_virtio_balloon_backend_get_page_callbacks(&backend, &inflate, &deflate);
    HS_VIRTIO_TEST_CHECK(inflate == hs_balloon_mock_inflate_pfn);
    HS_VIRTIO_TEST_CHECK(deflate == hs_balloon_mock_deflate_pfn);
    HS_VIRTIO_TEST_CHECK(backend.stats_begin == NULL && backend.hint_pages == NULL &&
            backend.suspend == NULL);
    hs_common_virtio_balloon_backend_set_stats_callbacks(&backend,
            hs_balloon_mock_stats_begin, hs_balloon_mock_stats_tag,
            hs_balloon_mock_stats_commit, hs_balloon_mock_stats_poll,
            hs_balloon_mock_stats_reset);
    decltype(hs_balloon_mock_stats_begin) *stats_begin = NULL;
    decltype(hs_balloon_mock_stats_tag) *stats_tag = NULL;
    decltype(hs_balloon_mock_stats_commit) *stats_commit = NULL;
    decltype(hs_balloon_mock_stats_poll) *stats_poll = NULL;
    decltype(hs_balloon_mock_stats_reset) *stats_reset = NULL;
    hs_common_virtio_balloon_backend_get_stats_callbacks(&backend, &stats_begin,
            &stats_tag, &stats_commit, &stats_poll, &stats_reset);
    HS_VIRTIO_TEST_CHECK(stats_begin == hs_balloon_mock_stats_begin);
    HS_VIRTIO_TEST_CHECK(stats_tag == hs_balloon_mock_stats_tag);
    HS_VIRTIO_TEST_CHECK(stats_commit == hs_balloon_mock_stats_commit);
    HS_VIRTIO_TEST_CHECK(stats_poll == hs_balloon_mock_stats_poll);
    HS_VIRTIO_TEST_CHECK(stats_reset == hs_balloon_mock_stats_reset);
    HS_VIRTIO_TEST_CHECK(backend.inflate_pfn == hs_balloon_mock_inflate_pfn);
    HS_VIRTIO_TEST_CHECK(backend.deflate_pfn == hs_balloon_mock_deflate_pfn);
    hs_common_virtio_balloon_backend_set_request_callbacks(&backend,
            hs_balloon_mock_hint, hs_balloon_mock_report, hs_balloon_mock_cancel);
    decltype(hs_balloon_mock_hint) *hint_pages = NULL;
    decltype(hs_balloon_mock_report) *report_pages = NULL;
    decltype(hs_balloon_mock_cancel) *cancel = NULL;
    hs_common_virtio_balloon_backend_get_request_callbacks(&backend, &hint_pages,
            &report_pages, &cancel);
    HS_VIRTIO_TEST_CHECK(hint_pages == hs_balloon_mock_hint);
    HS_VIRTIO_TEST_CHECK(report_pages == hs_balloon_mock_report);
    HS_VIRTIO_TEST_CHECK(cancel == hs_balloon_mock_cancel);
    HS_VIRTIO_TEST_CHECK(backend.stats_begin == hs_balloon_mock_stats_begin &&
            backend.inflate_pfn == hs_balloon_mock_inflate_pfn);
    hs_common_virtio_balloon_backend_set_config_callbacks(&backend,
            hs_balloon_mock_actual_changed, hs_balloon_mock_poison_changed);
    decltype(hs_balloon_mock_actual_changed) *actual_changed = NULL;
    decltype(hs_balloon_mock_poison_changed) *poison_changed = NULL;
    hs_common_virtio_balloon_backend_get_config_callbacks(&backend, &actual_changed,
            &poison_changed);
    HS_VIRTIO_TEST_CHECK(actual_changed == hs_balloon_mock_actual_changed);
    HS_VIRTIO_TEST_CHECK(poison_changed == hs_balloon_mock_poison_changed);
    HS_VIRTIO_TEST_CHECK(backend.hint_pages == hs_balloon_mock_hint);
    hs_common_virtio_balloon_backend_set_lifecycle(&backend,
            hs_balloon_mock_suspend, hs_balloon_mock_reset,
            hs_balloon_mock_deinit);
    decltype(hs_balloon_mock_suspend) *suspend = NULL;
    decltype(hs_balloon_mock_reset) *reset = NULL;
    decltype(hs_balloon_mock_deinit) *deinit = NULL;
    hs_common_virtio_balloon_backend_get_lifecycle(&backend, &suspend, &reset, &deinit);
    HS_VIRTIO_TEST_CHECK(suspend == hs_balloon_mock_suspend);
    HS_VIRTIO_TEST_CHECK(reset == hs_balloon_mock_reset);
    HS_VIRTIO_TEST_CHECK(deinit == hs_balloon_mock_deinit);
    HS_VIRTIO_TEST_CHECK(backend.actual_changed == hs_balloon_mock_actual_changed);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_balloon_backend_get_usr(&backend) == &mem_tag);
    hs_common_virtio_balloon_backend_get_policy(NULL, &caps, &must_tell,
            &reporting_poison);
    HS_VIRTIO_TEST_CHECK(caps == 0 && !must_tell && !reporting_poison);
    hs_common_virtio_balloon_backend_get_page_callbacks(NULL, &inflate, &deflate);
    HS_VIRTIO_TEST_CHECK(inflate == NULL && deflate == NULL);
    hs_common_virtio_balloon_backend_get_stats_callbacks(NULL, &stats_begin,
            &stats_tag, &stats_commit, &stats_poll, &stats_reset);
    HS_VIRTIO_TEST_CHECK(stats_begin == NULL && stats_tag == NULL &&
            stats_commit == NULL && stats_poll == NULL && stats_reset == NULL);
    hs_common_virtio_balloon_backend_get_request_callbacks(NULL, &hint_pages,
            &report_pages, &cancel);
    HS_VIRTIO_TEST_CHECK(hint_pages == NULL && report_pages == NULL && cancel == NULL);
    hs_common_virtio_balloon_backend_get_config_callbacks(NULL, &actual_changed,
            &poison_changed);
    HS_VIRTIO_TEST_CHECK(actual_changed == NULL && poison_changed == NULL);
    hs_common_virtio_balloon_backend_get_lifecycle(NULL, &suspend, &reset, &deinit);
    HS_VIRTIO_TEST_CHECK(suspend == NULL && reset == NULL && deinit == NULL);
    hs_common_virtio_balloon_backend_init(NULL);
    hs_common_virtio_balloon_backend_set_usr(NULL, NULL);
    hs_common_virtio_balloon_backend_set_policy(NULL, 0, true, true);
    hs_common_virtio_balloon_backend_set_page_callbacks(NULL, NULL, NULL);
    hs_common_virtio_balloon_backend_set_stats_callbacks(NULL, NULL, NULL, NULL,
            NULL, NULL);
    hs_common_virtio_balloon_backend_set_request_callbacks(NULL, NULL, NULL, NULL);
    hs_common_virtio_balloon_backend_set_config_callbacks(NULL, NULL, NULL);
    hs_common_virtio_balloon_backend_set_lifecycle(NULL, NULL, NULL, NULL);
    hs_common_virtio_balloon_backend_get_page_callbacks(NULL, NULL, NULL);
    hs_common_virtio_balloon_backend_get_stats_callbacks(NULL, NULL, NULL, NULL,
            NULL, NULL);
    hs_common_virtio_balloon_backend_get_request_callbacks(NULL, NULL, NULL, NULL);
    hs_common_virtio_balloon_backend_get_config_callbacks(NULL, NULL, NULL);
    hs_common_virtio_balloon_backend_get_lifecycle(NULL, NULL, NULL, NULL);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
