#include "hs_virtio_mem_test_common.h"

static bool test_mem_runtime(void)
{
    static int mem_tag;
    static int lock_tag;
    static int irq_tag;
    hs_common_virtio_mem_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_mem_runtime_init(&rt);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.mem.write == NULL &&
            rt.mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.lock.lock == NULL && rt.lock.unlock == NULL &&
            rt.lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_runtime_get_transport_version(&rt) ==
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
    hs_common_virtio_mem_runtime_set_io(&rt, &mem, &lock,
            hs_virtio_test_irq_cb, &irq_tag);
    hs_common_virtio_guest_mem_t mem2;
    hs_common_virtio_lock_t lock2;
    hs_common_virtio_irq_callback_t irq2 = NULL;
    void *irq_usr2 = NULL;
    memset(&mem2, 0xa5, sizeof(mem2));
    memset(&lock2, 0xa5, sizeof(lock2));
    hs_common_virtio_mem_runtime_get_io(&rt, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(memcmp(&mem2, &mem, sizeof(mem)) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(&lock2, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(irq2 == hs_virtio_test_irq_cb);
    HS_VIRTIO_TEST_CHECK(irq_usr2 == &irq_tag);
    hs_common_virtio_mem_runtime_set_transport_version(&rt,
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(rt.mem.usr == &mem_tag);
    hs_common_virtio_mem_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_mem_runtime_get_io(NULL, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(mem2.read == NULL && lock2.lock == NULL &&
            irq2 == NULL && irq_usr2 == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_runtime_get_transport_version(NULL) == 0);
    hs_common_virtio_mem_runtime_get_io(&rt, NULL, NULL, NULL, NULL);
    hs_common_virtio_mem_runtime_init(NULL);
    hs_common_virtio_mem_runtime_set_io(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_mem_runtime_set_transport_version(NULL, 1);
    return true;
}

static bool test_mem_backend(void)
{
    static int tag;
    hs_common_virtio_mem_backend_config_t cfg;
    hs_common_virtio_mem_backend_config_init(&cfg);
    hs_common_virtio_mem_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_mem_backend_init(&backend);
    hs_common_virtio_mem_backend_t zero;
    memset(&zero, 0, sizeof(zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&backend, &zero, sizeof(backend)) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_backend_get_usr(NULL) == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_backend_get_config(NULL) == NULL);

    hs_common_virtio_mem_backend_set_usr(&backend, &tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_backend_get_usr(&backend) == &tag);
    hs_common_virtio_mem_backend_set_config(&backend, &cfg);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_backend_get_config(&backend) == &cfg);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_backend_get_usr(&backend) == &tag);
    hs_common_virtio_mem_backend_set_config(&backend, NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_backend_get_config(&backend) == NULL);
    hs_common_virtio_mem_backend_set_usr(&backend, NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mem_backend_get_usr(&backend) == NULL);

    hs_common_virtio_mem_backend_set_memory_callbacks(&backend,
            hs_mem_mock_set_blocks, hs_mem_mock_unplug_all);
    decltype(hs_mem_mock_set_blocks) *set_blocks = NULL;
    decltype(hs_mem_mock_unplug_all) *unplug_all = NULL;
    hs_common_virtio_mem_backend_get_memory_callbacks(&backend, &set_blocks, &unplug_all);
    HS_VIRTIO_TEST_CHECK(set_blocks == hs_mem_mock_set_blocks);
    HS_VIRTIO_TEST_CHECK(unplug_all == hs_mem_mock_unplug_all);
    HS_VIRTIO_TEST_CHECK(backend.cancel == NULL && backend.poll == NULL &&
            backend.reset == NULL && backend.suspend == NULL &&
            backend.resume == NULL && backend.deinit == NULL);

    hs_common_virtio_mem_backend_set_async_callbacks(&backend,
            hs_mem_mock_cancel, hs_mem_mock_poll);
    decltype(hs_mem_mock_cancel) *cancel = NULL;
    decltype(hs_mem_mock_poll) *poll = NULL;
    hs_common_virtio_mem_backend_get_async_callbacks(&backend, &cancel, &poll);
    HS_VIRTIO_TEST_CHECK(cancel == hs_mem_mock_cancel && poll == hs_mem_mock_poll);
    HS_VIRTIO_TEST_CHECK(backend.set_blocks == hs_mem_mock_set_blocks &&
            backend.unplug_all == hs_mem_mock_unplug_all);
    HS_VIRTIO_TEST_CHECK(backend.reset == NULL && backend.suspend == NULL &&
            backend.resume == NULL && backend.deinit == NULL);

    hs_common_virtio_mem_backend_set_power_callbacks(&backend,
            hs_mem_mock_suspend, hs_mem_mock_resume);
    decltype(hs_mem_mock_suspend) *suspend = NULL;
    decltype(hs_mem_mock_resume) *resume = NULL;
    hs_common_virtio_mem_backend_get_power_callbacks(&backend, &suspend, &resume);
    HS_VIRTIO_TEST_CHECK(suspend == hs_mem_mock_suspend && resume == hs_mem_mock_resume);
    HS_VIRTIO_TEST_CHECK(backend.cancel == hs_mem_mock_cancel &&
            backend.poll == hs_mem_mock_poll);
    HS_VIRTIO_TEST_CHECK(backend.reset == NULL && backend.deinit == NULL);

    hs_common_virtio_mem_backend_set_lifecycle_callbacks(&backend,
            hs_mem_mock_reset, hs_mem_mock_deinit);
    decltype(hs_mem_mock_reset) *reset = NULL;
    decltype(hs_mem_mock_deinit) *deinit = NULL;
    hs_common_virtio_mem_backend_get_lifecycle_callbacks(&backend, &reset, &deinit);
    HS_VIRTIO_TEST_CHECK(reset == hs_mem_mock_reset && deinit == hs_mem_mock_deinit);
    HS_VIRTIO_TEST_CHECK(backend.suspend == hs_mem_mock_suspend &&
            backend.resume == hs_mem_mock_resume);

    hs_common_virtio_mem_backend_get_memory_callbacks(NULL, &set_blocks, &unplug_all);
    HS_VIRTIO_TEST_CHECK(set_blocks == NULL && unplug_all == NULL);
    hs_common_virtio_mem_backend_get_async_callbacks(NULL, &cancel, &poll);
    HS_VIRTIO_TEST_CHECK(cancel == NULL && poll == NULL);
    hs_common_virtio_mem_backend_get_power_callbacks(NULL, &suspend, &resume);
    HS_VIRTIO_TEST_CHECK(suspend == NULL && resume == NULL);
    hs_common_virtio_mem_backend_get_lifecycle_callbacks(NULL, &reset, &deinit);
    HS_VIRTIO_TEST_CHECK(reset == NULL && deinit == NULL);
    hs_common_virtio_mem_backend_get_memory_callbacks(&backend, NULL, NULL);
    hs_common_virtio_mem_backend_get_async_callbacks(&backend, NULL, NULL);
    hs_common_virtio_mem_backend_get_power_callbacks(&backend, NULL, NULL);
    hs_common_virtio_mem_backend_get_lifecycle_callbacks(&backend, NULL, NULL);

    hs_common_virtio_mem_backend_init(NULL);
    hs_common_virtio_mem_backend_set_usr(NULL, NULL);
    hs_common_virtio_mem_backend_set_config(NULL, NULL);
    hs_common_virtio_mem_backend_set_memory_callbacks(NULL, NULL, NULL);
    hs_common_virtio_mem_backend_set_async_callbacks(NULL, NULL, NULL);
    hs_common_virtio_mem_backend_set_power_callbacks(NULL, NULL, NULL);
    hs_common_virtio_mem_backend_set_lifecycle_callbacks(NULL, NULL, NULL);
    return true;
}

static bool test_mem_config(void)
{
    hs_common_virtio_mem_backend_config_t cfg;
    memset(&cfg, 0xa5, sizeof(cfg));
    hs_common_virtio_mem_backend_config_init(&cfg);

    uint64_t block_size = 0;
    uint16_t node_id = 0;
    uint8_t node_id_valid = 0;
    hs_common_virtio_mem_backend_config_get_block(&cfg,
            &block_size, &node_id, &node_id_valid);
    HS_VIRTIO_TEST_CHECK(block_size == 0x1000u && node_id == 5u && node_id_valid == 1u);
    uint64_t addr = 0;
    uint64_t region_size = 0;
    uint64_t usable_region_size = 0;
    uint64_t requested_size = 0;
    hs_common_virtio_mem_backend_config_get_region(&cfg, &addr, &region_size,
            &usable_region_size, &requested_size);
    HS_VIRTIO_TEST_CHECK(addr == 0x100000u && region_size == 0x4000u &&
            usable_region_size == 0x2000u && requested_size == 0x2000u);
    uint8_t unplugged_inaccessible = 0;
    uint8_t require_unplugged_inaccessible = 0xffu;
    uint8_t supports_persistent_suspend = 0;
    hs_common_virtio_mem_backend_config_get_features(&cfg,
            &unplugged_inaccessible, &require_unplugged_inaccessible,
            &supports_persistent_suspend);
    HS_VIRTIO_TEST_CHECK(unplugged_inaccessible == 1u &&
            require_unplugged_inaccessible == 0u &&
            supports_persistent_suspend == 1u);

    hs_common_virtio_mem_backend_config_set_block(&cfg, 0x2000u, 9u, 0u);
    hs_common_virtio_mem_backend_config_get_block(&cfg,
            &block_size, &node_id, &node_id_valid);
    HS_VIRTIO_TEST_CHECK(block_size == 0x2000u && node_id == 9u && node_id_valid == 0u);
    hs_common_virtio_mem_backend_config_get_region(&cfg, &addr, &region_size,
            &usable_region_size, &requested_size);
    HS_VIRTIO_TEST_CHECK(addr == 0x100000u && region_size == 0x4000u &&
            usable_region_size == 0x2000u && requested_size == 0x2000u);

    hs_common_virtio_mem_backend_config_set_region(&cfg, 0x200000u, 0x8000u,
            0x4000u, 0x3000u);
    hs_common_virtio_mem_backend_config_get_region(&cfg, &addr, &region_size,
            &usable_region_size, &requested_size);
    HS_VIRTIO_TEST_CHECK(addr == 0x200000u && region_size == 0x8000u &&
            usable_region_size == 0x4000u && requested_size == 0x3000u);
    hs_common_virtio_mem_backend_config_get_block(&cfg,
            &block_size, &node_id, &node_id_valid);
    HS_VIRTIO_TEST_CHECK(block_size == 0x2000u && node_id == 9u && node_id_valid == 0u);

    hs_common_virtio_mem_backend_config_set_features(&cfg, 0u, 1u, 0u);
    hs_common_virtio_mem_backend_config_get_features(&cfg,
            &unplugged_inaccessible, &require_unplugged_inaccessible,
            &supports_persistent_suspend);
    HS_VIRTIO_TEST_CHECK(unplugged_inaccessible == 0u &&
            require_unplugged_inaccessible == 1u &&
            supports_persistent_suspend == 0u);
    hs_common_virtio_mem_backend_config_get_region(&cfg, &addr, &region_size,
            &usable_region_size, &requested_size);
    HS_VIRTIO_TEST_CHECK(addr == 0x200000u && requested_size == 0x3000u);

    hs_common_virtio_mem_backend_config_get_block(NULL,
            &block_size, &node_id, &node_id_valid);
    HS_VIRTIO_TEST_CHECK(block_size == 0u && node_id == 0u && node_id_valid == 0u);
    hs_common_virtio_mem_backend_config_get_region(NULL, &addr, &region_size,
            &usable_region_size, &requested_size);
    HS_VIRTIO_TEST_CHECK(addr == 0u && region_size == 0u &&
            usable_region_size == 0u && requested_size == 0u);
    hs_common_virtio_mem_backend_config_get_features(NULL,
            &unplugged_inaccessible, &require_unplugged_inaccessible,
            &supports_persistent_suspend);
    HS_VIRTIO_TEST_CHECK(unplugged_inaccessible == 0u &&
            require_unplugged_inaccessible == 0u &&
            supports_persistent_suspend == 0u);
    hs_common_virtio_mem_backend_config_get_block(&cfg, NULL, NULL, NULL);
    hs_common_virtio_mem_backend_config_get_region(&cfg, NULL, NULL, NULL, NULL);
    hs_common_virtio_mem_backend_config_get_features(&cfg, NULL, NULL, NULL);
    hs_common_virtio_mem_backend_config_init(NULL);
    hs_common_virtio_mem_backend_config_set_block(NULL, 0, 0, 0);
    hs_common_virtio_mem_backend_config_set_region(NULL, 0, 0, 0, 0);
    hs_common_virtio_mem_backend_config_set_features(NULL, 0, 0, 0);
    return true;
}

static bool test_mem_req_resp(void)
{
    hs_common_virtio_mem_req_t req;
    memset(&req, 0xa5, sizeof(req));
    hs_common_virtio_mem_req_init(&req);
    hs_common_virtio_mem_req_t zero_req;
    memset(&zero_req, 0, sizeof(zero_req));
    HS_VIRTIO_TEST_CHECK(memcmp(&req, &zero_req, sizeof(req)) == 0);

    uint16_t type = 0xffffu;
    uint64_t addr = 0;
    uint16_t nb_blocks = 0xffffu;
    hs_common_virtio_mem_req_set(&req, HS_COMMON_VIRTIO_MEM_REQ_PLUG, 0x1000u, 3u);
    hs_common_virtio_mem_req_get(&req, &type, &addr, &nb_blocks);
    HS_VIRTIO_TEST_CHECK(type == HS_COMMON_VIRTIO_MEM_REQ_PLUG &&
            addr == 0x1000u && nb_blocks == 3u);
    HS_VIRTIO_TEST_CHECK(req.padding[0] == 0u && req.padding[1] == 0u &&
            req.padding[2] == 0u);
    hs_common_virtio_mem_req_set(&req, HS_COMMON_VIRTIO_MEM_REQ_UNPLUG, 0x2000u, 4u);
    hs_common_virtio_mem_req_get(&req, &type, &addr, &nb_blocks);
    HS_VIRTIO_TEST_CHECK(type == HS_COMMON_VIRTIO_MEM_REQ_UNPLUG &&
            addr == 0x2000u && nb_blocks == 4u);
    hs_common_virtio_mem_req_set(&req, HS_COMMON_VIRTIO_MEM_REQ_STATE, 0x3000u, 5u);
    hs_common_virtio_mem_req_get(&req, &type, &addr, &nb_blocks);
    HS_VIRTIO_TEST_CHECK(type == HS_COMMON_VIRTIO_MEM_REQ_STATE &&
            addr == 0x3000u && nb_blocks == 5u);
    hs_common_virtio_mem_req_get(NULL, &type, &addr, &nb_blocks);
    HS_VIRTIO_TEST_CHECK(type == 0u && addr == 0u && nb_blocks == 0u);
    hs_common_virtio_mem_req_get(&req, NULL, NULL, NULL);
    hs_common_virtio_mem_req_init(NULL);
    hs_common_virtio_mem_req_set(NULL, 0, 0, 0);

    hs_common_virtio_mem_resp_t resp;
    memset(&resp, 0xa5, sizeof(resp));
    hs_common_virtio_mem_resp_init(&resp);
    hs_common_virtio_mem_resp_t zero_resp;
    memset(&zero_resp, 0, sizeof(zero_resp));
    HS_VIRTIO_TEST_CHECK(memcmp(&resp, &zero_resp, sizeof(resp)) == 0);
    hs_common_virtio_mem_resp_set(&resp, HS_COMMON_VIRTIO_MEM_RESP_ACK,
            HS_COMMON_VIRTIO_MEM_STATE_MIXED);
    hs_common_virtio_mem_resp_get(&resp, &type, &nb_blocks);
    HS_VIRTIO_TEST_CHECK(type == HS_COMMON_VIRTIO_MEM_RESP_ACK &&
            nb_blocks == HS_COMMON_VIRTIO_MEM_STATE_MIXED);
    HS_VIRTIO_TEST_CHECK(resp.padding[0] == 0u && resp.padding[1] == 0u &&
            resp.padding[2] == 0u);
    hs_common_virtio_mem_resp_set(&resp, HS_COMMON_VIRTIO_MEM_RESP_BUSY,
            HS_COMMON_VIRTIO_MEM_STATE_UNPLUGGED);
    hs_common_virtio_mem_resp_get(&resp, &type, &nb_blocks);
    HS_VIRTIO_TEST_CHECK(type == HS_COMMON_VIRTIO_MEM_RESP_BUSY &&
            nb_blocks == HS_COMMON_VIRTIO_MEM_STATE_UNPLUGGED);
    hs_common_virtio_mem_resp_get(NULL, &type, &nb_blocks);
    HS_VIRTIO_TEST_CHECK(type == 0u && nb_blocks == 0u);
    hs_common_virtio_mem_resp_get(&resp, NULL, NULL);
    hs_common_virtio_mem_resp_init(NULL);
    hs_common_virtio_mem_resp_set(NULL, 0, 0);
    return true;
}

static bool test_mem_req_ctx(void)
{
    hs_common_virtio_mem_req_ctx_t ctx;
    memset(&ctx, 0xa5, sizeof(ctx));
    hs_common_virtio_mem_req_ctx_init(&ctx);
    hs_common_virtio_mem_req_ctx_t zero_ctx;
    memset(&zero_ctx, 0, sizeof(zero_ctx));
    HS_VIRTIO_TEST_CHECK(memcmp(&ctx, &zero_ctx, sizeof(ctx)) == 0);

    hs_common_virtio_chain_t chain;
    memset(&chain, 0, sizeof(chain));
    chain.id = 11u;
    chain.ndescs = 2u;
    chain.seq = 5u;
    chain.seg_count = 2u;
    chain.readable_len = 0x100u;
    chain.writable_len = 0x200u;
    chain.has_write = 1u;
    chain.indirect = 1u;
    chain.legacy = 0u;
    chain.segs[0].addr = 0x4000u;
    chain.segs[0].len = 0x80u;
    chain.segs[0].write = 1u;
    hs_common_virtio_mem_req_ctx_set_chain(&ctx, &chain);
    hs_common_virtio_chain_t chain2;
    memset(&chain2, 0xa5, sizeof(chain2));
    hs_common_virtio_mem_req_ctx_get_chain(&ctx, &chain2);
    HS_VIRTIO_TEST_CHECK(memcmp(&chain2, &chain, sizeof(chain)) == 0);

    hs_common_virtio_mem_req_ctx_set_request(&ctx, HS_COMMON_VIRTIO_MEM_REQ_PLUG,
            0x5000u, 6u, 0x123456789ULL, 9u);
    uint32_t req_type = 0;
    uint64_t addr = 0;
    uint16_t nb_blocks = 0;
    uint64_t token = 0;
    uint32_t generation = 0;
    hs_common_virtio_mem_req_ctx_get_request(&ctx, &req_type, &addr,
            &nb_blocks, &token, &generation);
    HS_VIRTIO_TEST_CHECK(req_type == HS_COMMON_VIRTIO_MEM_REQ_PLUG &&
            addr == 0x5000u && nb_blocks == 6u &&
            token == 0x123456789ULL && generation == 9u);
    memset(&chain2, 0xa5, sizeof(chain2));
    hs_common_virtio_mem_req_ctx_get_chain(&ctx, &chain2);
    HS_VIRTIO_TEST_CHECK(memcmp(&chain2, &chain, sizeof(chain)) == 0);

    uint32_t state = 0;
    uint32_t result = 0;
    uint32_t resp_type = 0;
    uint16_t resp_state = 0;
    bool has_write = false;
    bool done = false;
    uint32_t used_len = 0;
    hs_common_virtio_mem_req_ctx_set_result(&ctx, 3u, 2u, 1u, 2u,
            true, true, 16u);
    hs_common_virtio_mem_req_ctx_get_result(&ctx, &state, &result,
            &resp_type, &resp_state, &has_write, &done, &used_len);
    HS_VIRTIO_TEST_CHECK(state == 3u && result == 2u && resp_type == 1u &&
            resp_state == 2u && has_write && done && used_len == 16u);
    hs_common_virtio_mem_req_ctx_get_request(&ctx, &req_type, &addr,
            &nb_blocks, &token, &generation);
    HS_VIRTIO_TEST_CHECK(req_type == HS_COMMON_VIRTIO_MEM_REQ_PLUG &&
            addr == 0x5000u && token == 0x123456789ULL);
    hs_common_virtio_mem_req_ctx_set_result(&ctx, 0u, 0u, 0u, 0u,
            false, false, 0u);
    hs_common_virtio_mem_req_ctx_get_result(&ctx, &state, &result,
            &resp_type, &resp_state, &has_write, &done, &used_len);
    HS_VIRTIO_TEST_CHECK(state == 0u && result == 0u && resp_type == 0u &&
            resp_state == 0u && !has_write && !done && used_len == 0u);

    hs_common_virtio_mem_req_ctx_set_chain(&ctx, NULL);
    memset(&chain2, 0xa5, sizeof(chain2));
    hs_common_virtio_mem_req_ctx_get_chain(&ctx, &chain2);
    HS_VIRTIO_TEST_CHECK(memcmp(&chain2, &zero_ctx.chain, sizeof(chain)) == 0);
    hs_common_virtio_mem_req_ctx_get_chain(NULL, &chain2);
    HS_VIRTIO_TEST_CHECK(memcmp(&chain2, &zero_ctx.chain, sizeof(chain)) == 0);
    hs_common_virtio_mem_req_ctx_get_request(NULL, &req_type, &addr,
            &nb_blocks, &token, &generation);
    HS_VIRTIO_TEST_CHECK(req_type == 0u && addr == 0u && nb_blocks == 0u &&
            token == 0u && generation == 0u);
    hs_common_virtio_mem_req_ctx_get_result(NULL, &state, &result,
            &resp_type, &resp_state, &has_write, &done, &used_len);
    HS_VIRTIO_TEST_CHECK(state == 0u && result == 0u && resp_type == 0u &&
            resp_state == 0u && !has_write && !done && used_len == 0u);
    hs_common_virtio_mem_req_ctx_get_chain(&ctx, NULL);
    hs_common_virtio_mem_req_ctx_get_request(&ctx, NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_mem_req_ctx_get_result(&ctx, NULL, NULL, NULL,
            NULL, NULL, NULL, NULL);
    hs_common_virtio_mem_req_ctx_init(NULL);
    hs_common_virtio_mem_req_ctx_set_chain(NULL, &chain);
    hs_common_virtio_mem_req_ctx_set_request(NULL, 0, 0, 0, 0, 0);
    hs_common_virtio_mem_req_ctx_set_result(NULL, 0, 0, 0, 0, false, false, 0);
    return true;
}

static bool run(void)
{
    if(!test_mem_runtime()) return false;
    if(!test_mem_backend()) return false;
    if(!test_mem_config()) return false;
    if(!test_mem_req_resp()) return false;
    if(!test_mem_req_ctx()) return false;
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
