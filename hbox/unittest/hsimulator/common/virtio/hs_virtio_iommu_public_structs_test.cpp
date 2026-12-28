#include "hs_virtio_iommu_test_common.h"
static bool all_zero(const void *ptr, size_t len)
{
    const uint8_t *p = (const uint8_t *)ptr;
    for(size_t i = 0; i < len; i++) { if(p[i] != 0) { return false; } }
    return true;
}

static bool run_semantic(void)
{
    static int lock_tag = 0, irq_tag = 0, usr_tag = 0;
    hs_common_virtio_iommu_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_iommu_runtime_init(&rt);
    hs_common_virtio_iommu_runtime_t rt_zero;
    memset(&rt_zero, 0, sizeof(rt_zero));
    rt_zero.transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
    HS_VIRTIO_TEST_CHECK(memcmp(&rt, &rt_zero, sizeof(rt)) == 0);
    hs_common_virtio_guest_mem_t mem; hs_common_virtio_lock_t lock;
    memset(&mem, 0, sizeof(mem)); memset(&lock, 0, sizeof(lock));
    mem.read = hs_virtio_test_mem_read_cb; mem.write = hs_virtio_test_mem_write_cb; mem.usr = &usr_tag;
    lock.lock = hs_virtio_test_lock_cb; lock.unlock = hs_virtio_test_unlock_cb; lock.usr = &lock_tag;
    hs_common_virtio_iommu_runtime_set_io(&rt, &mem, &lock, hs_virtio_test_irq_cb, &irq_tag);
    hs_common_virtio_guest_mem_t mo; hs_common_virtio_lock_t lo;
    hs_common_virtio_irq_callback_t io = NULL; void *iuo = NULL;
    hs_common_virtio_iommu_runtime_get_io(&rt, &mo, &lo, &io, &iuo);
    HS_VIRTIO_TEST_CHECK(memcmp(&mo, &mem, sizeof(mem)) == 0 && memcmp(&lo, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(io == hs_virtio_test_irq_cb && iuo == &irq_tag);
    hs_common_virtio_iommu_runtime_set_transport_version(&rt, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_iommu_runtime_get_transport_version(&rt) == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_iommu_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL && rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_iommu_runtime_get_transport_version(&rt) == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_iommu_runtime_get_io(NULL, &mo, &lo, &io, &iuo);
    HS_VIRTIO_TEST_CHECK(mo.read == NULL && lo.lock == NULL && io == NULL && iuo == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_iommu_runtime_get_transport_version(NULL) == 0u);

    hs_common_virtio_iommu_caps_t caps;
    memset(&caps, 0xa5, sizeof(caps));
    hs_common_virtio_iommu_caps_init(&caps);
    HS_VIRTIO_TEST_CHECK(all_zero(&caps, sizeof(caps)));
    hs_common_virtio_iommu_caps_set_features(&caps, true, true, true, false, true, false, true);
    bool b0 = false, b1 = false, b2 = false, b3 = false, b4 = false, b5 = false, b6 = false;
    hs_common_virtio_iommu_caps_get_features(&caps, &b0, &b1, &b2, &b3, &b4, &b5, &b6);
    HS_VIRTIO_TEST_CHECK(b0 && b1 && b2 && !b3 && b4 && !b5 && b6);
    HS_VIRTIO_TEST_CHECK(caps.page_size_mask == 0 && caps.domain_start == 0);
    hs_common_virtio_iommu_caps_set_input_range(&caps, 0xfff, 0x1000, 0xffffffffULL);
    uint64_t psm = 0, istart = 0, iend = 0;
    hs_common_virtio_iommu_caps_get_input_range(&caps, &psm, &istart, &iend);
    HS_VIRTIO_TEST_CHECK(psm == 0xfff && istart == 0x1000 && iend == 0xffffffffULL);
    HS_VIRTIO_TEST_CHECK(caps.probe == 1 && caps.domain_start == 0);
    hs_common_virtio_iommu_caps_set_domain_range(&caps, 1, 32);
    uint32_t dstart = 0, dend = 0;
    hs_common_virtio_iommu_caps_get_domain_range(&caps, &dstart, &dend);
    HS_VIRTIO_TEST_CHECK(dstart == 1 && dend == 32 && caps.probe_size == 0);
    hs_common_virtio_iommu_caps_set_probe(&caps, 1024, 1, 0x100000000ULL);
    uint32_t psize = 0; uint8_t ib = 0; uint64_t pal = 0;
    hs_common_virtio_iommu_caps_get_probe(&caps, &psize, &ib, &pal);
    HS_VIRTIO_TEST_CHECK(psize == 1024 && ib == 1 && pal == 0x100000000ULL && caps.input_start == 0x1000);

    hs_common_virtio_iommu_probe_prop_t prop;
    memset(&prop, 0xa5, sizeof(prop));
    hs_common_virtio_iommu_probe_prop_init(&prop);
    HS_VIRTIO_TEST_CHECK(all_zero(&prop, sizeof(prop)));
    hs_common_virtio_iommu_probe_prop_set_all(&prop, 1, 0x1000, 0x2000);
    uint8_t psub = 0; uint64_t pstart = 0, pend = 0;
    hs_common_virtio_iommu_probe_prop_get_all(&prop, &psub, &pstart, &pend);
    HS_VIRTIO_TEST_CHECK(psub == 1 && pstart == 0x1000 && pend == 0x2000);

    hs_common_virtio_iommu_fault_rec_t fault;
    memset(&fault, 0xa5, sizeof(fault));
    hs_common_virtio_iommu_fault_rec_init(&fault);
    HS_VIRTIO_TEST_CHECK(all_zero(&fault, sizeof(fault)));
    hs_common_virtio_iommu_fault_rec_set_all(&fault, VIRTIO_IOMMU_FAULT_R_MAPPING,
            VIRTIO_IOMMU_FAULT_F_READ | VIRTIO_IOMMU_FAULT_F_ADDRESS, 3, 0x3000);
    uint8_t reason = 0; uint32_t fflags = 0, ep = 0; uint64_t faddr = 0;
    hs_common_virtio_iommu_fault_rec_get_all(&fault, &reason, &fflags, &ep, &faddr);
    HS_VIRTIO_TEST_CHECK(reason == VIRTIO_IOMMU_FAULT_R_MAPPING &&
            fflags == (VIRTIO_IOMMU_FAULT_F_READ | VIRTIO_IOMMU_FAULT_F_ADDRESS) &&
            ep == 3 && faddr == 0x3000);

    hs_common_virtio_iommu_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_iommu_backend_init(&backend);
    HS_VIRTIO_TEST_CHECK(all_zero(&backend, sizeof(backend)));
    hs_common_virtio_iommu_backend_set_usr(&backend, &usr_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_iommu_backend_get_usr(&backend) == &usr_tag);
    hs_common_virtio_iommu_backend_set_caps_probe(&backend, 8, 16, &caps, NULL,
            hs_iommu_mock_endpoint_exists, hs_iommu_mock_probe);
    hs_common_virtio_iommu_caps_t bcap; uint32_t bqreq = 0, bqev = 0;
    decltype(hs_iommu_mock_endpoint_exists) *fp_exists = NULL;
    decltype(hs_iommu_mock_probe) *fp_probe = NULL;
    hs_common_virtio_iommu_backend_get_caps_probe(&backend, &bqreq, &bqev, &bcap, NULL,
            &fp_exists, &fp_probe);
    HS_VIRTIO_TEST_CHECK(bqreq == 8 && bqev == 16 && memcmp(&bcap, &caps, sizeof(caps)) == 0 &&
            fp_exists == hs_iommu_mock_endpoint_exists && fp_probe == hs_iommu_mock_probe);
    HS_VIRTIO_TEST_CHECK(backend.attach == NULL && backend.map == NULL && backend.poll_faults == NULL);
    hs_common_virtio_iommu_backend_set_attach_detach_callbacks(&backend,
            hs_iommu_mock_attach, hs_iommu_mock_detach);
    decltype(hs_iommu_mock_attach) *fp_attach = NULL;
    decltype(hs_iommu_mock_detach) *fp_detach = NULL;
    hs_common_virtio_iommu_backend_get_attach_detach_callbacks(&backend, &fp_attach, &fp_detach);
    HS_VIRTIO_TEST_CHECK(fp_attach == hs_iommu_mock_attach && fp_detach == hs_iommu_mock_detach &&
            backend.probe == hs_iommu_mock_probe);
    hs_common_virtio_iommu_backend_set_map_unmap_callbacks(&backend, hs_iommu_mock_map, hs_iommu_mock_unmap);
    decltype(hs_iommu_mock_map) *fp_map = NULL;
    decltype(hs_iommu_mock_unmap) *fp_unmap = NULL;
    hs_common_virtio_iommu_backend_get_map_unmap_callbacks(&backend, &fp_map, &fp_unmap);
    HS_VIRTIO_TEST_CHECK(fp_map == hs_iommu_mock_map && fp_unmap == hs_iommu_mock_unmap &&
            backend.attach == hs_iommu_mock_attach && backend.poll_completions == NULL);
    hs_common_virtio_iommu_backend_set_poll_callbacks(&backend,
            hs_iommu_mock_poll_completions, hs_iommu_mock_poll_faults);
    decltype(hs_iommu_mock_poll_completions) *fp_pcomp = NULL;
    decltype(hs_iommu_mock_poll_faults) *fp_pfault = NULL;
    hs_common_virtio_iommu_backend_get_poll_callbacks(&backend, &fp_pcomp, &fp_pfault);
    HS_VIRTIO_TEST_CHECK(fp_pcomp == hs_iommu_mock_poll_completions && fp_pfault == hs_iommu_mock_poll_faults &&
            backend.map == hs_iommu_mock_map && backend.cancel == NULL);
    hs_common_virtio_iommu_backend_set_lifecycle_callbacks(&backend, hs_iommu_mock_cancel, hs_iommu_mock_reset);
    decltype(hs_iommu_mock_cancel) *fp_cancel = NULL;
    decltype(hs_iommu_mock_reset) *fp_reset = NULL;
    hs_common_virtio_iommu_backend_get_lifecycle_callbacks(&backend, &fp_cancel, &fp_reset);
    HS_VIRTIO_TEST_CHECK(fp_cancel == hs_iommu_mock_cancel && fp_reset == hs_iommu_mock_reset &&
            backend.poll_faults == hs_iommu_mock_poll_faults &&
            hs_common_virtio_iommu_backend_get_usr(&backend) == &usr_tag);
    return true;
}


static bool test_new_public_api_null_and_wire(void)
{
    (void)hs_common_virtio_iommu_runtime_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_runtime_set_io(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_runtime_get_io(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_runtime_set_transport_version(nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_runtime_get_transport_version(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_backend_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_backend_set_usr(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_caps_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_probe_prop_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_fault_rec_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_caps_set_features(nullptr, false, false, false, false, false, false, false);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_caps_get_features(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_caps_set_input_range(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_caps_get_input_range(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_caps_set_domain_range(nullptr, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_caps_get_domain_range(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_caps_set_probe(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_caps_get_probe(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_probe_prop_set_all(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_probe_prop_get_all(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_fault_rec_set_all(nullptr, 0, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_fault_rec_get_all(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_backend_set_caps_probe(nullptr, 0, 0, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_backend_get_caps_probe(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_backend_set_attach_detach_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_backend_get_attach_detach_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_backend_set_map_unmap_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_backend_get_map_unmap_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_backend_set_poll_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_backend_get_poll_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_backend_set_lifecycle_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_iommu_backend_get_lifecycle_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    { struct virtio_iommu_req_head v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_iommu_virtio_iommu_req_head_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_iommu_virtio_iommu_req_head_init(nullptr); }
    { struct virtio_iommu_req_tail v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_iommu_virtio_iommu_req_tail_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_iommu_virtio_iommu_req_tail_init(nullptr); }
    { struct virtio_iommu_req_attach v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_iommu_virtio_iommu_req_attach_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_iommu_virtio_iommu_req_attach_init(nullptr); }
    { struct virtio_iommu_req_detach v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_iommu_virtio_iommu_req_detach_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_iommu_virtio_iommu_req_detach_init(nullptr); }
    { struct virtio_iommu_req_map v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_iommu_virtio_iommu_req_map_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_iommu_virtio_iommu_req_map_init(nullptr); }
    { struct virtio_iommu_req_unmap v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_iommu_virtio_iommu_req_unmap_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_iommu_virtio_iommu_req_unmap_init(nullptr); }
    { struct virtio_iommu_req_probe v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_iommu_virtio_iommu_req_probe_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_iommu_virtio_iommu_req_probe_init(nullptr); }
    { struct virtio_iommu_probe_property v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_iommu_virtio_iommu_probe_property_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_iommu_virtio_iommu_probe_property_init(nullptr); }
    { struct virtio_iommu_probe_resv_mem v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_iommu_virtio_iommu_probe_resv_mem_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_iommu_virtio_iommu_probe_resv_mem_init(nullptr); }
    { struct virtio_iommu_fault v; memset(&v, 0xa5, sizeof(v)); hs_common_virtio_iommu_virtio_iommu_fault_init(&v); HS_VIRTIO_TEST_CHECK(all_zero(&v, sizeof(v))); hs_common_virtio_iommu_virtio_iommu_fault_init(nullptr); }
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(test_new_public_api_null_and_wire());
    HS_VIRTIO_TEST_CHECK(run_semantic());
    return true;
}
int main(void){ return run()?0:1; }
