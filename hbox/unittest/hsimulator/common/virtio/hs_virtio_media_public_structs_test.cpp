#include "hs_virtio_media_test_common.h"
static bool all_zero(const void *ptr, size_t len)
{
    const uint8_t *p = (const uint8_t *)ptr;
    for(size_t i = 0; i < len; i++) { if(p[i] != 0) { return false; } }
    return true;
}

static bool run_semantic(void)
{
    static int lock_tag = 0, irq_tag = 0, usr_tag = 0;
    hs_common_virtio_media_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_media_runtime_init(&rt);
    hs_common_virtio_media_runtime_t rt_zero;
    memset(&rt_zero, 0, sizeof(rt_zero));
    rt_zero.transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
    HS_VIRTIO_TEST_CHECK(memcmp(&rt, &rt_zero, sizeof(rt)) == 0);
    hs_common_virtio_guest_mem_t mem; hs_common_virtio_lock_t lock;
    memset(&mem, 0, sizeof(mem)); memset(&lock, 0, sizeof(lock));
    mem.read = hs_virtio_test_mem_read_cb; mem.write = hs_virtio_test_mem_write_cb; mem.usr = &usr_tag;
    lock.lock = hs_virtio_test_lock_cb; lock.unlock = hs_virtio_test_unlock_cb; lock.usr = &lock_tag;
    hs_common_virtio_media_runtime_set_io(&rt, &mem, &lock, hs_virtio_test_irq_cb, &irq_tag);
    hs_common_virtio_guest_mem_t mo; hs_common_virtio_lock_t lo;
    hs_common_virtio_irq_callback_t io = NULL; void *iuo = NULL;
    hs_common_virtio_media_runtime_get_io(&rt, &mo, &lo, &io, &iuo);
    HS_VIRTIO_TEST_CHECK(memcmp(&mo, &mem, sizeof(mem)) == 0 && memcmp(&lo, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(io == hs_virtio_test_irq_cb && iuo == &irq_tag);
    hs_common_virtio_media_runtime_set_transport_version(&rt, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_media_runtime_get_transport_version(&rt) == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_media_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL && rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_media_runtime_get_transport_version(&rt) == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_media_runtime_get_io(NULL, &mo, &lo, &io, &iuo);
    HS_VIRTIO_TEST_CHECK(mo.read == NULL && lo.lock == NULL && io == NULL && iuo == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_media_runtime_get_transport_version(NULL) == 0u);

    hs_common_virtio_media_config_t cfg;
    memset(&cfg, 0xa5, sizeof(cfg));
    hs_common_virtio_media_config_init(&cfg);
    HS_VIRTIO_TEST_CHECK(all_zero(&cfg, sizeof(cfg)));
    hs_common_virtio_media_config_set_caps(&cfg, 0x04000001u, 2);
    uint32_t dcaps = 0, dtype = 0;
    hs_common_virtio_media_config_get_caps(&cfg, &dcaps, &dtype);
    HS_VIRTIO_TEST_CHECK(dcaps == 0x04000001u && dtype == 2 && cfg.card[0] == 0);
    uint8_t card_in[32];
    memset(card_in, 0, sizeof(card_in));
    memcpy(card_in, "virtio-media", 12);
    hs_common_virtio_media_config_set_card(&cfg, card_in);
    uint8_t card_out[32];
    memset(card_out, 0x5a, sizeof(card_out));
    hs_common_virtio_media_config_get_card(&cfg, card_out);
    HS_VIRTIO_TEST_CHECK(memcmp(card_out, card_in, 32) == 0 && cfg.device_type == 2);

    static uint8_t epayload[4] = {9, 8, 7, 6};
    hs_common_virtio_media_event_rec_t ev;
    memset(&ev, 0xa5, sizeof(ev));
    hs_common_virtio_media_event_rec_init(&ev);
    HS_VIRTIO_TEST_CHECK(all_zero(&ev, sizeof(ev)));
    hs_common_virtio_media_event_rec_set_header(&ev, VIRTIO_MEDIA_EVT_ERROR, 5, 22);
    uint32_t ekind = 0, esid = 0, eerr = 0;
    hs_common_virtio_media_event_rec_get_header(&ev, &ekind, &esid, &eerr);
    HS_VIRTIO_TEST_CHECK(ekind == VIRTIO_MEDIA_EVT_ERROR && esid == 5 && eerr == 22 && ev.payload == NULL);
    hs_common_virtio_media_event_rec_set_payload(&ev, epayload, sizeof(epayload));
    const uint8_t *epl = NULL; uint32_t epl_len = 0;
    hs_common_virtio_media_event_rec_get_payload(&ev, &epl, &epl_len);
    HS_VIRTIO_TEST_CHECK(epl == epayload && epl_len == sizeof(epayload) && ev.kind == VIRTIO_MEDIA_EVT_ERROR);

    hs_common_virtio_media_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_media_backend_init(&backend);
    HS_VIRTIO_TEST_CHECK(all_zero(&backend, sizeof(backend)));
    hs_common_virtio_media_backend_set_usr(&backend, &usr_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_media_backend_get_usr(&backend) == &usr_tag);
    hs_common_virtio_media_backend_set_config_event(&backend, 8, 0x80000, 0x10000, &cfg,
            hs_media_mock_get_config, NULL, hs_media_mock_poll_events);
    uint32_t qs = 0; uint64_t sbase = 0, ssize = 0;
    hs_common_virtio_media_config_t cfg_out;
    decltype(hs_media_mock_get_config) *fp_getcfg = NULL;
    decltype(hs_media_mock_poll_events) *fp_pev = NULL;
    hs_common_virtio_media_backend_get_config_event(&backend, &qs, &sbase, &ssize, &cfg_out,
            &fp_getcfg, NULL, &fp_pev);
    HS_VIRTIO_TEST_CHECK(qs == 8 && sbase == 0x80000 && ssize == 0x10000 &&
            memcmp(&cfg_out, &cfg, sizeof(cfg)) == 0 && fp_getcfg == hs_media_mock_get_config &&
            fp_pev == hs_media_mock_poll_events);
    HS_VIRTIO_TEST_CHECK(backend.session_open == NULL && backend.ioctl == NULL &&
            backend.poll_completions == NULL && backend.cancel == NULL);
    hs_common_virtio_media_backend_set_session_callbacks(&backend,
            hs_media_mock_session_open, hs_media_mock_session_close);
    decltype(hs_media_mock_session_open) *fp_open = NULL;
    decltype(hs_media_mock_session_close) *fp_close = NULL;
    hs_common_virtio_media_backend_get_session_callbacks(&backend, &fp_open, &fp_close);
    HS_VIRTIO_TEST_CHECK(fp_open == hs_media_mock_session_open && fp_close == hs_media_mock_session_close &&
            backend.get_config == hs_media_mock_get_config);
    hs_common_virtio_media_backend_set_ioctl_callback(&backend, hs_media_mock_ioctl);
    decltype(hs_media_mock_ioctl) *fp_ioctl = NULL;
    hs_common_virtio_media_backend_get_ioctl_callback(&backend, &fp_ioctl);
    HS_VIRTIO_TEST_CHECK(fp_ioctl == hs_media_mock_ioctl && backend.session_open == hs_media_mock_session_open);
    hs_common_virtio_media_backend_set_mmap_callback(&backend, hs_media_mock_mmap);
    decltype(hs_media_mock_mmap) *fp_mmap = NULL;
    hs_common_virtio_media_backend_get_mmap_callback(&backend, &fp_mmap);
    HS_VIRTIO_TEST_CHECK(fp_mmap == hs_media_mock_mmap && backend.ioctl == hs_media_mock_ioctl);
    hs_common_virtio_media_backend_set_munmap_callback(&backend, hs_media_mock_munmap);
    decltype(hs_media_mock_munmap) *fp_munmap = NULL;
    hs_common_virtio_media_backend_get_munmap_callback(&backend, &fp_munmap);
    HS_VIRTIO_TEST_CHECK(fp_munmap == hs_media_mock_munmap && backend.mmap == hs_media_mock_mmap);
    hs_common_virtio_media_backend_set_poll_completion_callbacks(&backend,
            hs_media_mock_poll_completions);
    decltype(hs_media_mock_poll_completions) *fp_pcomp = NULL;
    hs_common_virtio_media_backend_get_poll_completion_callbacks(&backend, &fp_pcomp);
    HS_VIRTIO_TEST_CHECK(fp_pcomp == hs_media_mock_poll_completions &&
            backend.poll_events == hs_media_mock_poll_events);
    hs_common_virtio_media_backend_set_lifecycle_callbacks(&backend,
            hs_media_mock_cancel, hs_media_mock_reset);
    decltype(hs_media_mock_cancel) *fp_cancel = NULL;
    decltype(hs_media_mock_reset) *fp_reset = NULL;
    hs_common_virtio_media_backend_get_lifecycle_callbacks(&backend, &fp_cancel, &fp_reset);
    HS_VIRTIO_TEST_CHECK(fp_cancel == hs_media_mock_cancel && fp_reset == hs_media_mock_reset &&
            backend.poll_completions == hs_media_mock_poll_completions &&
            hs_common_virtio_media_backend_get_usr(&backend) == &usr_tag);
    return true;
}


static bool test_new_public_api_null_and_wire(void)
{
    (void)hs_common_virtio_media_runtime_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_runtime_set_io(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_runtime_get_io(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_runtime_set_transport_version(nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_runtime_get_transport_version(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_backend_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_backend_set_usr(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_config_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_config_set_caps(nullptr, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_config_get_caps(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_config_set_card(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_config_get_card(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_event_rec_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_event_rec_set_header(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_event_rec_get_header(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_event_rec_set_payload(nullptr, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_event_rec_get_payload(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_backend_set_config_event(nullptr, 0, 0, 0, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_backend_get_config_event(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_backend_set_session_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_backend_get_session_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_backend_set_ioctl_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_backend_get_ioctl_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_backend_set_mmap_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_backend_get_mmap_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_backend_set_munmap_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_backend_get_munmap_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_backend_set_poll_completion_callbacks(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_backend_get_poll_completion_callbacks(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_backend_set_lifecycle_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_media_backend_get_lifecycle_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    { struct virtio_media_cmd_header v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_media_virtio_media_cmd_header_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_media_virtio_media_cmd_header_init(nullptr); }
    { struct virtio_media_resp_header v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_media_virtio_media_resp_header_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_media_virtio_media_resp_header_init(nullptr); }
    { struct virtio_media_cmd_open v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_media_virtio_media_cmd_open_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_media_virtio_media_cmd_open_init(nullptr); }
    { struct virtio_media_resp_open v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_media_virtio_media_resp_open_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_media_virtio_media_resp_open_init(nullptr); }
    { struct virtio_media_cmd_close v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_media_virtio_media_cmd_close_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_media_virtio_media_cmd_close_init(nullptr); }
    { struct virtio_media_cmd_ioctl v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_media_virtio_media_cmd_ioctl_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_media_virtio_media_cmd_ioctl_init(nullptr); }
    { struct virtio_media_resp_ioctl v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_media_virtio_media_resp_ioctl_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_media_virtio_media_resp_ioctl_init(nullptr); }
    { struct virtio_media_cmd_mmap v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_media_virtio_media_cmd_mmap_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_media_virtio_media_cmd_mmap_init(nullptr); }
    { struct virtio_media_resp_mmap v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_media_virtio_media_resp_mmap_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_media_virtio_media_resp_mmap_init(nullptr); }
    { struct virtio_media_cmd_munmap v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_media_virtio_media_cmd_munmap_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_media_virtio_media_cmd_munmap_init(nullptr); }
    { struct virtio_media_resp_munmap v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_media_virtio_media_resp_munmap_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_media_virtio_media_resp_munmap_init(nullptr); }
    { struct virtio_media_sg_entry v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_media_virtio_media_sg_entry_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_media_virtio_media_sg_entry_init(nullptr); }
    { struct virtio_media_event_header v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_media_virtio_media_event_header_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_media_virtio_media_event_header_init(nullptr); }
    { struct virtio_media_event_error v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_media_virtio_media_event_error_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_media_virtio_media_event_error_init(nullptr); }
    { struct virtio_media_event_dqbuf v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_media_virtio_media_event_dqbuf_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_media_virtio_media_event_dqbuf_init(nullptr); }
    { struct virtio_media_event_event v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_media_virtio_media_event_event_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_media_virtio_media_event_event_init(nullptr); }
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(test_new_public_api_null_and_wire());
    HS_VIRTIO_TEST_CHECK(run_semantic());
    return true;
}
int main(void){ return run()?0:1; }
