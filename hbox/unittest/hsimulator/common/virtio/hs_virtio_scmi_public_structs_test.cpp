#include "hs_virtio_scmi_test_common.h"
static bool all_zero(const void *ptr, size_t len)
{
    const uint8_t *p = (const uint8_t *)ptr;
    for(size_t i = 0; i < len; i++) { if(p[i] != 0) { return false; } }
    return true;
}

static bool run_semantic(void)
{
    static int lock_tag = 0, irq_tag = 0, usr_tag = 0;
    hs_common_virtio_scmi_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_scmi_runtime_init(&rt);
    hs_common_virtio_scmi_runtime_t rt_zero;
    memset(&rt_zero, 0, sizeof(rt_zero));
    rt_zero.transport_version = HS_COMMON_VIRTIO_MMIO_VERSION_3;
    HS_VIRTIO_TEST_CHECK(memcmp(&rt, &rt_zero, sizeof(rt)) == 0);
    hs_common_virtio_guest_mem_t mem; hs_common_virtio_lock_t lock;
    memset(&mem, 0, sizeof(mem)); memset(&lock, 0, sizeof(lock));
    mem.read = hs_virtio_test_mem_read_cb; mem.write = hs_virtio_test_mem_write_cb; mem.usr = &usr_tag;
    lock.lock = hs_virtio_test_lock_cb; lock.unlock = hs_virtio_test_unlock_cb; lock.usr = &lock_tag;
    hs_common_virtio_scmi_runtime_set_io(&rt, &mem, &lock, hs_virtio_test_irq_cb, &irq_tag);
    hs_common_virtio_guest_mem_t mo; hs_common_virtio_lock_t lo;
    hs_common_virtio_irq_callback_t io = NULL; void *iuo = NULL;
    hs_common_virtio_scmi_runtime_get_io(&rt, &mo, &lo, &io, &iuo);
    HS_VIRTIO_TEST_CHECK(memcmp(&mo, &mem, sizeof(mem)) == 0 && memcmp(&lo, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(io == hs_virtio_test_irq_cb && iuo == &irq_tag);
    hs_common_virtio_scmi_runtime_set_transport_version(&rt, HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_runtime_get_transport_version(&rt) == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_scmi_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL && rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_runtime_get_transport_version(&rt) == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_scmi_runtime_get_io(NULL, &mo, &lo, &io, &iuo);
    HS_VIRTIO_TEST_CHECK(mo.read == NULL && lo.lock == NULL && io == NULL && iuo == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_runtime_get_transport_version(NULL) == 0u);

    hs_common_virtio_scmi_shm_cfg_t shm;
    memset(&shm, 0xa5, sizeof(shm));
    hs_common_virtio_scmi_shm_cfg_init(&shm);
    HS_VIRTIO_TEST_CHECK(all_zero(&shm, sizeof(shm)));
    hs_common_virtio_scmi_shm_cfg_set(&shm, 1, 0x80000, 0x1000);
    uint32_t shmid = 0; uint64_t sbase = 0, ssize = 0;
    hs_common_virtio_scmi_shm_cfg_get(&shm, &shmid, &sbase, &ssize);
    HS_VIRTIO_TEST_CHECK(shmid == 1 && sbase == 0x80000 && ssize == 0x1000 && shm.reserved == 0);

    hs_common_virtio_scmi_caps_t caps;
    memset(&caps, 0xa5, sizeof(caps));
    hs_common_virtio_scmi_caps_init(&caps);
    HS_VIRTIO_TEST_CHECK(all_zero(&caps, sizeof(caps)));
    hs_common_virtio_scmi_caps_set_features(&caps, true, false);
    bool p2a = false, smem = true;
    hs_common_virtio_scmi_caps_get_features(&caps, &p2a, &smem);
    HS_VIRTIO_TEST_CHECK(p2a && !smem && caps.shm_count == 0);
    hs_common_virtio_scmi_shm_cfg_t shms[2];
    hs_common_virtio_scmi_shm_cfg_init(&shms[0]);
    hs_common_virtio_scmi_shm_cfg_init(&shms[1]);
    hs_common_virtio_scmi_shm_cfg_set(&shms[0], 1, 0x1000, 0x100);
    hs_common_virtio_scmi_shm_cfg_set(&shms[1], 2, 0x2000, 0x200);
    hs_common_virtio_scmi_caps_set_shm(&caps, shms, 2);
    const hs_common_virtio_scmi_shm_cfg_t *shm_out = NULL; uint32_t shm_count_out = 0;
    hs_common_virtio_scmi_caps_get_shm(&caps, &shm_out, &shm_count_out);
    HS_VIRTIO_TEST_CHECK(shm_out == caps.shm && shm_count_out == 2 &&
            shm_out[1].shmid == 2 && shm_out[1].base == 0x2000 && caps.p2a_channels == 1);

    static uint8_t payload[4] = {1, 2, 3, 4};
    hs_common_virtio_scmi_p2a_msg_t msg;
    memset(&msg, 0xa5, sizeof(msg));
    hs_common_virtio_scmi_p2a_msg_init(&msg);
    HS_VIRTIO_TEST_CHECK(all_zero(&msg, sizeof(msg)));
    hs_common_virtio_scmi_p2a_msg_set_header(&msg, 2, 0x1234);
    uint8_t kind = 0; uint32_t hdr = 0;
    hs_common_virtio_scmi_p2a_msg_get_header(&msg, &kind, &hdr);
    HS_VIRTIO_TEST_CHECK(kind == 2 && hdr == 0x1234 && msg.payload == NULL);
    hs_common_virtio_scmi_p2a_msg_set_payload(&msg, payload, sizeof(payload));
    const uint8_t *pl = NULL; uint32_t pl_len = 0;
    hs_common_virtio_scmi_p2a_msg_get_payload(&msg, &pl, &pl_len);
    HS_VIRTIO_TEST_CHECK(pl == payload && pl_len == sizeof(payload) && msg.kind == 2);

    hs_common_virtio_scmi_p2a_entry_t entry;
    memset(&entry, 0xa5, sizeof(entry));
    hs_common_virtio_scmi_p2a_entry_init(&entry);
    HS_VIRTIO_TEST_CHECK(all_zero(&entry, sizeof(entry)));
    hs_common_virtio_scmi_p2a_entry_set_header(&entry, 3, 0x5678, sizeof(payload));
    uint8_t ekind = 0; uint32_t ehdr = 0, elen = 0;
    hs_common_virtio_scmi_p2a_entry_get_header(&entry, &ekind, &ehdr, &elen);
    HS_VIRTIO_TEST_CHECK(ekind == 3 && ehdr == 0x5678 && elen == sizeof(payload) && entry.payload[0] == 0);
    hs_common_virtio_scmi_p2a_entry_set_payload(&entry, payload, sizeof(payload));
    const uint8_t *epl = NULL; uint32_t epl_len = 0;
    hs_common_virtio_scmi_p2a_entry_get_payload(&entry, &epl, &epl_len);
    HS_VIRTIO_TEST_CHECK(epl == entry.payload && epl_len == sizeof(payload) && epl[0] == 1 && epl[3] == 4);

    hs_common_virtio_scmi_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_scmi_backend_init(&backend);
    HS_VIRTIO_TEST_CHECK(all_zero(&backend, sizeof(backend)));
    hs_common_virtio_scmi_backend_set_usr(&backend, &usr_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_scmi_backend_get_usr(&backend) == &usr_tag);
    hs_common_virtio_scmi_backend_set_caps(&backend, 8, 16, &caps, NULL);
    hs_common_virtio_scmi_caps_t bcap; uint32_t bcmdq = 0, beventq = 0;
    hs_common_virtio_scmi_backend_get_caps(&backend, &bcmdq, &beventq, &bcap, NULL);
    HS_VIRTIO_TEST_CHECK(bcmdq == 8 && beventq == 16 && memcmp(&bcap, &caps, sizeof(caps)) == 0 &&
            backend.command == NULL);
    hs_common_virtio_scmi_backend_set_command_callbacks(&backend,
            hs_scmi_mock_command, hs_scmi_mock_poll_completions);
    decltype(hs_scmi_mock_command) *fp_cmd = NULL;
    decltype(hs_scmi_mock_poll_completions) *fp_pcomp = NULL;
    hs_common_virtio_scmi_backend_get_command_callbacks(&backend, &fp_cmd, &fp_pcomp);
    HS_VIRTIO_TEST_CHECK(fp_cmd == hs_scmi_mock_command && fp_pcomp == hs_scmi_mock_poll_completions &&
            backend.poll_events == NULL);
    hs_common_virtio_scmi_backend_set_event_callbacks(&backend, hs_scmi_mock_poll_events);
    decltype(hs_scmi_mock_poll_events) *fp_pev = NULL;
    hs_common_virtio_scmi_backend_get_event_callbacks(&backend, &fp_pev);
    HS_VIRTIO_TEST_CHECK(fp_pev == hs_scmi_mock_poll_events && backend.command == hs_scmi_mock_command &&
            backend.cancel == NULL);
    hs_common_virtio_scmi_backend_set_lifecycle_callbacks(&backend,
            hs_scmi_mock_cancel, hs_scmi_mock_reset);
    decltype(hs_scmi_mock_cancel) *fp_cancel = NULL;
    decltype(hs_scmi_mock_reset) *fp_reset = NULL;
    hs_common_virtio_scmi_backend_get_lifecycle_callbacks(&backend, &fp_cancel, &fp_reset);
    HS_VIRTIO_TEST_CHECK(fp_cancel == hs_scmi_mock_cancel && fp_reset == hs_scmi_mock_reset &&
            backend.poll_events == hs_scmi_mock_poll_events &&
            hs_common_virtio_scmi_backend_get_usr(&backend) == &usr_tag);
    return true;
}


static bool test_new_public_api_null_and_wire(void)
{
    (void)hs_common_virtio_scmi_runtime_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_runtime_set_io(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_runtime_get_io(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_runtime_set_transport_version(nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_runtime_get_transport_version(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_backend_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_backend_set_usr(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_shm_cfg_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_caps_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_p2a_msg_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_p2a_entry_init(nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_shm_cfg_set(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_shm_cfg_get(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_caps_set_features(nullptr, false, false);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_caps_get_features(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_caps_set_shm(nullptr, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_caps_get_shm(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_p2a_msg_set_header(nullptr, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_p2a_msg_get_header(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_p2a_msg_set_payload(nullptr, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_p2a_msg_get_payload(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_p2a_entry_set_header(nullptr, 0, 0, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_p2a_entry_get_header(nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_p2a_entry_set_payload(nullptr, nullptr, 0);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_p2a_entry_get_payload(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_backend_set_caps(nullptr, 0, 0, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_backend_get_caps(nullptr, nullptr, nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_backend_set_command_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_backend_get_command_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_backend_set_event_callbacks(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_backend_get_event_callbacks(nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_backend_set_lifecycle_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    (void)hs_common_virtio_scmi_backend_get_lifecycle_callbacks(nullptr, nullptr, nullptr);
    HS_VIRTIO_TEST_CHECK(true);
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(test_new_public_api_null_and_wire());
    HS_VIRTIO_TEST_CHECK(run_semantic());
    return true;
}
int main(void){ return run()?0:1; }
