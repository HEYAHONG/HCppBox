#include "hs_virtio_sound_test_common.h"
static bool all_zero(const void *ptr, size_t len)
{
    const uint8_t *p = (const uint8_t *)ptr;
    for(size_t i = 0; i < len; i++) { if(p[i] != 0) { return false; } }
    return true;
}

static bool run_semantic(void)
{
    static int lock_tag = 0, irq_tag = 0, usr_tag = 0;
    hs_common_virtio_sound_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_sound_runtime_init(&rt);
    hs_common_virtio_sound_runtime_t rt_zero;
    memset(&rt_zero, 0, sizeof(rt_zero));
    rt_zero.transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
    HS_VIRTIO_TEST_CHECK(memcmp(&rt, &rt_zero, sizeof(rt)) == 0);
    hs_common_virtio_guest_mem_t mem; hs_common_virtio_lock_t lock;
    memset(&mem, 0, sizeof(mem)); memset(&lock, 0, sizeof(lock));
    mem.read = hs_virtio_test_mem_read_cb; mem.write = hs_virtio_test_mem_write_cb; mem.usr = &usr_tag;
    lock.lock = hs_virtio_test_lock_cb; lock.unlock = hs_virtio_test_unlock_cb; lock.usr = &lock_tag;
    hs_common_virtio_sound_runtime_set_io(&rt, &mem, &lock, hs_virtio_test_irq_cb, &irq_tag);
    hs_common_virtio_guest_mem_t mo; hs_common_virtio_lock_t lo;
    hs_common_virtio_irq_callback_t io = NULL; void *iuo = NULL;
    hs_common_virtio_sound_runtime_get_io(&rt, &mo, &lo, &io, &iuo);
    HS_VIRTIO_TEST_CHECK(memcmp(&mo, &mem, sizeof(mem)) == 0 && memcmp(&lo, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(io == hs_virtio_test_irq_cb && iuo == &irq_tag);
    hs_common_virtio_sound_runtime_set_transport_version(&rt, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_sound_runtime_get_transport_version(&rt) == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_sound_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL && rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_sound_runtime_get_transport_version(&rt) == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_sound_runtime_get_io(NULL, &mo, &lo, &io, &iuo);
    HS_VIRTIO_TEST_CHECK(mo.read == NULL && lo.lock == NULL && io == NULL && iuo == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_sound_runtime_get_transport_version(NULL) == 0u);

    hs_common_virtio_sound_jack_cfg_t jc;
    memset(&jc, 0xa5, sizeof(jc));
    hs_common_virtio_sound_jack_cfg_init(&jc);
    HS_VIRTIO_TEST_CHECK(all_zero(&jc, sizeof(jc)));
    hs_common_virtio_sound_jack_cfg_set_identity(&jc, 0x11, 1, 0x22, 0x33);
    uint32_t nid = 0, feat = 0, defc = 0, caps = 0;
    hs_common_virtio_sound_jack_cfg_get_identity(&jc, &nid, &feat, &defc, &caps);
    HS_VIRTIO_TEST_CHECK(nid == 0x11 && feat == 1 && defc == 0x22 && caps == 0x33);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_sound_jack_cfg_get_connected(&jc) == false);
    hs_common_virtio_sound_jack_cfg_set_connected(&jc, true);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_sound_jack_cfg_get_connected(&jc));
    HS_VIRTIO_TEST_CHECK(jc.hda_fn_nid == 0x11);
    hs_common_virtio_sound_jack_cfg_set_connected(NULL, true);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_sound_jack_cfg_get_connected(NULL) == false);

    hs_common_virtio_sound_stream_cfg_t st;
    memset(&st, 0xa5, sizeof(st));
    hs_common_virtio_sound_stream_cfg_init(&st);
    HS_VIRTIO_TEST_CHECK(all_zero(&st, sizeof(st)));
    hs_common_virtio_sound_stream_cfg_set_header(&st, 0x21, 0x14, 0x1ffffULL, 0xffffULL);
    uint32_t snid = 0, sfeat = 0; uint64_t formats = 0, rates = 0;
    hs_common_virtio_sound_stream_cfg_get_header(&st, &snid, &sfeat, &formats, &rates);
    HS_VIRTIO_TEST_CHECK(snid == 0x21 && sfeat == 0x14 && formats == 0x1ffffULL && rates == 0xffffULL);
    HS_VIRTIO_TEST_CHECK(st.direction == 0 && st.channels_min == 0);
    hs_common_virtio_sound_stream_cfg_set_format(&st, VIRTIO_SND_D_INPUT, 2, 8, 65536);
    uint8_t dir = 0, cmin = 0, cmax = 0; uint32_t mbb = 0;
    hs_common_virtio_sound_stream_cfg_get_format(&st, &dir, &cmin, &cmax, &mbb);
    HS_VIRTIO_TEST_CHECK(dir == VIRTIO_SND_D_INPUT && cmin == 2 && cmax == 8 && mbb == 65536);
    HS_VIRTIO_TEST_CHECK(st.hda_fn_nid == 0x21 && st.rates == 0xffffULL);

    hs_common_virtio_sound_chmap_cfg_t cm;
    memset(&cm, 0xa5, sizeof(cm));
    hs_common_virtio_sound_chmap_cfg_init(&cm);
    HS_VIRTIO_TEST_CHECK(all_zero(&cm, sizeof(cm)));
    hs_common_virtio_sound_chmap_cfg_set_header(&cm, 0x31, VIRTIO_SND_D_OUTPUT, 2);
    uint8_t cpos[VIRTIO_SND_CHMAP_MAX_SIZE];
    memset(cpos, 0x5a, sizeof(cpos));
    cpos[0] = VIRTIO_SND_CHMAP_FL; cpos[1] = VIRTIO_SND_CHMAP_FR;
    hs_common_virtio_sound_chmap_cfg_set_positions(&cm, cpos);
    uint8_t cpos_out[VIRTIO_SND_CHMAP_MAX_SIZE];
    memset(cpos_out, 0, sizeof(cpos_out));
    hs_common_virtio_sound_chmap_cfg_get_header(&cm, &nid, &dir, &cmin);
    hs_common_virtio_sound_chmap_cfg_get_positions(&cm, cpos_out);
    HS_VIRTIO_TEST_CHECK(nid == 0x31 && dir == VIRTIO_SND_D_OUTPUT && cmin == 2 &&
            cpos_out[0] == VIRTIO_SND_CHMAP_FL && cpos_out[1] == VIRTIO_SND_CHMAP_FR);

    hs_common_virtio_sound_ctl_cfg_t cc;
    memset(&cc, 0xa5, sizeof(cc));
    hs_common_virtio_sound_ctl_cfg_init(&cc);
    HS_VIRTIO_TEST_CHECK(all_zero(&cc, sizeof(cc)));
    hs_common_virtio_sound_ctl_cfg_set_header(&cc, 0x41, 2, VIRTIO_SND_CTL_TYPE_INTEGER,
            (1u << VIRTIO_SND_CTL_ACCESS_READ) | (1u << VIRTIO_SND_CTL_ACCESS_WRITE), 1, 0);
    uint32_t nid2 = 0, role = 0, type = 0, access = 0, count = 0, index = 0;
    hs_common_virtio_sound_ctl_cfg_get_header(&cc, &nid2, &role, &type, &access, &count, &index);
    HS_VIRTIO_TEST_CHECK(nid2 == 0x41 && role == 2 && type == VIRTIO_SND_CTL_TYPE_INTEGER &&
            access == ((1u << VIRTIO_SND_CTL_ACCESS_READ) | (1u << VIRTIO_SND_CTL_ACCESS_WRITE)) &&
            count == 1 && index == 0);
    hs_common_virtio_sound_ctl_cfg_set_name(&cc, "Volume");
    char name[44];
    memset(name, 0x5a, sizeof(name));
    hs_common_virtio_sound_ctl_cfg_get_name(&cc, name);
    HS_VIRTIO_TEST_CHECK(strcmp(name, "Volume") == 0 && name[7] == 0);
    hs_common_virtio_sound_ctl_cfg_set_integer(&cc, 0, 100, 1);
    uint32_t imin = 0, imax = 0, istep = 0;
    hs_common_virtio_sound_ctl_cfg_get_integer(&cc, &imin, &imax, &istep);
    HS_VIRTIO_TEST_CHECK(imin == 0 && imax == 100 && istep == 1 && cc.hda_fn_nid == 0x41);
    hs_common_virtio_sound_ctl_cfg_set_integer64(&cc, 0x100000001ULL, 0x200000002ULL, 3);
    uint64_t min64 = 0, max64 = 0, step64 = 0;
    hs_common_virtio_sound_ctl_cfg_get_integer64(&cc, &min64, &max64, &step64);
    HS_VIRTIO_TEST_CHECK(min64 == 0x100000001ULL && max64 == 0x200000002ULL && step64 == 3);
    hs_common_virtio_sound_ctl_cfg_set_enumerated(&cc, 7);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_sound_ctl_cfg_get_enumerated(&cc) == 7 && cc.role == 2);

    hs_common_virtio_sound_event_rec_t ev;
    memset(&ev, 0xa5, sizeof(ev));
    hs_common_virtio_sound_event_rec_init(&ev);
    HS_VIRTIO_TEST_CHECK(all_zero(&ev, sizeof(ev)));
    hs_common_virtio_sound_event_rec_set_all(&ev, VIRTIO_SND_EVT_CTL_NOTIFY, 3, 5);
    uint32_t evt = 0, earg0 = 0, earg1 = 0;
    hs_common_virtio_sound_event_rec_get_all(&ev, &evt, &earg0, &earg1);
    HS_VIRTIO_TEST_CHECK(evt == VIRTIO_SND_EVT_CTL_NOTIFY && earg0 == 3 && earg1 == 5);

    hs_common_virtio_sound_pcm_params_t pp;
    memset(&pp, 0xa5, sizeof(pp));
    hs_common_virtio_sound_pcm_params_init(&pp);
    HS_VIRTIO_TEST_CHECK(all_zero(&pp, sizeof(pp)));
    hs_common_virtio_sound_pcm_params_set_buffer(&pp, 4096, 1024, 0x14);
    uint32_t bb = 0, pb = 0, pf = 0;
    hs_common_virtio_sound_pcm_params_get_buffer(&pp, &bb, &pb, &pf);
    HS_VIRTIO_TEST_CHECK(bb == 4096 && pb == 1024 && pf == 0x14 && pp.channels == 0);
    hs_common_virtio_sound_pcm_params_set_format(&pp, 2, VIRTIO_SND_PCM_FMT_S16, VIRTIO_SND_PCM_RATE_48000);
    uint8_t chan = 0, fmt = 0, rate = 0;
    hs_common_virtio_sound_pcm_params_get_format(&pp, &chan, &fmt, &rate);
    HS_VIRTIO_TEST_CHECK(chan == 2 && fmt == VIRTIO_SND_PCM_FMT_S16 && rate == VIRTIO_SND_PCM_RATE_48000);
    HS_VIRTIO_TEST_CHECK(pp.buffer_bytes == 4096 && pp.features == 0x14);

    hs_common_virtio_sound_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_sound_backend_init(&backend);
    HS_VIRTIO_TEST_CHECK(all_zero(&backend, sizeof(backend)));
    hs_common_virtio_sound_backend_set_usr(&backend, &usr_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_sound_backend_get_usr(&backend) == &usr_tag);
    hs_common_virtio_sound_backend_set_config(&backend, 8, 1);
    uint32_t qs = 0, flags = 0;
    hs_common_virtio_sound_backend_get_config(&backend, &qs, &flags);
    HS_VIRTIO_TEST_CHECK(qs == 8 && flags == 1 && backend.jack_remap == NULL);
    hs_common_virtio_sound_jack_cfg_t jacks[2];
    hs_common_virtio_sound_jack_cfg_init(&jacks[0]);
    hs_common_virtio_sound_jack_cfg_init(&jacks[1]);
    jacks[0].hda_fn_nid = 0x11;
    hs_common_virtio_sound_backend_set_jacks(&backend, jacks, 2, hs_sound_mock_remap);
    const hs_common_virtio_sound_jack_cfg_t *jout = NULL; uint32_t jc_out = 0;
    decltype(hs_sound_mock_remap) *fp_remap = NULL;
    hs_common_virtio_sound_backend_get_jacks(&backend, &jout, &jc_out, &fp_remap);
    HS_VIRTIO_TEST_CHECK(jout == backend.jacks && jc_out == 2 && jout[0].hda_fn_nid == 0x11 &&
            fp_remap == hs_sound_mock_remap && backend.stream_count == 0);
    hs_common_virtio_sound_stream_cfg_t streams[2];
    hs_common_virtio_sound_stream_cfg_init(&streams[0]);
    hs_common_virtio_sound_stream_cfg_init(&streams[1]);
    hs_common_virtio_sound_backend_set_streams(&backend, streams, 2,
            hs_sound_mock_set_params, hs_sound_mock_prepare, hs_sound_mock_release,
            hs_sound_mock_start, hs_sound_mock_stop);
    const hs_common_virtio_sound_stream_cfg_t *sout = NULL; uint32_t sc_out = 0;
    decltype(hs_sound_mock_set_params) *fp_setp = NULL;
    decltype(hs_sound_mock_prepare) *fp_prep = NULL;
    decltype(hs_sound_mock_release) *fp_rel = NULL;
    decltype(hs_sound_mock_start) *fp_start = NULL;
    decltype(hs_sound_mock_stop) *fp_stop = NULL;
    hs_common_virtio_sound_backend_get_streams(&backend, &sout, &sc_out, &fp_setp, &fp_prep,
            &fp_rel, &fp_start, &fp_stop);
    HS_VIRTIO_TEST_CHECK(sout == backend.streams && sc_out == 2 && fp_setp == hs_sound_mock_set_params &&
            fp_prep == hs_sound_mock_prepare && fp_rel == hs_sound_mock_release &&
            fp_start == hs_sound_mock_start && fp_stop == hs_sound_mock_stop &&
            backend.jack_count == 2);
    hs_common_virtio_sound_backend_set_pcm_io_callbacks(&backend, hs_sound_mock_write, hs_sound_mock_read);
    decltype(hs_sound_mock_write) *fp_write = NULL;
    decltype(hs_sound_mock_read) *fp_read = NULL;
    hs_common_virtio_sound_backend_get_pcm_io_callbacks(&backend, &fp_write, &fp_read);
    HS_VIRTIO_TEST_CHECK(fp_write == hs_sound_mock_write && fp_read == hs_sound_mock_read &&
            backend.stream_count == 2);
    hs_common_virtio_sound_chmap_cfg_t chmaps[2];
    hs_common_virtio_sound_chmap_cfg_init(&chmaps[0]);
    hs_common_virtio_sound_chmap_cfg_init(&chmaps[1]);
    hs_common_virtio_sound_backend_set_chmaps(&backend, chmaps, 2);
    const hs_common_virtio_sound_chmap_cfg_t *cmout = NULL; uint32_t cmcount = 0;
    hs_common_virtio_sound_backend_get_chmaps(&backend, &cmout, &cmcount);
    HS_VIRTIO_TEST_CHECK(cmout == backend.chmaps && cmcount == 2 && backend.jack_count == 2);
    hs_common_virtio_sound_ctl_cfg_t ctl;
    hs_common_virtio_sound_ctl_cfg_init(&ctl);
    hs_common_virtio_sound_backend_set_controls(&backend, &ctl, 1,
            hs_sound_mock_ctl_read, hs_sound_mock_ctl_write, hs_sound_mock_enum_item,
            hs_sound_mock_tlv_info, hs_sound_mock_tlv_read, hs_sound_mock_tlv_write,
            hs_sound_mock_tlv_command);
    const hs_common_virtio_sound_ctl_cfg_t *ccout = NULL; uint32_t cccount = 0;
    decltype(hs_sound_mock_ctl_read) *fp_cread = NULL;
    decltype(hs_sound_mock_ctl_write) *fp_cwrite = NULL;
    decltype(hs_sound_mock_enum_item) *fp_enum = NULL;
    decltype(hs_sound_mock_tlv_info) *fp_tlvi = NULL;
    decltype(hs_sound_mock_tlv_read) *fp_tlvr = NULL;
    decltype(hs_sound_mock_tlv_write) *fp_tlvw = NULL;
    decltype(hs_sound_mock_tlv_command) *fp_tlvc = NULL;
    hs_common_virtio_sound_backend_get_controls(&backend, &ccout, &cccount, &fp_cread,
            &fp_cwrite, &fp_enum, &fp_tlvi, &fp_tlvr, &fp_tlvw, &fp_tlvc);
    HS_VIRTIO_TEST_CHECK(ccout == backend.controls && cccount == 1 &&
            fp_cread == hs_sound_mock_ctl_read && fp_cwrite == hs_sound_mock_ctl_write &&
            fp_enum == hs_sound_mock_enum_item && fp_tlvi == hs_sound_mock_tlv_info &&
            fp_tlvr == hs_sound_mock_tlv_read && fp_tlvw == hs_sound_mock_tlv_write &&
            fp_tlvc == hs_sound_mock_tlv_command && backend.chmap_count == 2);
    hs_common_virtio_sound_backend_set_event_callbacks(&backend,
            hs_sound_mock_poll_completions, hs_sound_mock_poll_events);
    decltype(hs_sound_mock_poll_completions) *fp_pcomp = NULL;
    decltype(hs_sound_mock_poll_events) *fp_pev = NULL;
    hs_common_virtio_sound_backend_get_event_callbacks(&backend, &fp_pcomp, &fp_pev);
    HS_VIRTIO_TEST_CHECK(fp_pcomp == hs_sound_mock_poll_completions && fp_pev == hs_sound_mock_poll_events &&
            backend.control_count == 1);
    hs_common_virtio_sound_backend_set_lifecycle_callbacks(&backend,
            hs_sound_mock_cancel, hs_sound_mock_reset);
    decltype(hs_sound_mock_cancel) *fp_cancel = NULL;
    decltype(hs_sound_mock_reset) *fp_reset = NULL;
    hs_common_virtio_sound_backend_get_lifecycle_callbacks(&backend, &fp_cancel, &fp_reset);
    HS_VIRTIO_TEST_CHECK(fp_cancel == hs_sound_mock_cancel && fp_reset == hs_sound_mock_reset &&
            backend.poll_events == hs_sound_mock_poll_events &&
            hs_common_virtio_sound_backend_get_usr(&backend) == &usr_tag);
    return true;
}


static bool test_new_public_api_null_and_wire(void)
{
    (void)hs_common_virtio_sound_runtime_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_runtime_set_io(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_runtime_get_io(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_runtime_set_transport_version(nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_runtime_get_transport_version(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_set_usr(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_jack_cfg_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_stream_cfg_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_chmap_cfg_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_ctl_cfg_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_event_rec_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_pcm_params_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_jack_cfg_set_identity(nullptr, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_jack_cfg_get_identity(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_jack_cfg_set_connected(nullptr, false);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_jack_cfg_get_connected(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_stream_cfg_set_header(nullptr, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_stream_cfg_get_header(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_stream_cfg_set_format(nullptr, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_stream_cfg_get_format(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_chmap_cfg_set_header(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_chmap_cfg_get_header(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_chmap_cfg_set_positions(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_chmap_cfg_get_positions(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_ctl_cfg_set_header(nullptr, 0, 0, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_ctl_cfg_get_header(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_ctl_cfg_set_name(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_ctl_cfg_get_name(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_ctl_cfg_set_integer(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_ctl_cfg_get_integer(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_ctl_cfg_set_integer64(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_ctl_cfg_get_integer64(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_ctl_cfg_set_enumerated(nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_ctl_cfg_get_enumerated(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_event_rec_set_all(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_event_rec_get_all(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_pcm_params_set_buffer(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_pcm_params_get_buffer(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_pcm_params_set_format(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_pcm_params_get_format(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_set_config(nullptr, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_get_config(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_set_jacks(nullptr, nullptr, 0, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_get_jacks(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_set_streams(nullptr, nullptr, 0, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_get_streams(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_set_pcm_io_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_get_pcm_io_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_set_chmaps(nullptr, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_get_chmaps(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_set_controls(nullptr, nullptr, 0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_get_controls(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_set_event_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_get_event_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_set_lifecycle_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_sound_backend_get_lifecycle_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    { struct virtio_snd_hdr v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_sound_virtio_snd_hdr_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_sound_virtio_snd_hdr_init(nullptr); }
    { struct virtio_snd_event v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_sound_virtio_snd_event_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_sound_virtio_snd_event_init(nullptr); }
    { struct virtio_snd_info v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_sound_virtio_snd_info_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_sound_virtio_snd_info_init(nullptr); }
    { struct virtio_snd_query_info v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_sound_virtio_snd_query_info_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_sound_virtio_snd_query_info_init(nullptr); }
    { struct virtio_snd_jack_hdr v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_sound_virtio_snd_jack_hdr_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_sound_virtio_snd_jack_hdr_init(nullptr); }
    { struct virtio_snd_jack_remap v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_sound_virtio_snd_jack_remap_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_sound_virtio_snd_jack_remap_init(nullptr); }
    { struct virtio_snd_pcm_hdr v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_sound_virtio_snd_pcm_hdr_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_sound_virtio_snd_pcm_hdr_init(nullptr); }
    { struct virtio_snd_pcm_set_params v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_sound_virtio_snd_pcm_set_params_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_sound_virtio_snd_pcm_set_params_init(nullptr); }
    { struct virtio_snd_pcm_xfer v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_sound_virtio_snd_pcm_xfer_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_sound_virtio_snd_pcm_xfer_init(nullptr); }
    { struct virtio_snd_pcm_status v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_sound_virtio_snd_pcm_status_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_sound_virtio_snd_pcm_status_init(nullptr); }
    { struct virtio_snd_ctl_hdr v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_sound_virtio_snd_ctl_hdr_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_sound_virtio_snd_ctl_hdr_init(nullptr); }
    { struct virtio_snd_ctl_iec958 v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_sound_virtio_snd_ctl_iec958_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_sound_virtio_snd_ctl_iec958_init(nullptr); }
    { struct virtio_snd_ctl_value v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_sound_virtio_snd_ctl_value_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_sound_virtio_snd_ctl_value_init(nullptr); }
    { struct virtio_snd_ctl_tlv v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_sound_virtio_snd_ctl_tlv_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_sound_virtio_snd_ctl_tlv_init(nullptr); }
    { struct virtio_snd_ctl_event v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_sound_virtio_snd_ctl_event_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_sound_virtio_snd_ctl_event_init(nullptr); }
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(test_new_public_api_null_and_wire());
    HS_VIRTIO_TEST_CHECK(run_semantic());
    return true;
}
int main(void){ return run()?0:1; }
