#include "hs_virtio_crypto_test_common.h"
static bool all_zero(const void *ptr, size_t len)
{
    const uint8_t *p = (const uint8_t *)ptr;
    for(size_t i = 0; i < len; i++) { if(p[i] != 0) { return false; } }
    return true;
}

static bool run_semantic(void)
{
    static int lock_tag = 0, irq_tag = 0, usr_tag = 0;
    hs_common_virtio_crypto_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_crypto_runtime_init(&rt);
    hs_common_virtio_crypto_runtime_t rt_zero;
    memset(&rt_zero, 0, sizeof(rt_zero));
    rt_zero.transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
    HS_VIRTIO_TEST_CHECK(memcmp(&rt, &rt_zero, sizeof(rt)) == 0);
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    memset(&mem, 0, sizeof(mem)); memset(&lock, 0, sizeof(lock));
    mem.read = hs_virtio_test_mem_read_cb; mem.write = hs_virtio_test_mem_write_cb; mem.usr = &usr_tag;
    lock.lock = hs_virtio_test_lock_cb; lock.unlock = hs_virtio_test_unlock_cb; lock.usr = &lock_tag;
    hs_common_virtio_crypto_runtime_set_io(&rt, &mem, &lock, hs_virtio_test_irq_cb, &irq_tag);
    hs_common_virtio_guest_mem_t mo; hs_common_virtio_lock_t lo;
    hs_common_virtio_irq_callback_t io = NULL; void *iuo = NULL;
    hs_common_virtio_crypto_runtime_get_io(&rt, &mo, &lo, &io, &iuo);
    HS_VIRTIO_TEST_CHECK(memcmp(&mo, &mem, sizeof(mem)) == 0 && memcmp(&lo, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(io == hs_virtio_test_irq_cb && iuo == &irq_tag);
    hs_common_virtio_crypto_runtime_set_transport_version(&rt, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_crypto_runtime_get_transport_version(&rt) == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_crypto_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL && rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_crypto_runtime_get_io(NULL, &mo, &lo, &io, &iuo);
    HS_VIRTIO_TEST_CHECK(mo.read == NULL && lo.lock == NULL && io == NULL && iuo == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_crypto_runtime_get_transport_version(NULL) == 0u);

    hs_common_virtio_crypto_caps_t caps;
    memset(&caps, 0xa5, sizeof(caps));
    hs_common_virtio_crypto_caps_init(&caps);
    HS_VIRTIO_TEST_CHECK(all_zero(&caps, sizeof(caps)));
    hs_common_virtio_crypto_caps_set_services(&caps, 0x1fu);
    uint32_t services = 0;
    hs_common_virtio_crypto_caps_get_services(&caps, &services);
    HS_VIRTIO_TEST_CHECK(services == 0x1fu && caps.cipher_algo_l == 0 && caps.revision_1 == 0);
    hs_common_virtio_crypto_caps_set_algorithms(&caps, 1, 2, 3, 4, 5, 6, 7);
    uint32_t cal = 0, cah = 0, hal = 0, mal = 0, mah = 0, aal = 0, kal = 0;
    hs_common_virtio_crypto_caps_get_algorithms(&caps, &cal, &cah, &hal, &mal, &mah, &aal, &kal);
    HS_VIRTIO_TEST_CHECK(cal == 1 && cah == 2 && hal == 3 && mal == 4 && mah == 5 && aal == 6 && kal == 7);
    HS_VIRTIO_TEST_CHECK(caps.services == 0x1fu && caps.max_size == 0);
    hs_common_virtio_crypto_caps_set_limits(&caps, 2, 32, 64, 0x100000);
    uint32_t mdq = 0, mck = 0, mak = 0; uint64_t ms = 0;
    hs_common_virtio_crypto_caps_get_limits(&caps, &mdq, &mck, &mak, &ms);
    HS_VIRTIO_TEST_CHECK(mdq == 2 && mck == 32 && mak == 64 && ms == 0x100000);
    HS_VIRTIO_TEST_CHECK(caps.services == 0x1fu && caps.cipher_algo_h == 2);
    hs_common_virtio_crypto_caps_set_features(&caps, true, false, true, false, true, false, true);
    bool rev = false, sc = false, sh = false, sm = false, sa = false, sak = false, hr = false;
    hs_common_virtio_crypto_caps_get_features(&caps, &rev, &sc, &sh, &sm, &sa, &sak, &hr);
    HS_VIRTIO_TEST_CHECK(rev && !sc && sh && !sm && sa && !sak && hr);
    HS_VIRTIO_TEST_CHECK(caps.max_dataqueues == 2 && caps.max_size == 0x100000);

    hs_common_virtio_crypto_session_params_t sp;
    memset(&sp, 0xa5, sizeof(sp));
    hs_common_virtio_crypto_session_params_init(&sp);
    HS_VIRTIO_TEST_CHECK(all_zero(&sp, sizeof(sp)));
    hs_common_virtio_crypto_session_params_set_service(&sp, 2, 3, 4);
    uint32_t sp_service = 0, sp_algo = 0, sp_op = 0;
    hs_common_virtio_crypto_session_params_get_service(&sp, &sp_service, &sp_algo, &sp_op);
    HS_VIRTIO_TEST_CHECK(sp_service == 2 && sp_algo == 3 && sp_op == 4 && sp.sym_op_type == 0);
    hs_common_virtio_crypto_session_params_set_symmetric(&sp, 1, 2, 3, 4, 5, 6, 7, 8, 9);
    uint32_t sym[9] = {0};
    hs_common_virtio_crypto_session_params_get_symmetric(&sp, &sym[0], &sym[1], &sym[2], &sym[3],
            &sym[4], &sym[5], &sym[6], &sym[7], &sym[8]);
    HS_VIRTIO_TEST_CHECK(sym[0] == 1 && sym[1] == 2 && sym[2] == 3 && sym[3] == 4 && sym[4] == 5 &&
            sym[5] == 6 && sym[6] == 7 && sym[7] == 8 && sym[8] == 9);
    HS_VIRTIO_TEST_CHECK(sp.service == 2 && sp.op == 4);
    hs_common_virtio_crypto_session_params_set_asymmetric(&sp, 10, 11, 12, 13);
    uint32_t pad = 0, hash = 0, curve = 0, kt = 0;
    hs_common_virtio_crypto_session_params_get_asymmetric(&sp, &pad, &hash, &curve, &kt);
    HS_VIRTIO_TEST_CHECK(pad == 10 && hash == 11 && curve == 12 && kt == 13 && sp.sym_op_type == 1);

    static uint8_t buf[64];
    hs_common_virtio_crypto_hash_args_t ha;
    memset(&ha, 0xa5, sizeof(ha));
    hs_common_virtio_crypto_hash_args_init(&ha);
    HS_VIRTIO_TEST_CHECK(all_zero(&ha, sizeof(ha)));
    hs_common_virtio_crypto_hash_args_set_context(&ha, 7, &buf[0]);
    uint64_t htok = 0; void *hctx = NULL;
    hs_common_virtio_crypto_hash_args_get_context(&ha, &htok, &hctx);
    HS_VIRTIO_TEST_CHECK(htok == 7 && hctx == &buf[0]);
    hs_common_virtio_crypto_hash_args_set_request(&ha, 4, &buf[1], 16);
    uint32_t halg = 0, slen = 0; const uint8_t *src = NULL;
    hs_common_virtio_crypto_hash_args_get_request(&ha, &halg, &src, &slen);
    HS_VIRTIO_TEST_CHECK(halg == 4 && src == &buf[1] && slen == 16 && ha.out == NULL);
    hs_common_virtio_crypto_hash_args_set_output(&ha, &buf[2], 32, 8);
    uint8_t *out = NULL; uint32_t ocap = 0, olen = 0;
    hs_common_virtio_crypto_hash_args_get_output(&ha, &out, &ocap, &olen);
    HS_VIRTIO_TEST_CHECK(out == &buf[2] && ocap == 32 && olen == 8 && ha.algo == 4);

    hs_common_virtio_crypto_mac_args_t ma;
    memset(&ma, 0xa5, sizeof(ma));
    hs_common_virtio_crypto_mac_args_init(&ma);
    HS_VIRTIO_TEST_CHECK(all_zero(&ma, sizeof(ma)));
    hs_common_virtio_crypto_mac_args_set_context(&ma, 8, &buf[3]);
    hs_common_virtio_crypto_mac_args_set_algorithm(&ma, 9);
    hs_common_virtio_crypto_mac_args_set_auth_key(&ma, &buf[4], 12);
    hs_common_virtio_crypto_mac_args_set_input(&ma, &buf[5], 20);
    hs_common_virtio_crypto_mac_args_set_output(&ma, &buf[6], 16, 5);
    uint64_t mtok = 0; void *mctx = NULL; uint32_t malgo = 0, akl = 0, msl = 0, moc = 0, mol = 0;
    const uint8_t *ak = NULL, *msrc = NULL; uint8_t *mout = NULL;
    hs_common_virtio_crypto_mac_args_get_context(&ma, &mtok, &mctx);
    hs_common_virtio_crypto_mac_args_get_algorithm(&ma, &malgo);
    hs_common_virtio_crypto_mac_args_get_auth_key(&ma, &ak, &akl);
    hs_common_virtio_crypto_mac_args_get_input(&ma, &msrc, &msl);
    hs_common_virtio_crypto_mac_args_get_output(&ma, &mout, &moc, &mol);
    HS_VIRTIO_TEST_CHECK(mtok == 8 && mctx == &buf[3] && malgo == 9 && ak == &buf[4] && akl == 12 &&
            msrc == &buf[5] && msl == 20 && mout == &buf[6] && moc == 16 && mol == 5);

    hs_common_virtio_crypto_cipher_args_t ca;
    memset(&ca, 0xa5, sizeof(ca));
    hs_common_virtio_crypto_cipher_args_init(&ca);
    HS_VIRTIO_TEST_CHECK(all_zero(&ca, sizeof(ca)));
    hs_common_virtio_crypto_cipher_args_set_context(&ca, 10, &buf[7]);
    hs_common_virtio_crypto_cipher_args_set_algorithm(&ca, 1, 2, 3, 4, 5);
    hs_common_virtio_crypto_cipher_args_set_hash(&ca, 6, 7);
    hs_common_virtio_crypto_cipher_args_set_cipher_key(&ca, &buf[8], 8);
    hs_common_virtio_crypto_cipher_args_set_auth_key(&ca, &buf[9], 9);
    hs_common_virtio_crypto_cipher_args_set_iv(&ca, &buf[10], 10);
    hs_common_virtio_crypto_cipher_args_set_src(&ca, &buf[11], 11);
    hs_common_virtio_crypto_cipher_args_set_aad(&ca, &buf[12], 12);
    hs_common_virtio_crypto_cipher_args_set_offsets(&ca, 13, 14, 15, 16);
    hs_common_virtio_crypto_cipher_args_set_output(&ca, &buf[13], 17, 18, &buf[14], 19, 20);
    uint64_t ctok = 0; void *cctx = NULL; uint32_t v[32] = {0};
    const uint8_t *p1 = NULL, *p2 = NULL, *p3 = NULL, *p4 = NULL, *p5 = NULL;
    uint8_t *d1 = NULL, *d2 = NULL;
    hs_common_virtio_crypto_cipher_args_get_context(&ca, &ctok, &cctx);
    hs_common_virtio_crypto_cipher_args_get_algorithm(&ca, &v[0], &v[1], &v[2], &v[3], &v[4]);
    hs_common_virtio_crypto_cipher_args_get_hash(&ca, &v[5], &v[6]);
    hs_common_virtio_crypto_cipher_args_get_cipher_key(&ca, &p1, &v[7]);
    hs_common_virtio_crypto_cipher_args_get_auth_key(&ca, &p2, &v[8]);
    hs_common_virtio_crypto_cipher_args_get_iv(&ca, &p3, &v[9]);
    hs_common_virtio_crypto_cipher_args_get_src(&ca, &p4, &v[10]);
    hs_common_virtio_crypto_cipher_args_get_aad(&ca, &p5, &v[11]);
    hs_common_virtio_crypto_cipher_args_get_offsets(&ca, &v[12], &v[13], &v[14], &v[15]);
    hs_common_virtio_crypto_cipher_args_get_output(&ca, &d1, &v[16], &v[17], &d2, &v[18], &v[19]);
    HS_VIRTIO_TEST_CHECK(ctok == 10 && cctx == &buf[7] && v[0] == 1 && v[1] == 2 && v[2] == 3 &&
            v[3] == 4 && v[4] == 5 && v[5] == 6 && v[6] == 7 && p1 == &buf[8] && v[7] == 8 &&
            p2 == &buf[9] && v[8] == 9 && p3 == &buf[10] && v[9] == 10 && p4 == &buf[11] &&
            v[10] == 11 && p5 == &buf[12] && v[11] == 12 && v[12] == 13 && v[13] == 14 &&
            v[14] == 15 && v[15] == 16 && d1 == &buf[13] && v[16] == 17 && v[17] == 18 &&
            d2 == &buf[14] && v[18] == 19 && v[19] == 20);

    hs_common_virtio_crypto_aead_args_t aa;
    memset(&aa, 0xa5, sizeof(aa));
    hs_common_virtio_crypto_aead_args_init(&aa);
    HS_VIRTIO_TEST_CHECK(all_zero(&aa, sizeof(aa)));
    hs_common_virtio_crypto_aead_args_set_context(&aa, 11, &buf[15]);
    hs_common_virtio_crypto_aead_args_set_algorithm(&aa, 2, 3, 4);
    hs_common_virtio_crypto_aead_args_set_key(&aa, &buf[16], 16);
    hs_common_virtio_crypto_aead_args_set_iv(&aa, &buf[17], 12);
    hs_common_virtio_crypto_aead_args_set_input(&aa, &buf[18], 24);
    hs_common_virtio_crypto_aead_args_set_aad(&aa, &buf[19], 6);
    hs_common_virtio_crypto_aead_args_set_output(&aa, &buf[20], 32, 13);
    uint64_t atok = 0; void *actx = NULL; uint32_t av[10] = {0};
    const uint8_t *ap[5] = {NULL, NULL, NULL, NULL, NULL}; uint8_t *aout = NULL;
    hs_common_virtio_crypto_aead_args_get_context(&aa, &atok, &actx);
    hs_common_virtio_crypto_aead_args_get_algorithm(&aa, &av[0], &av[1], &av[2]);
    hs_common_virtio_crypto_aead_args_get_key(&aa, &ap[0], &av[3]);
    hs_common_virtio_crypto_aead_args_get_iv(&aa, &ap[1], &av[4]);
    hs_common_virtio_crypto_aead_args_get_input(&aa, &ap[2], &av[5]);
    hs_common_virtio_crypto_aead_args_get_aad(&aa, &ap[3], &av[6]);
    hs_common_virtio_crypto_aead_args_get_output(&aa, &aout, &av[7], &av[8]);
    HS_VIRTIO_TEST_CHECK(atok == 11 && actx == &buf[15] && av[0] == 2 && av[1] == 3 && av[2] == 4 &&
            ap[0] == &buf[16] && av[3] == 16 && ap[1] == &buf[17] && av[4] == 12 &&
            ap[2] == &buf[18] && av[5] == 24 && ap[3] == &buf[19] && av[6] == 6 &&
            aout == &buf[20] && av[7] == 32 && av[8] == 13);

    hs_common_virtio_crypto_akcipher_args_t ka;
    memset(&ka, 0xa5, sizeof(ka));
    hs_common_virtio_crypto_akcipher_args_init(&ka);
    HS_VIRTIO_TEST_CHECK(all_zero(&ka, sizeof(ka)));
    hs_common_virtio_crypto_akcipher_args_set_context(&ka, 12, &buf[21]);
    hs_common_virtio_crypto_akcipher_args_set_algorithm(&ka, 4, 5, 6);
    hs_common_virtio_crypto_akcipher_args_set_key(&ka, &buf[22], 22);
    hs_common_virtio_crypto_akcipher_args_set_params(&ka, 7, 8, 9);
    hs_common_virtio_crypto_akcipher_args_set_input(&ka, &buf[23], 23, 33);
    hs_common_virtio_crypto_akcipher_args_set_output(&ka, &buf[24], 44, 14);
    uint64_t ktok = 0; void *kctx = NULL; uint32_t kv[12] = {0}; const uint8_t *kp = NULL; uint8_t *kout = NULL;
    hs_common_virtio_crypto_akcipher_args_get_context(&ka, &ktok, &kctx);
    hs_common_virtio_crypto_akcipher_args_get_algorithm(&ka, &kv[0], &kv[1], &kv[2]);
    hs_common_virtio_crypto_akcipher_args_get_key(&ka, &kp, &kv[3]);
    hs_common_virtio_crypto_akcipher_args_get_params(&ka, &kv[4], &kv[5], &kv[6]);
    hs_common_virtio_crypto_akcipher_args_get_input(&ka, &kp, &kv[7], &kv[8]);
    hs_common_virtio_crypto_akcipher_args_get_output(&ka, &kout, &kv[9], &kv[10]);
    HS_VIRTIO_TEST_CHECK(ktok == 12 && kctx == &buf[21] && kv[0] == 4 && kv[1] == 5 && kv[2] == 6 &&
            kv[3] == 22 && kv[4] == 7 && kv[5] == 8 && kv[6] == 9 && kv[7] == 23 && kv[8] == 33 &&
            kout == &buf[24] && kv[9] == 44 && kv[10] == 14);

    hs_common_virtio_crypto_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_crypto_backend_init(&backend);
    HS_VIRTIO_TEST_CHECK(all_zero(&backend, sizeof(backend)));
    hs_common_virtio_crypto_backend_set_usr(&backend, &usr_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_crypto_backend_get_usr(&backend) == &usr_tag);
    hs_common_virtio_crypto_backend_set_caps_ready(&backend, &caps, 32, NULL, hs_crypto_mock_is_ready);
    hs_common_virtio_crypto_caps_t bcaps; uint32_t bqs = 0;
    decltype(hs_crypto_mock_is_ready) *fp_ready = NULL;
    hs_common_virtio_crypto_backend_get_caps_ready(&backend, &bcaps, &bqs, NULL, &fp_ready);
    HS_VIRTIO_TEST_CHECK(memcmp(&bcaps, &caps, sizeof(caps)) == 0 && bqs == 32 && fp_ready == hs_crypto_mock_is_ready);
    HS_VIRTIO_TEST_CHECK(backend.session_create == NULL && backend.hash == NULL && backend.cancel == NULL);
    hs_common_virtio_crypto_backend_set_session_callbacks(&backend, hs_crypto_mock_session_create, hs_crypto_mock_session_destroy);
    hs_common_virtio_crypto_backend_set_hash_callback(&backend, hs_crypto_mock_hash);
    hs_common_virtio_crypto_backend_set_mac_callback(&backend, hs_crypto_mock_mac);
    hs_common_virtio_crypto_backend_set_cipher_callback(&backend, hs_crypto_mock_cipher);
    hs_common_virtio_crypto_backend_set_aead_callback(&backend, hs_crypto_mock_aead);
    hs_common_virtio_crypto_backend_set_akcipher_callback(&backend, hs_crypto_mock_akcipher);
    hs_common_virtio_crypto_backend_set_ipsec_callback(&backend, NULL);
    hs_common_virtio_crypto_backend_set_completion_callback(&backend, hs_crypto_mock_poll_completions);
    hs_common_virtio_crypto_backend_set_lifecycle_callbacks(&backend, hs_crypto_mock_cancel, hs_crypto_mock_reset);
    decltype(hs_crypto_mock_session_create) *fp_sc = NULL;
    decltype(hs_crypto_mock_session_destroy) *fp_sd = NULL;
    hs_common_virtio_crypto_backend_get_session_callbacks(&backend, &fp_sc, &fp_sd);
    HS_VIRTIO_TEST_CHECK(fp_sc == hs_crypto_mock_session_create && fp_sd == hs_crypto_mock_session_destroy);
    decltype(hs_crypto_mock_hash) *fp_hash = NULL;
    decltype(hs_crypto_mock_mac) *fp_mac = NULL;
    decltype(hs_crypto_mock_cipher) *fp_cipher = NULL;
    decltype(hs_crypto_mock_aead) *fp_aead = NULL;
    decltype(hs_crypto_mock_akcipher) *fp_ak = NULL;
    decltype(hs_crypto_mock_poll_completions) *fp_comp = NULL;
    decltype(hs_crypto_mock_cancel) *fp_cancel = NULL;
    decltype(hs_crypto_mock_reset) *fp_reset = NULL;
    hs_common_virtio_crypto_backend_get_hash_callback(&backend, &fp_hash);
    hs_common_virtio_crypto_backend_get_mac_callback(&backend, &fp_mac);
    hs_common_virtio_crypto_backend_get_cipher_callback(&backend, &fp_cipher);
    hs_common_virtio_crypto_backend_get_aead_callback(&backend, &fp_aead);
    hs_common_virtio_crypto_backend_get_akcipher_callback(&backend, &fp_ak);
    hs_common_virtio_crypto_backend_get_completion_callback(&backend, &fp_comp);
    hs_common_virtio_crypto_backend_get_lifecycle_callbacks(&backend, &fp_cancel, &fp_reset);
    int (*fp_ipsec)(hs_common_virtio_crypto_t *, uintptr_t, const uint8_t *, uint32_t, uint8_t *, uint32_t, uint32_t *) = NULL;
    hs_common_virtio_crypto_backend_get_ipsec_callback(&backend, &fp_ipsec);
    HS_VIRTIO_TEST_CHECK(fp_hash == hs_crypto_mock_hash && fp_mac == hs_crypto_mock_mac &&
            fp_cipher == hs_crypto_mock_cipher && fp_aead == hs_crypto_mock_aead &&
            fp_ak == hs_crypto_mock_akcipher && fp_comp == hs_crypto_mock_poll_completions &&
            fp_cancel == hs_crypto_mock_cancel && fp_reset == hs_crypto_mock_reset && fp_ipsec == NULL);
    HS_VIRTIO_TEST_CHECK(backend.is_ready == hs_crypto_mock_is_ready && backend.session_create == hs_crypto_mock_session_create);
    return true;
}


static bool test_new_public_api_null_and_wire(void)
{
    (void)hs_common_virtio_crypto_runtime_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_runtime_set_io(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_runtime_get_io(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_runtime_set_transport_version(nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_runtime_get_transport_version(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_set_usr(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_caps_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_session_params_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_hash_args_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_mac_args_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_aead_args_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_akcipher_args_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_caps_set_services(nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_caps_get_services(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_caps_set_algorithms(nullptr, 0, 0, 0, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_caps_get_algorithms(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_caps_set_limits(nullptr, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_caps_get_limits(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_caps_set_features(nullptr, false, false, false, false, false, false, false);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_caps_get_features(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_session_params_set_service(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_session_params_get_service(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_session_params_set_symmetric(nullptr, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_session_params_get_symmetric(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_session_params_set_asymmetric(nullptr, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_session_params_get_asymmetric(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_hash_args_set_context(nullptr, 0, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_hash_args_get_context(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_mac_args_set_context(nullptr, 0, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_mac_args_get_context(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_set_context(nullptr, 0, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_get_context(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_aead_args_set_context(nullptr, 0, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_aead_args_get_context(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_akcipher_args_set_context(nullptr, 0, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_akcipher_args_get_context(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_hash_args_set_request(nullptr, 0, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_hash_args_get_request(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_hash_args_set_output(nullptr, nullptr, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_hash_args_get_output(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_mac_args_set_algorithm(nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_mac_args_get_algorithm(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_mac_args_set_auth_key(nullptr, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_mac_args_get_auth_key(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_mac_args_set_input(nullptr, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_mac_args_get_input(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_mac_args_set_output(nullptr, nullptr, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_mac_args_get_output(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_set_algorithm(nullptr, 0, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_get_algorithm(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_set_hash(nullptr, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_get_hash(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_set_cipher_key(nullptr, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_get_cipher_key(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_set_auth_key(nullptr, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_get_auth_key(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_set_iv(nullptr, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_get_iv(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_set_src(nullptr, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_get_src(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_set_aad(nullptr, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_get_aad(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_set_offsets(nullptr, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_get_offsets(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_set_output(nullptr, nullptr, 0, 0, nullptr, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_cipher_args_get_output(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_aead_args_set_algorithm(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_aead_args_get_algorithm(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_aead_args_set_key(nullptr, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_aead_args_get_key(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_aead_args_set_iv(nullptr, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_aead_args_get_iv(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_aead_args_set_input(nullptr, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_aead_args_get_input(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_aead_args_set_aad(nullptr, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_aead_args_get_aad(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_aead_args_set_output(nullptr, nullptr, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_aead_args_get_output(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_akcipher_args_set_algorithm(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_akcipher_args_get_algorithm(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_akcipher_args_set_key(nullptr, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_akcipher_args_get_key(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_akcipher_args_set_params(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_akcipher_args_get_params(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_akcipher_args_set_input(nullptr, nullptr, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_akcipher_args_get_input(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_akcipher_args_set_output(nullptr, nullptr, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_akcipher_args_get_output(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_set_caps_ready(nullptr, nullptr, 0, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_get_caps_ready(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_set_session_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_get_session_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_set_hash_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_get_hash_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_set_mac_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_get_mac_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_set_cipher_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_get_cipher_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_set_aead_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_get_aead_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_set_akcipher_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_get_akcipher_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_set_ipsec_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_get_ipsec_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_set_completion_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_get_completion_callback(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_set_lifecycle_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_crypto_backend_get_lifecycle_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    { struct virtio_crypto_ctrl_header v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_ctrl_header_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_ctrl_header_init(nullptr); }
    { struct virtio_crypto_op_header v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_op_header_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_op_header_init(nullptr); }
    { struct virtio_crypto_inhdr v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_inhdr_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_inhdr_init(nullptr); }
    { struct virtio_crypto_create_session_input v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_create_session_input_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_create_session_input_init(nullptr); }
    { struct virtio_crypto_destroy_session_input v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_destroy_session_input_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_destroy_session_input_init(nullptr); }
    { struct virtio_crypto_cipher_session_flf v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_cipher_session_flf_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_cipher_session_flf_init(nullptr); }
    { struct virtio_crypto_alg_chain_session_flf v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_alg_chain_session_flf_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_alg_chain_session_flf_init(nullptr); }
    { struct virtio_crypto_sym_create_session_flf v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_sym_create_session_flf_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_sym_create_session_flf_init(nullptr); }
    { struct virtio_crypto_hash_create_session_flf v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_hash_create_session_flf_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_hash_create_session_flf_init(nullptr); }
    { struct virtio_crypto_mac_create_session_flf v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_mac_create_session_flf_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_mac_create_session_flf_init(nullptr); }
    { struct virtio_crypto_aead_create_session_flf v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_aead_create_session_flf_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_aead_create_session_flf_init(nullptr); }
    { struct virtio_crypto_akcipher_create_session_flf v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_akcipher_create_session_flf_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_akcipher_create_session_flf_init(nullptr); }
    { struct virtio_crypto_destroy_session_flf v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_destroy_session_flf_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_destroy_session_flf_init(nullptr); }
    { struct virtio_crypto_rsa_session_para v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_rsa_session_para_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_rsa_session_para_init(nullptr); }
    { struct virtio_crypto_ecdsa_session_para v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_ecdsa_session_para_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_ecdsa_session_para_init(nullptr); }
    { struct virtio_crypto_hash_data_flf v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_hash_data_flf_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_hash_data_flf_init(nullptr); }
    { struct virtio_crypto_hash_data_flf_stateless v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_hash_data_flf_stateless_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_hash_data_flf_stateless_init(nullptr); }
    { struct virtio_crypto_mac_data_flf v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_mac_data_flf_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_mac_data_flf_init(nullptr); }
    { struct virtio_crypto_mac_data_flf_stateless v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_mac_data_flf_stateless_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_mac_data_flf_stateless_init(nullptr); }
    { struct virtio_crypto_cipher_data_flf v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_cipher_data_flf_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_cipher_data_flf_init(nullptr); }
    { struct virtio_crypto_alg_chain_data_flf v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_alg_chain_data_flf_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_alg_chain_data_flf_init(nullptr); }
    { struct virtio_crypto_sym_data_flf v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_sym_data_flf_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_sym_data_flf_init(nullptr); }
    { struct virtio_crypto_cipher_data_flf_stateless v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_cipher_data_flf_stateless_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_cipher_data_flf_stateless_init(nullptr); }
    { struct virtio_crypto_alg_chain_data_flf_stateless v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_alg_chain_data_flf_stateless_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_alg_chain_data_flf_stateless_init(nullptr); }
    { struct virtio_crypto_sym_data_flf_stateless v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_sym_data_flf_stateless_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_sym_data_flf_stateless_init(nullptr); }
    { struct virtio_crypto_aead_data_flf v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_aead_data_flf_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_aead_data_flf_init(nullptr); }
    { struct virtio_crypto_aead_data_flf_stateless v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_aead_data_flf_stateless_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_aead_data_flf_stateless_init(nullptr); }
    { struct virtio_crypto_akcipher_data_flf v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_akcipher_data_flf_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_akcipher_data_flf_init(nullptr); }
    { struct virtio_crypto_akcipher_data_flf_stateless v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_akcipher_data_flf_stateless_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_akcipher_data_flf_stateless_init(nullptr); }
    { struct virtio_crypto_ipsec_data_flf v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_crypto_virtio_crypto_ipsec_data_flf_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_crypto_virtio_crypto_ipsec_data_flf_init(nullptr); }
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(test_new_public_api_null_and_wire());
    HS_VIRTIO_TEST_CHECK(run_semantic());
    return true;
}
int main(void){ return run()?0:1; }
