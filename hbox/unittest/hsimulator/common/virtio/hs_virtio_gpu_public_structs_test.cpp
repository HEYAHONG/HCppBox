#include "hs_virtio_gpu_test_common.h"
static bool all_zero(const void *ptr, size_t len)
{
    const uint8_t *p = (const uint8_t *)ptr;
    for(size_t i = 0; i < len; i++) { if(p[i] != 0) { return false; } }
    return true;
}

static bool run_semantic(void)
{
    static int lock_tag = 0, irq_tag = 0, usr_tag = 0;
    hs_common_virtio_gpu_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_gpu_runtime_init(&rt);
    hs_common_virtio_gpu_runtime_t rt_zero;
    memset(&rt_zero, 0, sizeof(rt_zero));
    rt_zero.transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
    HS_VIRTIO_TEST_CHECK(memcmp(&rt, &rt_zero, sizeof(rt)) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_3);

    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    memset(&mem, 0, sizeof(mem));
    memset(&lock, 0, sizeof(lock));
    mem.read = hs_virtio_test_mem_read_cb;
    mem.write = hs_virtio_test_mem_write_cb;
    mem.usr = &usr_tag;
    lock.lock = hs_virtio_test_lock_cb;
    lock.unlock = hs_virtio_test_unlock_cb;
    lock.usr = &lock_tag;
    hs_common_virtio_gpu_runtime_set_io(&rt, &mem, &lock, hs_virtio_test_irq_cb, &irq_tag);
    hs_common_virtio_guest_mem_t mem_out;
    hs_common_virtio_lock_t lock_out;
    hs_common_virtio_irq_callback_t irq_out = NULL;
    void *irq_usr_out = NULL;
    hs_common_virtio_gpu_runtime_get_io(&rt, &mem_out, &lock_out, &irq_out, &irq_usr_out);
    HS_VIRTIO_TEST_CHECK(memcmp(&mem_out, &mem, sizeof(mem)) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(&lock_out, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(irq_out == hs_virtio_test_irq_cb && irq_usr_out == &irq_tag);
    hs_common_virtio_gpu_runtime_set_transport_version(&rt, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_gpu_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_gpu_runtime_get_io(NULL, &mem_out, &lock_out, &irq_out, &irq_usr_out);
    HS_VIRTIO_TEST_CHECK(mem_out.read == NULL && lock_out.lock == NULL &&
            irq_out == NULL && irq_usr_out == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_runtime_get_transport_version(NULL) == 0u);

    hs_common_virtio_gpu_cursor_pos_t pos;
    memset(&pos, 0xa5, sizeof(pos));
    hs_common_virtio_gpu_cursor_pos_init(&pos);
    HS_VIRTIO_TEST_CHECK(all_zero(&pos, sizeof(pos)));
    hs_common_virtio_gpu_cursor_pos_set(&pos, 2, 3, 4);
    uint32_t sid = 0, x = 0, y = 0;
    hs_common_virtio_gpu_cursor_pos_get(&pos, &sid, &x, &y);
    HS_VIRTIO_TEST_CHECK(sid == 2 && x == 3 && y == 4);

    hs_common_virtio_gpu_rect_t rect;
    memset(&rect, 0xa5, sizeof(rect));
    hs_common_virtio_gpu_rect_init(&rect);
    HS_VIRTIO_TEST_CHECK(all_zero(&rect, sizeof(rect)));
    hs_common_virtio_gpu_rect_set(&rect, 1, 2, 3, 4);
    uint32_t rw = 0, rh = 0;
    hs_common_virtio_gpu_rect_get(&rect, &x, &y, &rw, &rh);
    HS_VIRTIO_TEST_CHECK(x == 1 && y == 2 && rw == 3 && rh == 4);

    hs_common_virtio_gpu_mem_entry_t entry;
    memset(&entry, 0xa5, sizeof(entry));
    hs_common_virtio_gpu_mem_entry_init(&entry);
    HS_VIRTIO_TEST_CHECK(all_zero(&entry, sizeof(entry)));
    hs_common_virtio_gpu_mem_entry_set(&entry, 0x123456789ULL, 0x1000u);
    uint64_t addr = 0; uint32_t len = 0;
    hs_common_virtio_gpu_mem_entry_get(&entry, &addr, &len);
    HS_VIRTIO_TEST_CHECK(addr == 0x123456789ULL && len == 0x1000u);

    hs_common_virtio_gpu_resource_create_3d_t a3d;
    memset(&a3d, 0xa5, sizeof(a3d));
    hs_common_virtio_gpu_resource_create_3d_init(&a3d);
    HS_VIRTIO_TEST_CHECK(all_zero(&a3d, sizeof(a3d)));
    hs_common_virtio_gpu_resource_create_3d_set_identity(&a3d, 1, 2, 3, 4);
    uint32_t rid = 0, target = 0, format = 0, bind = 0;
    hs_common_virtio_gpu_resource_create_3d_get_identity(&a3d, &rid, &target, &format, &bind);
    HS_VIRTIO_TEST_CHECK(rid == 1 && target == 2 && format == 3 && bind == 4);
    HS_VIRTIO_TEST_CHECK(a3d.width == 0 && a3d.last_level == 0);
    hs_common_virtio_gpu_resource_create_3d_set_geometry(&a3d, 10, 20, 30, 40);
    uint32_t width = 0, height = 0, depth = 0, array_size = 0, last_level = 0, nr_samples = 0, flags = 0;
    hs_common_virtio_gpu_resource_create_3d_get_geometry(&a3d, &width, &height, &depth, &array_size);
    HS_VIRTIO_TEST_CHECK(width == 10 && height == 20 && depth == 30 && array_size == 40);
    HS_VIRTIO_TEST_CHECK(a3d.resource_id == 1 && a3d.last_level == 0);
    hs_common_virtio_gpu_resource_create_3d_set_sampling(&a3d, 5, 6, 7);
    hs_common_virtio_gpu_resource_create_3d_get_sampling(&a3d, &last_level, &nr_samples, &flags);
    HS_VIRTIO_TEST_CHECK(last_level == 5 && nr_samples == 6 && flags == 7 && a3d.width == 10);

    hs_common_virtio_gpu_transfer_host_3d_t t3d;
    memset(&t3d, 0xa5, sizeof(t3d));
    hs_common_virtio_gpu_transfer_host_3d_init(&t3d);
    HS_VIRTIO_TEST_CHECK(all_zero(&t3d, sizeof(t3d)));
    hs_common_virtio_gpu_transfer_host_3d_set_box(&t3d, 1, 2, 3, 4, 5, 6);
    uint32_t z = 0, w = 0, h = 0, d = 0;
    hs_common_virtio_gpu_transfer_host_3d_get_box(&t3d, &x, &y, &z, &w, &h, &d);
    HS_VIRTIO_TEST_CHECK(x == 1 && y == 2 && z == 3 && w == 4 && h == 5 && d == 6);
    HS_VIRTIO_TEST_CHECK(t3d.offset == 0 && t3d.resource_id == 0);
    hs_common_virtio_gpu_transfer_host_3d_set_buffer(&t3d, 0x1000, 9, 2, 64, 128);
    uint64_t off = 0; uint32_t level = 0, stride = 0, layer_stride = 0;
    hs_common_virtio_gpu_transfer_host_3d_get_buffer(&t3d, &off, &rid, &level, &stride, &layer_stride);
    HS_VIRTIO_TEST_CHECK(off == 0x1000 && rid == 9 && level == 2 && stride == 64 && layer_stride == 128);
    HS_VIRTIO_TEST_CHECK(t3d.x == 1 && t3d.d == 6);

    hs_common_virtio_gpu_scanout_cfg_t sc;
    memset(&sc, 0xa5, sizeof(sc));
    hs_common_virtio_gpu_scanout_cfg_init(&sc);
    HS_VIRTIO_TEST_CHECK(all_zero(&sc, sizeof(sc)));
    hs_common_virtio_gpu_scanout_cfg_set_rect(&sc, 1, 2, 640, 480);
    hs_common_virtio_gpu_scanout_cfg_get_rect(&sc, &x, &y, &rw, &rh);
    HS_VIRTIO_TEST_CHECK(x == 1 && y == 2 && rw == 640 && rh == 480 && sc.resource_id == 0);
    hs_common_virtio_gpu_scanout_cfg_set_target(&sc, 7, 1);
    uint32_t enabled = 0;
    hs_common_virtio_gpu_scanout_cfg_get_target(&sc, &rid, &enabled);
    HS_VIRTIO_TEST_CHECK(rid == 7 && enabled == 1 && sc.width == 640);

    hs_common_virtio_gpu_caps_t caps;
    memset(&caps, 0xa5, sizeof(caps));
    hs_common_virtio_gpu_caps_init(&caps);
    HS_VIRTIO_TEST_CHECK(all_zero(&caps, sizeof(caps)));
    hs_common_virtio_gpu_caps_set_features(&caps, true, true, false, true, true, true, true);
    bool bv = false, be = false, bu = false, bb = false, bc = false, ba = false, bs = false;
    hs_common_virtio_gpu_caps_get_features(&caps, &bv, &be, &bu, &bb, &bc, &ba, &bs);
    HS_VIRTIO_TEST_CHECK(bv && be && !bu && bb && bc && ba && bs);
    HS_VIRTIO_TEST_CHECK(caps.num_scanouts == 0 && caps.max_capset_size == 0);
    hs_common_virtio_gpu_caps_set_config(&caps, 2, 3, 4096, 1024, 0x2000);
    uint32_t ns = 0, nc = 0, bal = 0, mcs = 0; uint64_t shm = 0;
    hs_common_virtio_gpu_caps_get_config(&caps, &ns, &nc, &bal, &mcs, &shm);
    HS_VIRTIO_TEST_CHECK(ns == 2 && nc == 3 && bal == 4096 && mcs == 1024 && shm == 0x2000);
    HS_VIRTIO_TEST_CHECK(caps.virgl == 1 && caps.resource_uuid == 0);

    hs_common_virtio_gpu_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_gpu_backend_init(&backend);
    HS_VIRTIO_TEST_CHECK(all_zero(&backend, sizeof(backend)));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_backend_get_usr(&backend) == NULL);
    hs_common_virtio_gpu_backend_set_usr(&backend, &usr_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_gpu_backend_get_usr(&backend) == &usr_tag);
    hs_common_virtio_gpu_backend_set_caps_display(&backend, &caps, 16, 64, 64, 16,
            NULL, NULL, hs_gpu_mock_display, hs_gpu_mock_edid, hs_gpu_mock_capset_info,
            hs_gpu_mock_read_capset);
    HS_VIRTIO_TEST_CHECK(backend.get_display_info == hs_gpu_mock_display &&
            backend.get_edid == hs_gpu_mock_edid && backend.get_capset_info == hs_gpu_mock_capset_info &&
            backend.read_capset == hs_gpu_mock_read_capset);
    HS_VIRTIO_TEST_CHECK(backend.set_scanout == NULL && backend.resource_create_2d == NULL &&
            backend.poll_completions == NULL && backend.cancel == NULL);
    hs_common_virtio_gpu_caps_t caps_out;
    uint32_t qs = 0, mr = 0, mb = 0, mc = 0;
    decltype(hs_gpu_mock_display) *fp_display = NULL;
    decltype(hs_gpu_mock_edid) *fp_edid = NULL;
    decltype(hs_gpu_mock_capset_info) *fp_capsinfo = NULL;
    decltype(hs_gpu_mock_read_capset) *fp_readcap = NULL;
    hs_common_virtio_gpu_backend_get_caps_display(&backend, &caps_out, &qs, &mr, &mb, &mc,
            NULL, NULL, &fp_display, &fp_edid, &fp_capsinfo, &fp_readcap);
    HS_VIRTIO_TEST_CHECK(memcmp(&caps_out, &caps, sizeof(caps)) == 0);
    HS_VIRTIO_TEST_CHECK(qs == 16 && mr == 64 && mb == 64 && mc == 16);
    HS_VIRTIO_TEST_CHECK(fp_display == hs_gpu_mock_display && fp_edid == hs_gpu_mock_edid &&
            fp_capsinfo == hs_gpu_mock_capset_info && fp_readcap == hs_gpu_mock_read_capset);

    hs_common_virtio_gpu_backend_set_scanout_cursor(&backend,
            hs_gpu_mock_scanout, hs_gpu_mock_flush, hs_gpu_mock_cursor_update,
            hs_gpu_mock_cursor_move);
    decltype(hs_gpu_mock_scanout) *fp_scanout = NULL;
    decltype(hs_gpu_mock_flush) *fp_flush = NULL;
    decltype(hs_gpu_mock_cursor_update) *fp_cupd = NULL;
    decltype(hs_gpu_mock_cursor_move) *fp_cmove = NULL;
    hs_common_virtio_gpu_backend_get_scanout_cursor(&backend, &fp_scanout, &fp_flush,
            &fp_cupd, &fp_cmove);
    HS_VIRTIO_TEST_CHECK(fp_scanout == hs_gpu_mock_scanout && fp_flush == hs_gpu_mock_flush &&
            fp_cupd == hs_gpu_mock_cursor_update && fp_cmove == hs_gpu_mock_cursor_move);
    HS_VIRTIO_TEST_CHECK(backend.get_display_info == hs_gpu_mock_display &&
            backend.resource_write == NULL);

    hs_common_virtio_gpu_backend_set_resource_callbacks(&backend,
            hs_gpu_mock_create_2d, hs_gpu_mock_unref, hs_gpu_mock_attach, hs_gpu_mock_detach,
            hs_gpu_mock_write, hs_gpu_mock_read, hs_gpu_mock_create_blob, hs_gpu_mock_uuid,
            hs_gpu_mock_map_blob, hs_gpu_mock_unmap_blob);
    decltype(hs_gpu_mock_create_2d) *fp_c2d = NULL;
    decltype(hs_gpu_mock_unref) *fp_unref = NULL;
    decltype(hs_gpu_mock_attach) *fp_attach = NULL;
    decltype(hs_gpu_mock_detach) *fp_detach = NULL;
    decltype(hs_gpu_mock_write) *fp_write = NULL;
    decltype(hs_gpu_mock_read) *fp_read = NULL;
    decltype(hs_gpu_mock_create_blob) *fp_cblob = NULL;
    decltype(hs_gpu_mock_uuid) *fp_uuid = NULL;
    decltype(hs_gpu_mock_map_blob) *fp_map = NULL;
    decltype(hs_gpu_mock_unmap_blob) *fp_unmap = NULL;
    hs_common_virtio_gpu_backend_get_resource_callbacks(&backend, &fp_c2d, &fp_unref,
            &fp_attach, &fp_detach, &fp_write, &fp_read, &fp_cblob, &fp_uuid, &fp_map, &fp_unmap);
    HS_VIRTIO_TEST_CHECK(fp_c2d == hs_gpu_mock_create_2d && fp_unref == hs_gpu_mock_unref &&
            fp_attach == hs_gpu_mock_attach && fp_detach == hs_gpu_mock_detach &&
            fp_write == hs_gpu_mock_write && fp_read == hs_gpu_mock_read &&
            fp_cblob == hs_gpu_mock_create_blob && fp_uuid == hs_gpu_mock_uuid &&
            fp_map == hs_gpu_mock_map_blob && fp_unmap == hs_gpu_mock_unmap_blob);
    HS_VIRTIO_TEST_CHECK(backend.set_scanout == hs_gpu_mock_scanout && backend.ctx_create == NULL);

    hs_common_virtio_gpu_backend_set_3d_context_callbacks(&backend,
            hs_gpu_mock_ctx_create, hs_gpu_mock_ctx_destroy, hs_gpu_mock_ctx_attach,
            hs_gpu_mock_ctx_detach, hs_gpu_mock_create_3d, hs_gpu_mock_transfer_3d,
            hs_gpu_mock_submit_3d);
    decltype(hs_gpu_mock_ctx_create) *fp_ccreate = NULL;
    decltype(hs_gpu_mock_ctx_destroy) *fp_cdestroy = NULL;
    decltype(hs_gpu_mock_ctx_attach) *fp_cattach = NULL;
    decltype(hs_gpu_mock_ctx_detach) *fp_cdetach = NULL;
    decltype(hs_gpu_mock_create_3d) *fp_c3d = NULL;
    decltype(hs_gpu_mock_transfer_3d) *fp_t3d = NULL;
    decltype(hs_gpu_mock_submit_3d) *fp_s3d = NULL;
    hs_common_virtio_gpu_backend_get_3d_context_callbacks(&backend, &fp_ccreate, &fp_cdestroy,
            &fp_cattach, &fp_cdetach, &fp_c3d, &fp_t3d, &fp_s3d);
    HS_VIRTIO_TEST_CHECK(fp_ccreate == hs_gpu_mock_ctx_create && fp_cdestroy == hs_gpu_mock_ctx_destroy &&
            fp_cattach == hs_gpu_mock_ctx_attach && fp_cdetach == hs_gpu_mock_ctx_detach &&
            fp_c3d == hs_gpu_mock_create_3d && fp_t3d == hs_gpu_mock_transfer_3d &&
            fp_s3d == hs_gpu_mock_submit_3d);
    HS_VIRTIO_TEST_CHECK(backend.resource_write == hs_gpu_mock_write && backend.poll_completions == NULL);

    hs_common_virtio_gpu_backend_set_completion_events_callbacks(&backend,
            hs_gpu_mock_poll_completions, hs_gpu_mock_poll_events);
    decltype(hs_gpu_mock_poll_completions) *fp_pcomp = NULL;
    decltype(hs_gpu_mock_poll_events) *fp_pev = NULL;
    hs_common_virtio_gpu_backend_get_completion_events_callbacks(&backend, &fp_pcomp, &fp_pev);
    HS_VIRTIO_TEST_CHECK(fp_pcomp == hs_gpu_mock_poll_completions && fp_pev == hs_gpu_mock_poll_events);
    HS_VIRTIO_TEST_CHECK(backend.ctx_create == hs_gpu_mock_ctx_create && backend.cancel == NULL);

    hs_common_virtio_gpu_backend_set_lifecycle_callbacks(&backend,
            hs_gpu_mock_cancel, hs_gpu_mock_reset);
    decltype(hs_gpu_mock_cancel) *fp_cancel = NULL;
    decltype(hs_gpu_mock_reset) *fp_reset = NULL;
    hs_common_virtio_gpu_backend_get_lifecycle_callbacks(&backend, &fp_cancel, &fp_reset);
    HS_VIRTIO_TEST_CHECK(fp_cancel == hs_gpu_mock_cancel && fp_reset == hs_gpu_mock_reset);
    HS_VIRTIO_TEST_CHECK(backend.poll_completions == hs_gpu_mock_poll_completions &&
            hs_common_virtio_gpu_backend_get_usr(&backend) == &usr_tag);
    return true;
}


static bool test_new_public_api_null_and_wire(void)
{
    (void)hs_common_virtio_gpu_runtime_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_runtime_set_io(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_runtime_get_io(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_runtime_set_transport_version(nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_runtime_get_transport_version(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_backend_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_backend_set_usr(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_cursor_pos_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_cursor_pos_set(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_cursor_pos_get(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_rect_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_rect_set(nullptr, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_rect_get(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_mem_entry_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_mem_entry_set(nullptr, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_mem_entry_get(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_resource_create_3d_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_resource_create_3d_set_identity(nullptr, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_resource_create_3d_get_identity(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_resource_create_3d_set_geometry(nullptr, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_resource_create_3d_get_geometry(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_resource_create_3d_set_sampling(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_resource_create_3d_get_sampling(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_transfer_host_3d_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_transfer_host_3d_set_box(nullptr, 0, 0, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_transfer_host_3d_get_box(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_transfer_host_3d_set_buffer(nullptr, 0, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_transfer_host_3d_get_buffer(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_scanout_cfg_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_scanout_cfg_set_rect(nullptr, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_scanout_cfg_get_rect(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_scanout_cfg_set_target(nullptr, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_scanout_cfg_get_target(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_caps_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_caps_set_features(nullptr, false, false, false, false, false, false, false);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_caps_get_features(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_caps_set_config(nullptr, 0, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_caps_get_config(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_backend_set_caps_display(nullptr, nullptr, 0, 0, 0, 0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_backend_get_caps_display(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_backend_set_scanout_cursor(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_backend_get_scanout_cursor(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_backend_set_resource_callbacks(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_backend_get_resource_callbacks(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_backend_set_3d_context_callbacks(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_backend_get_3d_context_callbacks(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_backend_set_completion_events_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_backend_get_completion_events_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_backend_set_lifecycle_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_gpu_backend_get_lifecycle_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    { struct virtio_gpu_ctrl_hdr v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_ctrl_hdr_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_ctrl_hdr_init(nullptr); }
    { struct virtio_gpu_rect v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_rect_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_rect_init(nullptr); }
    { struct virtio_gpu_cursor_pos v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_cursor_pos_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_cursor_pos_init(nullptr); }
    { struct virtio_gpu_update_cursor v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_update_cursor_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_update_cursor_init(nullptr); }
    { struct virtio_gpu_resource_create_2d v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_resource_create_2d_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_resource_create_2d_init(nullptr); }
    { struct virtio_gpu_resource_unref v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_resource_unref_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_resource_unref_init(nullptr); }
    { struct virtio_gpu_set_scanout v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_set_scanout_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_set_scanout_init(nullptr); }
    { struct virtio_gpu_resource_flush v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_resource_flush_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_resource_flush_init(nullptr); }
    { struct virtio_gpu_transfer_to_host_2d v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_transfer_to_host_2d_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_transfer_to_host_2d_init(nullptr); }
    { struct virtio_gpu_resource_attach_backing v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_resource_attach_backing_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_resource_attach_backing_init(nullptr); }
    { struct virtio_gpu_mem_entry v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_mem_entry_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_mem_entry_init(nullptr); }
    { struct virtio_gpu_resource_detach_backing v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_resource_detach_backing_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_resource_detach_backing_init(nullptr); }
    { struct virtio_gpu_display_one v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_display_one_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_display_one_init(nullptr); }
    { struct virtio_gpu_resp_display_info v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_resp_display_info_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_resp_display_info_init(nullptr); }
    { struct virtio_gpu_get_edid v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_get_edid_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_get_edid_init(nullptr); }
    { struct virtio_gpu_resp_edid v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_resp_edid_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_resp_edid_init(nullptr); }
    { struct virtio_gpu_get_capset_info v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_get_capset_info_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_get_capset_info_init(nullptr); }
    { struct virtio_gpu_resp_capset_info v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_resp_capset_info_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_resp_capset_info_init(nullptr); }
    { struct virtio_gpu_get_capset v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_get_capset_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_get_capset_init(nullptr); }
    { struct virtio_gpu_resource_assign_uuid v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_resource_assign_uuid_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_resource_assign_uuid_init(nullptr); }
    { struct virtio_gpu_resp_resource_uuid v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_resp_resource_uuid_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_resp_resource_uuid_init(nullptr); }
    { struct virtio_gpu_resource_create_blob v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_resource_create_blob_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_resource_create_blob_init(nullptr); }
    { struct virtio_gpu_set_scanout_blob v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_set_scanout_blob_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_set_scanout_blob_init(nullptr); }
    { struct virtio_gpu_resource_map_blob v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_resource_map_blob_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_resource_map_blob_init(nullptr); }
    { struct virtio_gpu_resp_map_info v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_resp_map_info_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_resp_map_info_init(nullptr); }
    { struct virtio_gpu_resource_unmap_blob v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_resource_unmap_blob_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_resource_unmap_blob_init(nullptr); }
    { struct virtio_gpu_box v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_box_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_box_init(nullptr); }
    { struct virtio_gpu_resource_create_3d v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_resource_create_3d_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_resource_create_3d_init(nullptr); }
    { struct virtio_gpu_ctx_create v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_ctx_create_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_ctx_create_init(nullptr); }
    { struct virtio_gpu_ctx_destroy v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_ctx_destroy_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_ctx_destroy_init(nullptr); }
    { struct virtio_gpu_ctx_resource v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_ctx_resource_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_ctx_resource_init(nullptr); }
    { struct virtio_gpu_transfer_host_3d v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_transfer_host_3d_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_transfer_host_3d_init(nullptr); }
    { struct virtio_gpu_cmd_submit v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_gpu_virtio_gpu_cmd_submit_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_gpu_virtio_gpu_cmd_submit_init(nullptr); }
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(test_new_public_api_null_and_wire());
    HS_VIRTIO_TEST_CHECK(run_semantic());
    return true;
}
int main(void){ return run()?0:1; }
