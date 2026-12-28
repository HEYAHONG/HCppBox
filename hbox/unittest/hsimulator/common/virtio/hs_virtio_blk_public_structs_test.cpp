#include "hs_virtio_blk_test_common.h"

static bool test_blk_runtime(void)
{
    static int mem_tag;
    static int lock_tag;
    static int irq_tag;
    hs_common_virtio_blk_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_blk_runtime_init(&rt);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.mem.write == NULL &&
            rt.mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.lock.lock == NULL && rt.lock.unlock == NULL &&
            rt.lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_runtime_get_transport_version(&rt) ==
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
    hs_common_virtio_blk_runtime_set_io(&rt, &mem, &lock,
            hs_virtio_test_irq_cb, &irq_tag);
    hs_common_virtio_guest_mem_t mem2;
    hs_common_virtio_lock_t lock2;
    hs_common_virtio_irq_callback_t irq2 = NULL;
    void *irq_usr2 = NULL;
    memset(&mem2, 0xa5, sizeof(mem2));
    memset(&lock2, 0xa5, sizeof(lock2));
    hs_common_virtio_blk_runtime_get_io(&rt, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(memcmp(&mem2, &mem, sizeof(mem)) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(&lock2, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(irq2 == hs_virtio_test_irq_cb);
    HS_VIRTIO_TEST_CHECK(irq_usr2 == &irq_tag);
    hs_common_virtio_blk_runtime_set_transport_version(&rt,
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(rt.mem.usr == &mem_tag);
    hs_common_virtio_blk_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_blk_runtime_get_io(NULL, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(mem2.read == NULL && lock2.lock == NULL &&
            irq2 == NULL && irq_usr2 == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_runtime_get_transport_version(NULL) == 0);
    hs_common_virtio_blk_runtime_get_io(&rt, NULL, NULL, NULL, NULL);
    hs_common_virtio_blk_runtime_init(NULL);
    hs_common_virtio_blk_runtime_set_io(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_blk_runtime_set_transport_version(NULL, 1);
    return true;
}

static bool test_blk_backend(void)
{
    static int tag;
    hs_common_virtio_blk_backend_config_t cfg;
    hs_common_virtio_blk_backend_config_init(&cfg);
    hs_common_virtio_blk_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_blk_backend_init(&backend);
    hs_common_virtio_blk_backend_t zero;
    memset(&zero, 0, sizeof(zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&backend, &zero, sizeof(backend)) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_get_usr(NULL) == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_get_config(NULL) == NULL);

    hs_common_virtio_blk_backend_set_usr(&backend, &tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_get_usr(&backend) == &tag);
    hs_common_virtio_blk_backend_set_config(&backend, &cfg);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_get_config(&backend) == &cfg);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_get_usr(&backend) == &tag);
    hs_common_virtio_blk_backend_set_config(&backend, NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_get_config(&backend) == NULL);
    hs_common_virtio_blk_backend_set_usr(&backend, NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_get_usr(&backend) == NULL);

    hs_common_virtio_blk_backend_set_request_callbacks(&backend,
            hs_blk_mock_submit, hs_blk_mock_get_lifetime);
    decltype(hs_blk_mock_submit) *submit = NULL;
    decltype(hs_blk_mock_get_lifetime) *get_lifetime = NULL;
    hs_common_virtio_blk_backend_get_request_callbacks(&backend, &submit, &get_lifetime);
    HS_VIRTIO_TEST_CHECK(submit == hs_blk_mock_submit);
    HS_VIRTIO_TEST_CHECK(get_lifetime == hs_blk_mock_get_lifetime);
    HS_VIRTIO_TEST_CHECK(backend.set_cache_mode == NULL && backend.zone_type == NULL &&
            backend.cancel == NULL && backend.poll == NULL &&
            backend.reset == NULL && backend.deinit == NULL);

    hs_common_virtio_blk_backend_set_cache_callbacks(&backend,
            hs_blk_mock_set_cache_mode);
    decltype(hs_blk_mock_set_cache_mode) *set_cache_mode = NULL;
    hs_common_virtio_blk_backend_get_cache_callbacks(&backend, &set_cache_mode);
    HS_VIRTIO_TEST_CHECK(set_cache_mode == hs_blk_mock_set_cache_mode);
    HS_VIRTIO_TEST_CHECK(backend.submit == hs_blk_mock_submit &&
            backend.get_lifetime == hs_blk_mock_get_lifetime);
    HS_VIRTIO_TEST_CHECK(backend.zone_type == NULL && backend.cancel == NULL &&
            backend.poll == NULL && backend.reset == NULL && backend.deinit == NULL);

    hs_common_virtio_blk_backend_set_zoned_callbacks(&backend, hs_blk_mock_zone_type);
    decltype(hs_blk_mock_zone_type) *zone_type = NULL;
    hs_common_virtio_blk_backend_get_zoned_callbacks(&backend, &zone_type);
    HS_VIRTIO_TEST_CHECK(zone_type == hs_blk_mock_zone_type);
    HS_VIRTIO_TEST_CHECK(backend.set_cache_mode == hs_blk_mock_set_cache_mode &&
            backend.submit == hs_blk_mock_submit);

    hs_common_virtio_blk_backend_set_async_callbacks(&backend,
            hs_blk_mock_cancel, hs_blk_mock_poll);
    decltype(hs_blk_mock_cancel) *cancel = NULL;
    decltype(hs_blk_mock_poll) *poll = NULL;
    hs_common_virtio_blk_backend_get_async_callbacks(&backend, &cancel, &poll);
    HS_VIRTIO_TEST_CHECK(cancel == hs_blk_mock_cancel);
    HS_VIRTIO_TEST_CHECK(poll == hs_blk_mock_poll);
    HS_VIRTIO_TEST_CHECK(backend.zone_type == hs_blk_mock_zone_type &&
            backend.reset == NULL && backend.deinit == NULL);

    hs_common_virtio_blk_backend_set_lifecycle_callbacks(&backend,
            hs_blk_mock_reset, hs_blk_mock_deinit);
    decltype(hs_blk_mock_reset) *reset = NULL;
    decltype(hs_blk_mock_deinit) *deinit = NULL;
    hs_common_virtio_blk_backend_get_lifecycle_callbacks(&backend, &reset, &deinit);
    HS_VIRTIO_TEST_CHECK(reset == hs_blk_mock_reset);
    HS_VIRTIO_TEST_CHECK(deinit == hs_blk_mock_deinit);
    HS_VIRTIO_TEST_CHECK(backend.cancel == hs_blk_mock_cancel &&
            backend.poll == hs_blk_mock_poll);

    hs_common_virtio_blk_backend_get_request_callbacks(NULL, &submit, &get_lifetime);
    HS_VIRTIO_TEST_CHECK(submit == NULL && get_lifetime == NULL);
    hs_common_virtio_blk_backend_get_cache_callbacks(NULL, &set_cache_mode);
    HS_VIRTIO_TEST_CHECK(set_cache_mode == NULL);
    hs_common_virtio_blk_backend_get_zoned_callbacks(NULL, &zone_type);
    HS_VIRTIO_TEST_CHECK(zone_type == NULL);
    hs_common_virtio_blk_backend_get_async_callbacks(NULL, &cancel, &poll);
    HS_VIRTIO_TEST_CHECK(cancel == NULL && poll == NULL);
    hs_common_virtio_blk_backend_get_lifecycle_callbacks(NULL, &reset, &deinit);
    HS_VIRTIO_TEST_CHECK(reset == NULL && deinit == NULL);
    hs_common_virtio_blk_backend_get_request_callbacks(&backend, NULL, NULL);
    hs_common_virtio_blk_backend_get_cache_callbacks(&backend, NULL);
    hs_common_virtio_blk_backend_get_zoned_callbacks(&backend, NULL);
    hs_common_virtio_blk_backend_get_async_callbacks(&backend, NULL, NULL);
    hs_common_virtio_blk_backend_get_lifecycle_callbacks(&backend, NULL, NULL);

    hs_common_virtio_blk_backend_init(NULL);
    hs_common_virtio_blk_backend_set_usr(NULL, NULL);
    hs_common_virtio_blk_backend_set_config(NULL, NULL);
    hs_common_virtio_blk_backend_set_request_callbacks(NULL, NULL, NULL);
    hs_common_virtio_blk_backend_set_cache_callbacks(NULL, NULL);
    hs_common_virtio_blk_backend_set_zoned_callbacks(NULL, NULL);
    hs_common_virtio_blk_backend_set_async_callbacks(NULL, NULL, NULL);
    hs_common_virtio_blk_backend_set_lifecycle_callbacks(NULL, NULL, NULL);
    return true;
}

static bool test_blk_config(void)
{
    hs_common_virtio_blk_backend_config_t cfg;
    memset(&cfg, 0xa5, sizeof(cfg));
    hs_common_virtio_blk_backend_config_init(&cfg);

    uint64_t capacity = 0;
    uint32_t size_max = 0;
    uint32_t seg_max = 0;
    hs_common_virtio_blk_backend_config_get_capacity(&cfg, &capacity, &size_max, &seg_max);
    HS_VIRTIO_TEST_CHECK(capacity == 0x100u && size_max == 4096u && seg_max == 32u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_config_get_block_size(&cfg) == 512u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_config_get_queues(&cfg) == 1u);

    uint8_t read_only = 0;
    uint8_t supports_flush = 0;
    uint8_t supports_config_wce = 0;
    uint8_t initial_writeback = 0;
    hs_common_virtio_blk_backend_config_get_cache(&cfg, &read_only, &supports_flush,
            &supports_config_wce, &initial_writeback);
    HS_VIRTIO_TEST_CHECK(read_only == 0u && supports_flush == 1u &&
            supports_config_wce == 1u && initial_writeback == 1u);

    uint8_t geo_valid = 0;
    uint16_t geo_cyl = 0;
    uint8_t geo_heads = 0;
    uint8_t geo_sectors = 0;
    hs_common_virtio_blk_backend_config_get_geometry(&cfg, &geo_valid, &geo_cyl,
            &geo_heads, &geo_sectors);
    HS_VIRTIO_TEST_CHECK(geo_valid == 1u && geo_cyl == 16u &&
            geo_heads == 2u && geo_sectors == 8u);

    uint8_t topo_valid = 0;
    uint8_t topo_exp = 0;
    uint8_t topo_align = 0;
    uint16_t topo_min_io = 0;
    uint32_t topo_opt_io = 0;
    hs_common_virtio_blk_backend_config_get_topology(&cfg, &topo_valid, &topo_exp,
            &topo_align, &topo_min_io, &topo_opt_io);
    HS_VIRTIO_TEST_CHECK(topo_valid == 1u && topo_exp == 1u && topo_align == 2u &&
            topo_min_io == 4u && topo_opt_io == 8u);

    uint8_t supports_discard = 0;
    uint32_t max_discard_sectors = 0;
    uint32_t max_discard_seg = 0;
    uint32_t discard_align = 0;
    hs_common_virtio_blk_backend_config_get_discard(&cfg, &supports_discard,
            &max_discard_sectors, &max_discard_seg, &discard_align);
    HS_VIRTIO_TEST_CHECK(supports_discard == 1u && max_discard_sectors == 8u &&
            max_discard_seg == 2u && discard_align == 1u);

    uint8_t supports_write_zeroes = 0;
    uint32_t max_write_zeroes_sectors = 0;
    uint32_t max_write_zeroes_seg = 0;
    uint8_t write_zeroes_unmap = 0;
    hs_common_virtio_blk_backend_config_get_write_zeroes(&cfg,
            &supports_write_zeroes, &max_write_zeroes_sectors,
            &max_write_zeroes_seg, &write_zeroes_unmap);
    HS_VIRTIO_TEST_CHECK(supports_write_zeroes == 1u &&
            max_write_zeroes_sectors == 8u && max_write_zeroes_seg == 2u &&
            write_zeroes_unmap == 1u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_config_get_lifetime(&cfg) == 1u);

    uint8_t supports_secure_erase = 0;
    uint32_t max_secure_erase_sectors = 0;
    uint32_t max_secure_erase_seg = 0;
    uint32_t secure_erase_align = 0;
    hs_common_virtio_blk_backend_config_get_secure_erase(&cfg,
            &supports_secure_erase, &max_secure_erase_sectors,
            &max_secure_erase_seg, &secure_erase_align);
    HS_VIRTIO_TEST_CHECK(supports_secure_erase == 1u &&
            max_secure_erase_sectors == 8u && max_secure_erase_seg == 2u &&
            secure_erase_align == 1u);

    uint8_t zoned_model = 0xffu;
    uint32_t zone_sectors = 0xffffffffu;
    uint32_t max_open_zones = 0xffffffffu;
    uint32_t max_active_zones = 0xffffffffu;
    uint32_t max_append_sectors = 0xffffffffu;
    uint32_t write_granularity = 0xffffffffu;
    hs_common_virtio_blk_backend_config_get_zoned(&cfg, &zoned_model,
            &zone_sectors, &max_open_zones, &max_active_zones,
            &max_append_sectors, &write_granularity);
    HS_VIRTIO_TEST_CHECK(zoned_model == HS_COMMON_VIRTIO_BLK_Z_NONE &&
            zone_sectors == 0u && max_open_zones == 0u &&
            max_active_zones == 0u && max_append_sectors == 0u &&
            write_granularity == 512u);

    uint8_t flags = 0;
    uint8_t flags_fua = 0;
    hs_common_virtio_blk_backend_config_get_req_flags(&cfg, &flags, &flags_fua);
    HS_VIRTIO_TEST_CHECK(flags == 1u && flags_fua == 1u);

    uint8_t id[20];
    memset(id, 0xa5, sizeof(id));
    hs_common_virtio_blk_backend_config_get_id(&cfg, id);
    HS_VIRTIO_TEST_CHECK(memcmp(id, "virtio-blk", 10) == 0);
    for(uint32_t i = 10; i < 20; i++)
    {
        HS_VIRTIO_TEST_CHECK(id[i] == 0u);
    }

    hs_common_virtio_blk_backend_config_set_capacity(&cfg, 0x800u, 0x2000u, 16u);
    hs_common_virtio_blk_backend_config_get_capacity(&cfg, &capacity, &size_max, &seg_max);
    HS_VIRTIO_TEST_CHECK(capacity == 0x800u && size_max == 0x2000u && seg_max == 16u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_config_get_block_size(&cfg) == 512u &&
            hs_common_virtio_blk_backend_config_get_queues(&cfg) == 1u);
    hs_common_virtio_blk_backend_config_get_geometry(&cfg, &geo_valid, &geo_cyl,
            &geo_heads, &geo_sectors);
    HS_VIRTIO_TEST_CHECK(geo_valid == 1u && geo_cyl == 16u &&
            geo_heads == 2u && geo_sectors == 8u);
    hs_common_virtio_blk_backend_config_get_cache(&cfg, &read_only, &supports_flush,
            &supports_config_wce, &initial_writeback);
    HS_VIRTIO_TEST_CHECK(read_only == 0u && supports_flush == 1u &&
            supports_config_wce == 1u && initial_writeback == 1u);

    hs_common_virtio_blk_backend_config_set_block_size(&cfg, 4096u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_config_get_block_size(&cfg) == 4096u);
    hs_common_virtio_blk_backend_config_get_capacity(&cfg, &capacity, &size_max, &seg_max);
    HS_VIRTIO_TEST_CHECK(capacity == 0x800u && size_max == 0x2000u && seg_max == 16u);

    hs_common_virtio_blk_backend_config_set_queues(&cfg, 3u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_config_get_queues(&cfg) == 3u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_config_get_block_size(&cfg) == 4096u);

    hs_common_virtio_blk_backend_config_set_cache(&cfg, 1u, 0u, 1u, 0u);
    hs_common_virtio_blk_backend_config_get_cache(&cfg, &read_only, &supports_flush,
            &supports_config_wce, &initial_writeback);
    HS_VIRTIO_TEST_CHECK(read_only == 1u && supports_flush == 0u &&
            supports_config_wce == 1u && initial_writeback == 0u);
    hs_common_virtio_blk_backend_config_get_geometry(&cfg, &geo_valid, &geo_cyl,
            &geo_heads, &geo_sectors);
    HS_VIRTIO_TEST_CHECK(geo_cyl == 16u && geo_heads == 2u && geo_sectors == 8u);

    hs_common_virtio_blk_backend_config_set_geometry(&cfg, 0u, 100u, 4u, 32u);
    hs_common_virtio_blk_backend_config_get_geometry(&cfg, &geo_valid, &geo_cyl,
            &geo_heads, &geo_sectors);
    HS_VIRTIO_TEST_CHECK(geo_valid == 0u && geo_cyl == 100u &&
            geo_heads == 4u && geo_sectors == 32u);
    hs_common_virtio_blk_backend_config_get_topology(&cfg, &topo_valid, &topo_exp,
            &topo_align, &topo_min_io, &topo_opt_io);
    HS_VIRTIO_TEST_CHECK(topo_valid == 1u && topo_exp == 1u &&
            topo_min_io == 4u && topo_opt_io == 8u);

    hs_common_virtio_blk_backend_config_set_topology(&cfg, 0u, 0u, 0u, 0u, 0u);
    hs_common_virtio_blk_backend_config_get_topology(&cfg, &topo_valid, &topo_exp,
            &topo_align, &topo_min_io, &topo_opt_io);
    HS_VIRTIO_TEST_CHECK(topo_valid == 0u && topo_exp == 0u && topo_align == 0u &&
            topo_min_io == 0u && topo_opt_io == 0u);
    hs_common_virtio_blk_backend_config_get_geometry(&cfg, &geo_valid, &geo_cyl,
            &geo_heads, &geo_sectors);
    HS_VIRTIO_TEST_CHECK(geo_cyl == 100u && geo_heads == 4u && geo_sectors == 32u);

    hs_common_virtio_blk_backend_config_set_discard(&cfg, 0u, 0u, 0u, 0u);
    hs_common_virtio_blk_backend_config_get_discard(&cfg, &supports_discard,
            &max_discard_sectors, &max_discard_seg, &discard_align);
    HS_VIRTIO_TEST_CHECK(supports_discard == 0u && max_discard_sectors == 0u &&
            max_discard_seg == 0u && discard_align == 0u);
    hs_common_virtio_blk_backend_config_get_write_zeroes(&cfg,
            &supports_write_zeroes, &max_write_zeroes_sectors,
            &max_write_zeroes_seg, &write_zeroes_unmap);
    HS_VIRTIO_TEST_CHECK(supports_write_zeroes == 1u &&
            max_write_zeroes_sectors == 8u && max_write_zeroes_seg == 2u &&
            write_zeroes_unmap == 1u);

    hs_common_virtio_blk_backend_config_set_write_zeroes(&cfg, 0u, 0u, 0u, 0u);
    hs_common_virtio_blk_backend_config_get_write_zeroes(&cfg,
            &supports_write_zeroes, &max_write_zeroes_sectors,
            &max_write_zeroes_seg, &write_zeroes_unmap);
    HS_VIRTIO_TEST_CHECK(supports_write_zeroes == 0u &&
            max_write_zeroes_sectors == 0u && max_write_zeroes_seg == 0u &&
            write_zeroes_unmap == 0u);
    hs_common_virtio_blk_backend_config_get_discard(&cfg, &supports_discard,
            &max_discard_sectors, &max_discard_seg, &discard_align);
    HS_VIRTIO_TEST_CHECK(supports_discard == 0u && max_discard_sectors == 0u);

    hs_common_virtio_blk_backend_config_set_lifetime(&cfg, 0u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_config_get_lifetime(&cfg) == 0u);
    hs_common_virtio_blk_backend_config_get_secure_erase(&cfg,
            &supports_secure_erase, &max_secure_erase_sectors,
            &max_secure_erase_seg, &secure_erase_align);
    HS_VIRTIO_TEST_CHECK(supports_secure_erase == 1u &&
            max_secure_erase_sectors == 8u && max_secure_erase_seg == 2u &&
            secure_erase_align == 1u);

    hs_common_virtio_blk_backend_config_set_secure_erase(&cfg, 0u, 0u, 0u, 0u);
    hs_common_virtio_blk_backend_config_get_secure_erase(&cfg,
            &supports_secure_erase, &max_secure_erase_sectors,
            &max_secure_erase_seg, &secure_erase_align);
    HS_VIRTIO_TEST_CHECK(supports_secure_erase == 0u &&
            max_secure_erase_sectors == 0u && max_secure_erase_seg == 0u &&
            secure_erase_align == 0u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_config_get_lifetime(&cfg) == 0u);

    hs_common_virtio_blk_backend_config_set_zoned(&cfg, HS_COMMON_VIRTIO_BLK_Z_HA,
            128u, 4u, 8u, 16u, 1024u);
    hs_common_virtio_blk_backend_config_get_zoned(&cfg, &zoned_model,
            &zone_sectors, &max_open_zones, &max_active_zones,
            &max_append_sectors, &write_granularity);
    HS_VIRTIO_TEST_CHECK(zoned_model == HS_COMMON_VIRTIO_BLK_Z_HA &&
            zone_sectors == 128u && max_open_zones == 4u &&
            max_active_zones == 8u && max_append_sectors == 16u &&
            write_granularity == 1024u);
    hs_common_virtio_blk_backend_config_get_write_zeroes(&cfg,
            &supports_write_zeroes, &max_write_zeroes_sectors,
            &max_write_zeroes_seg, &write_zeroes_unmap);
    HS_VIRTIO_TEST_CHECK(supports_write_zeroes == 0u);

    hs_common_virtio_blk_backend_config_set_req_flags(&cfg, 0u, 1u);
    hs_common_virtio_blk_backend_config_get_req_flags(&cfg, &flags, &flags_fua);
    HS_VIRTIO_TEST_CHECK(flags == 0u && flags_fua == 1u);
    hs_common_virtio_blk_backend_config_get_zoned(&cfg, &zoned_model,
            &zone_sectors, &max_open_zones, &max_active_zones,
            &max_append_sectors, &write_granularity);
    HS_VIRTIO_TEST_CHECK(zoned_model == HS_COMMON_VIRTIO_BLK_Z_HA &&
            write_granularity == 1024u);

    const uint8_t custom_id[20] = "CUSTOM-BLK-ID";
    hs_common_virtio_blk_backend_config_set_id(&cfg, custom_id);
    memset(id, 0xa5, sizeof(id));
    hs_common_virtio_blk_backend_config_get_id(&cfg, id);
    HS_VIRTIO_TEST_CHECK(memcmp(id, custom_id, sizeof(id)) == 0);
    hs_common_virtio_blk_backend_config_get_req_flags(&cfg, &flags, &flags_fua);
    HS_VIRTIO_TEST_CHECK(flags == 0u && flags_fua == 1u);
    hs_common_virtio_blk_backend_config_set_id(&cfg, NULL);
    memset(id, 0xa5, sizeof(id));
    hs_common_virtio_blk_backend_config_get_id(&cfg, id);
    for(uint32_t i = 0; i < 20; i++)
    {
        HS_VIRTIO_TEST_CHECK(id[i] == 0u);
    }

    hs_common_virtio_blk_backend_config_get_capacity(NULL, &capacity, &size_max, &seg_max);
    HS_VIRTIO_TEST_CHECK(capacity == 0u && size_max == 0u && seg_max == 0u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_config_get_block_size(NULL) == 0u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_config_get_queues(NULL) == 0u);
    hs_common_virtio_blk_backend_config_get_cache(NULL, &read_only, &supports_flush,
            &supports_config_wce, &initial_writeback);
    HS_VIRTIO_TEST_CHECK(read_only == 0u && supports_flush == 0u &&
            supports_config_wce == 0u && initial_writeback == 0u);
    hs_common_virtio_blk_backend_config_get_geometry(NULL, &geo_valid, &geo_cyl,
            &geo_heads, &geo_sectors);
    HS_VIRTIO_TEST_CHECK(geo_valid == 0u && geo_cyl == 0u &&
            geo_heads == 0u && geo_sectors == 0u);
    hs_common_virtio_blk_backend_config_get_topology(NULL, &topo_valid, &topo_exp,
            &topo_align, &topo_min_io, &topo_opt_io);
    HS_VIRTIO_TEST_CHECK(topo_valid == 0u && topo_exp == 0u && topo_align == 0u &&
            topo_min_io == 0u && topo_opt_io == 0u);
    hs_common_virtio_blk_backend_config_get_discard(NULL, &supports_discard,
            &max_discard_sectors, &max_discard_seg, &discard_align);
    HS_VIRTIO_TEST_CHECK(supports_discard == 0u && max_discard_sectors == 0u &&
            max_discard_seg == 0u && discard_align == 0u);
    hs_common_virtio_blk_backend_config_get_write_zeroes(NULL,
            &supports_write_zeroes, &max_write_zeroes_sectors,
            &max_write_zeroes_seg, &write_zeroes_unmap);
    HS_VIRTIO_TEST_CHECK(supports_write_zeroes == 0u &&
            max_write_zeroes_sectors == 0u && max_write_zeroes_seg == 0u &&
            write_zeroes_unmap == 0u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_blk_backend_config_get_lifetime(NULL) == 0u);
    hs_common_virtio_blk_backend_config_get_secure_erase(NULL,
            &supports_secure_erase, &max_secure_erase_sectors,
            &max_secure_erase_seg, &secure_erase_align);
    HS_VIRTIO_TEST_CHECK(supports_secure_erase == 0u &&
            max_secure_erase_sectors == 0u && max_secure_erase_seg == 0u &&
            secure_erase_align == 0u);
    hs_common_virtio_blk_backend_config_get_zoned(NULL, &zoned_model,
            &zone_sectors, &max_open_zones, &max_active_zones,
            &max_append_sectors, &write_granularity);
    HS_VIRTIO_TEST_CHECK(zoned_model == 0u && zone_sectors == 0u &&
            max_open_zones == 0u && max_active_zones == 0u &&
            max_append_sectors == 0u && write_granularity == 0u);
    hs_common_virtio_blk_backend_config_get_req_flags(NULL, &flags, &flags_fua);
    HS_VIRTIO_TEST_CHECK(flags == 0u && flags_fua == 0u);
    memset(id, 0xa5, sizeof(id));
    hs_common_virtio_blk_backend_config_get_id(NULL, id);
    for(uint32_t i = 0; i < 20; i++)
    {
        HS_VIRTIO_TEST_CHECK(id[i] == 0u);
    }

    hs_common_virtio_blk_backend_config_get_capacity(&cfg, NULL, NULL, NULL);
    hs_common_virtio_blk_backend_config_get_cache(&cfg, NULL, NULL, NULL, NULL);
    hs_common_virtio_blk_backend_config_get_geometry(&cfg, NULL, NULL, NULL, NULL);
    hs_common_virtio_blk_backend_config_get_topology(&cfg, NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_blk_backend_config_get_discard(&cfg, NULL, NULL, NULL, NULL);
    hs_common_virtio_blk_backend_config_get_write_zeroes(&cfg, NULL, NULL, NULL, NULL);
    hs_common_virtio_blk_backend_config_get_secure_erase(&cfg, NULL, NULL, NULL, NULL);
    hs_common_virtio_blk_backend_config_get_zoned(&cfg, NULL, NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_blk_backend_config_get_req_flags(&cfg, NULL, NULL);
    hs_common_virtio_blk_backend_config_get_id(&cfg, NULL);

    hs_common_virtio_blk_backend_config_init(NULL);
    hs_common_virtio_blk_backend_config_set_capacity(NULL, 1, 2, 3);
    hs_common_virtio_blk_backend_config_set_block_size(NULL, 512);
    hs_common_virtio_blk_backend_config_set_queues(NULL, 1);
    hs_common_virtio_blk_backend_config_set_cache(NULL, 0, 0, 0, 0);
    hs_common_virtio_blk_backend_config_set_geometry(NULL, 0, 0, 0, 0);
    hs_common_virtio_blk_backend_config_set_topology(NULL, 0, 0, 0, 0, 0);
    hs_common_virtio_blk_backend_config_set_discard(NULL, 0, 0, 0, 0);
    hs_common_virtio_blk_backend_config_set_write_zeroes(NULL, 0, 0, 0, 0);
    hs_common_virtio_blk_backend_config_set_lifetime(NULL, 0);
    hs_common_virtio_blk_backend_config_set_secure_erase(NULL, 0, 0, 0, 0);
    hs_common_virtio_blk_backend_config_set_zoned(NULL, 0, 0, 0, 0, 0, 0);
    hs_common_virtio_blk_backend_config_set_req_flags(NULL, 0, 0);
    hs_common_virtio_blk_backend_config_set_id(NULL, custom_id);
    return true;
}

static bool test_blk_data_structs(void)
{
    hs_common_virtio_blk_discard_write_zeroes_t seg;
    memset(&seg, 0xa5, sizeof(seg));
    hs_common_virtio_blk_discard_write_zeroes_init(&seg);
    HS_VIRTIO_TEST_CHECK(seg.sector == 0u && seg.num_sectors == 0u &&
            seg.flags.unmap == 0u && seg.flags.reserved == 0u);
    hs_common_virtio_blk_discard_write_zeroes_set(&seg, 0x1234ULL, 0x56u, true);
    uint64_t sector = 0;
    uint32_t num_sectors = 0;
    bool unmap = false;
    hs_common_virtio_blk_discard_write_zeroes_get(&seg, &sector, &num_sectors, &unmap);
    HS_VIRTIO_TEST_CHECK(sector == 0x1234ULL && num_sectors == 0x56u && unmap);
    HS_VIRTIO_TEST_CHECK(seg.flags.unmap == 1u && seg.flags.reserved == 0u);
    hs_common_virtio_blk_discard_write_zeroes_set(&seg, 0x99ULL, 1u, false);
    hs_common_virtio_blk_discard_write_zeroes_get(&seg, &sector, &num_sectors, &unmap);
    HS_VIRTIO_TEST_CHECK(sector == 0x99ULL && num_sectors == 1u && !unmap);
    hs_common_virtio_blk_discard_write_zeroes_get(NULL, &sector, &num_sectors, &unmap);
    HS_VIRTIO_TEST_CHECK(sector == 0u && num_sectors == 0u && !unmap);
    hs_common_virtio_blk_discard_write_zeroes_get(&seg, NULL, NULL, NULL);
    hs_common_virtio_blk_discard_write_zeroes_init(NULL);
    hs_common_virtio_blk_discard_write_zeroes_set(NULL, 1, 2, true);

    hs_common_virtio_blk_req_view_t view;
    memset(&view, 0xa5, sizeof(view));
    hs_common_virtio_blk_req_view_init(&view);
    hs_common_virtio_blk_req_view_t zero_view;
    memset(&zero_view, 0, sizeof(zero_view));
    HS_VIRTIO_TEST_CHECK(memcmp(&view, &zero_view, sizeof(view)) == 0);
    hs_common_virtio_blk_req_view_set_request(&view, HS_COMMON_VIRTIO_BLK_T_OUT,
            0x5u, 0x1000ULL, 0x200ULL, 1u, 0u, 0u);
    uint32_t type = 0;
    uint32_t flags = 0;
    uint32_t fua = 0;
    uint32_t unmap_req = 0;
    uint32_t legacy = 0;
    uint64_t data_len = 0;
    hs_common_virtio_blk_req_view_get_request(&view, &type, &flags, &sector,
            &data_len, &fua, &unmap_req, &legacy);
    HS_VIRTIO_TEST_CHECK(type == HS_COMMON_VIRTIO_BLK_T_OUT && flags == 0x5u &&
            sector == 0x1000ULL && data_len == 0x200ULL && fua == 1u &&
            unmap_req == 0u && legacy == 0u);
    uint32_t data_offset = 0xffu;
    uint32_t segment_count = 0xffu;
    uint32_t data_offset_rd = 0xffu;
    hs_common_virtio_blk_req_view_get_layout(&view, &data_offset,
            &segment_count, &data_offset_rd);
    HS_VIRTIO_TEST_CHECK(data_offset == 0u && segment_count == 0u && data_offset_rd == 0u);
    uint32_t stable = 0xffu;
    uint32_t writeback_snapshot = 0xffu;
    hs_common_virtio_blk_req_view_get_stability(&view, &stable, &writeback_snapshot);
    HS_VIRTIO_TEST_CHECK(stable == 0u && writeback_snapshot == 0u);

    hs_common_virtio_blk_req_view_set_layout(&view, 16u, 2u, 32u);
    hs_common_virtio_blk_req_view_get_layout(&view, &data_offset,
            &segment_count, &data_offset_rd);
    HS_VIRTIO_TEST_CHECK(data_offset == 16u && segment_count == 2u && data_offset_rd == 32u);
    hs_common_virtio_blk_req_view_get_request(&view, &type, &flags, &sector,
            &data_len, &fua, &unmap_req, &legacy);
    HS_VIRTIO_TEST_CHECK(type == HS_COMMON_VIRTIO_BLK_T_OUT && sector == 0x1000ULL &&
            data_len == 0x200ULL);

    hs_common_virtio_blk_req_view_set_stability(&view, 1u, 1u);
    hs_common_virtio_blk_req_view_get_stability(&view, &stable, &writeback_snapshot);
    HS_VIRTIO_TEST_CHECK(stable == 1u && writeback_snapshot == 1u);
    hs_common_virtio_blk_req_view_get_layout(&view, &data_offset,
            &segment_count, &data_offset_rd);
    HS_VIRTIO_TEST_CHECK(data_offset == 16u && segment_count == 2u && data_offset_rd == 32u);

    uint32_t plan_index = 0;
    uint32_t plan_count = 0;
    uint64_t range_sector = 0;
    uint32_t range_len = 0;
    uint32_t range_offset = 0;
    uint32_t zone_index = 0;
    hs_common_virtio_blk_req_view_set_read_plan(&view, 2u, 5u, 0x2000ULL,
            256u, 0x100u, 7u);
    hs_common_virtio_blk_req_view_get_read_plan(&view, &plan_index, &plan_count,
            &range_sector, &range_len, &range_offset, &zone_index);
    HS_VIRTIO_TEST_CHECK(plan_index == 2u && plan_count == 5u &&
            range_sector == 0x2000ULL && range_len == 256u &&
            range_offset == 0x100u && zone_index == 7u);
    hs_common_virtio_blk_req_view_get_stability(&view, &stable, &writeback_snapshot);
    HS_VIRTIO_TEST_CHECK(stable == 1u && writeback_snapshot == 1u);

    hs_common_virtio_blk_req_view_get_request(NULL, &type, &flags, &sector,
            &data_len, &fua, &unmap_req, &legacy);
    HS_VIRTIO_TEST_CHECK(type == 0u && flags == 0u && sector == 0u &&
            data_len == 0u && fua == 0u && unmap_req == 0u && legacy == 0u);
    hs_common_virtio_blk_req_view_get_layout(NULL, &data_offset,
            &segment_count, &data_offset_rd);
    HS_VIRTIO_TEST_CHECK(data_offset == 0u && segment_count == 0u && data_offset_rd == 0u);
    hs_common_virtio_blk_req_view_get_stability(NULL, &stable, &writeback_snapshot);
    HS_VIRTIO_TEST_CHECK(stable == 0u && writeback_snapshot == 0u);
    hs_common_virtio_blk_req_view_get_read_plan(NULL, &plan_index, &plan_count,
            &range_sector, &range_len, &range_offset, &zone_index);
    HS_VIRTIO_TEST_CHECK(plan_index == 0u && plan_count == 0u &&
            range_sector == 0u && range_len == 0u &&
            range_offset == 0u && zone_index == 0u);
    hs_common_virtio_blk_req_view_get_request(&view, NULL, NULL, NULL,
            NULL, NULL, NULL, NULL);
    hs_common_virtio_blk_req_view_get_layout(&view, NULL, NULL, NULL);
    hs_common_virtio_blk_req_view_get_stability(&view, NULL, NULL);
    hs_common_virtio_blk_req_view_get_read_plan(&view, NULL, NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_blk_req_view_init(NULL);
    hs_common_virtio_blk_req_view_set_request(NULL, 0, 0, 0, 0, 0, 0, 0);
    hs_common_virtio_blk_req_view_set_layout(NULL, 0, 0, 0);
    hs_common_virtio_blk_req_view_set_stability(NULL, 0, 0);
    hs_common_virtio_blk_req_view_set_read_plan(NULL, 0, 0, 0, 0, 0, 0);

    hs_common_virtio_blk_zone_t zone;
    memset(&zone, 0xa5, sizeof(zone));
    hs_common_virtio_blk_zone_init(&zone);
    HS_VIRTIO_TEST_CHECK(zone.z_cap == 0u && zone.z_start == 0u && zone.z_wp == 0u &&
            zone.z_type == 0u && zone.z_state == 0u && zone.reserved == 0u);
    hs_common_virtio_blk_zone_set(&zone, 0x1000ULL, 0x2000ULL, 0x3000ULL,
            HS_COMMON_VIRTIO_BLK_ZT_SWP, HS_COMMON_VIRTIO_BLK_ZS_EMPTY);
    uint64_t z_cap = 0;
    uint64_t z_start = 0;
    uint64_t z_wp = 0;
    uint8_t z_type = 0;
    uint8_t z_state = 0;
    hs_common_virtio_blk_zone_get(&zone, &z_cap, &z_start, &z_wp, &z_type, &z_state);
    HS_VIRTIO_TEST_CHECK(z_cap == 0x1000ULL && z_start == 0x2000ULL &&
            z_wp == 0x3000ULL && z_type == HS_COMMON_VIRTIO_BLK_ZT_SWP &&
            z_state == HS_COMMON_VIRTIO_BLK_ZS_EMPTY && zone.reserved == 0u);
    hs_common_virtio_blk_zone_get(NULL, &z_cap, &z_start, &z_wp, &z_type, &z_state);
    HS_VIRTIO_TEST_CHECK(z_cap == 0u && z_start == 0u && z_wp == 0u &&
            z_type == 0u && z_state == 0u);
    hs_common_virtio_blk_zone_get(&zone, NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_blk_zone_init(NULL);
    hs_common_virtio_blk_zone_set(NULL, 0, 0, 0, 0, 0);
    return true;
}

static bool run(void)
{
    if(!test_blk_runtime()) return false;
    if(!test_blk_backend()) return false;
    if(!test_blk_config()) return false;
    if(!test_blk_data_structs()) return false;
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
