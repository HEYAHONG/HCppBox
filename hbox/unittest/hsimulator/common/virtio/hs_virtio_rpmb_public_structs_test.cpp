#include "hs_virtio_rpmb_test_common.h"

static bool test_rpmb_runtime(void)
{
    static int mem_tag;
    static int lock_tag;
    static int irq_tag;
    hs_common_virtio_rpmb_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_rpmb_runtime_init(&rt);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.mem.write == NULL &&
            rt.mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.lock.lock == NULL && rt.lock.unlock == NULL &&
            rt.lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_runtime_get_transport_version(&rt) ==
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
    hs_common_virtio_rpmb_runtime_set_io(&rt, &mem, &lock,
            hs_virtio_test_irq_cb, &irq_tag);
    hs_common_virtio_guest_mem_t mem2;
    hs_common_virtio_lock_t lock2;
    hs_common_virtio_irq_callback_t irq2 = NULL;
    void *irq_usr2 = NULL;
    memset(&mem2, 0xa5, sizeof(mem2));
    memset(&lock2, 0xa5, sizeof(lock2));
    hs_common_virtio_rpmb_runtime_get_io(&rt, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(memcmp(&mem2, &mem, sizeof(mem)) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(&lock2, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(irq2 == hs_virtio_test_irq_cb);
    HS_VIRTIO_TEST_CHECK(irq_usr2 == &irq_tag);
    hs_common_virtio_rpmb_runtime_set_transport_version(&rt,
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_2);
    HS_VIRTIO_TEST_CHECK(rt.mem.usr == &mem_tag);
    hs_common_virtio_rpmb_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_2);
    hs_common_virtio_rpmb_runtime_get_io(NULL, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(mem2.read == NULL && lock2.lock == NULL &&
            irq2 == NULL && irq_usr2 == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_runtime_get_transport_version(NULL) == 0);
    hs_common_virtio_rpmb_runtime_get_io(&rt, NULL, NULL, NULL, NULL);
    hs_common_virtio_rpmb_runtime_init(NULL);
    hs_common_virtio_rpmb_runtime_set_io(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_rpmb_runtime_set_transport_version(NULL, 1);
    return true;
}

static bool test_rpmb_backend(void)
{
    static int tag;
    hs_common_virtio_rpmb_backend_config_t cfg;
    hs_common_virtio_rpmb_backend_config_init(&cfg);
    hs_common_virtio_rpmb_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_rpmb_backend_init(&backend);
    hs_common_virtio_rpmb_backend_t zero;
    memset(&zero, 0, sizeof(zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&backend, &zero, sizeof(backend)) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_backend_get_usr(NULL) == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_backend_get_config(NULL) == NULL);

    hs_common_virtio_rpmb_backend_set_usr(&backend, &tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_backend_get_usr(&backend) == &tag);
    hs_common_virtio_rpmb_backend_set_config(&backend, &cfg);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_backend_get_config(&backend) == &cfg);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_backend_get_usr(&backend) == &tag);
    hs_common_virtio_rpmb_backend_set_config(&backend, NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_backend_get_config(&backend) == NULL);
    hs_common_virtio_rpmb_backend_set_usr(&backend, NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_backend_get_usr(&backend) == NULL);

    hs_common_virtio_rpmb_backend_set_key_callbacks(&backend,
            hs_rpmb_mock_key_present, hs_rpmb_mock_key_program,
            hs_rpmb_mock_mac_begin, hs_rpmb_mock_mac_update, hs_rpmb_mock_mac_final);
    decltype(hs_rpmb_mock_key_present) *key_present = NULL;
    decltype(hs_rpmb_mock_key_program) *key_program = NULL;
    decltype(hs_rpmb_mock_mac_begin) *mac_begin = NULL;
    decltype(hs_rpmb_mock_mac_update) *mac_update = NULL;
    decltype(hs_rpmb_mock_mac_final) *mac_final = NULL;
    hs_common_virtio_rpmb_backend_get_key_callbacks(&backend,
            &key_present, &key_program, &mac_begin, &mac_update, &mac_final);
    HS_VIRTIO_TEST_CHECK(key_present == hs_rpmb_mock_key_present);
    HS_VIRTIO_TEST_CHECK(key_program == hs_rpmb_mock_key_program);
    HS_VIRTIO_TEST_CHECK(mac_begin == hs_rpmb_mock_mac_begin);
    HS_VIRTIO_TEST_CHECK(mac_update == hs_rpmb_mock_mac_update);
    HS_VIRTIO_TEST_CHECK(mac_final == hs_rpmb_mock_mac_final);
    HS_VIRTIO_TEST_CHECK(backend.counter_get == NULL && backend.counter_commit == NULL &&
            backend.data_read_block == NULL && backend.data_write_block == NULL &&
            backend.deinit == NULL);

    hs_common_virtio_rpmb_backend_set_counter_callbacks(&backend,
            hs_rpmb_mock_counter_get, hs_rpmb_mock_counter_commit);
    decltype(hs_rpmb_mock_counter_get) *counter_get = NULL;
    decltype(hs_rpmb_mock_counter_commit) *counter_commit = NULL;
    hs_common_virtio_rpmb_backend_get_counter_callbacks(&backend,
            &counter_get, &counter_commit);
    HS_VIRTIO_TEST_CHECK(counter_get == hs_rpmb_mock_counter_get);
    HS_VIRTIO_TEST_CHECK(counter_commit == hs_rpmb_mock_counter_commit);
    HS_VIRTIO_TEST_CHECK(backend.key_present == hs_rpmb_mock_key_present &&
            backend.mac_final == hs_rpmb_mock_mac_final);
    HS_VIRTIO_TEST_CHECK(backend.data_read_block == NULL &&
            backend.data_write_block == NULL && backend.deinit == NULL);

    hs_common_virtio_rpmb_backend_set_frame_callbacks(&backend,
            hs_rpmb_mock_data_read_block, hs_rpmb_mock_data_write_block);
    decltype(hs_rpmb_mock_data_read_block) *data_read_block = NULL;
    decltype(hs_rpmb_mock_data_write_block) *data_write_block = NULL;
    hs_common_virtio_rpmb_backend_get_frame_callbacks(&backend,
            &data_read_block, &data_write_block);
    HS_VIRTIO_TEST_CHECK(data_read_block == hs_rpmb_mock_data_read_block);
    HS_VIRTIO_TEST_CHECK(data_write_block == hs_rpmb_mock_data_write_block);
    HS_VIRTIO_TEST_CHECK(backend.counter_get == hs_rpmb_mock_counter_get &&
            backend.counter_commit == hs_rpmb_mock_counter_commit);
    HS_VIRTIO_TEST_CHECK(backend.deinit == NULL);

    hs_common_virtio_rpmb_backend_set_lifecycle_callbacks(&backend,
            hs_rpmb_mock_deinit);
    decltype(hs_rpmb_mock_deinit) *deinit = NULL;
    hs_common_virtio_rpmb_backend_get_lifecycle_callbacks(&backend, &deinit);
    HS_VIRTIO_TEST_CHECK(deinit == hs_rpmb_mock_deinit);
    HS_VIRTIO_TEST_CHECK(backend.data_read_block == hs_rpmb_mock_data_read_block &&
            backend.data_write_block == hs_rpmb_mock_data_write_block);

    hs_common_virtio_rpmb_backend_get_key_callbacks(NULL,
            &key_present, &key_program, &mac_begin, &mac_update, &mac_final);
    HS_VIRTIO_TEST_CHECK(key_present == NULL && key_program == NULL &&
            mac_begin == NULL && mac_update == NULL && mac_final == NULL);
    hs_common_virtio_rpmb_backend_get_counter_callbacks(NULL,
            &counter_get, &counter_commit);
    HS_VIRTIO_TEST_CHECK(counter_get == NULL && counter_commit == NULL);
    hs_common_virtio_rpmb_backend_get_frame_callbacks(NULL,
            &data_read_block, &data_write_block);
    HS_VIRTIO_TEST_CHECK(data_read_block == NULL && data_write_block == NULL);
    hs_common_virtio_rpmb_backend_get_lifecycle_callbacks(NULL, &deinit);
    HS_VIRTIO_TEST_CHECK(deinit == NULL);
    hs_common_virtio_rpmb_backend_get_key_callbacks(&backend,
            NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_rpmb_backend_get_counter_callbacks(&backend, NULL, NULL);
    hs_common_virtio_rpmb_backend_get_frame_callbacks(&backend, NULL, NULL);
    hs_common_virtio_rpmb_backend_get_lifecycle_callbacks(&backend, NULL);

    hs_common_virtio_rpmb_backend_init(NULL);
    hs_common_virtio_rpmb_backend_set_usr(NULL, NULL);
    hs_common_virtio_rpmb_backend_set_config(NULL, NULL);
    hs_common_virtio_rpmb_backend_set_key_callbacks(NULL, NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_rpmb_backend_set_counter_callbacks(NULL, NULL, NULL);
    hs_common_virtio_rpmb_backend_set_frame_callbacks(NULL, NULL, NULL);
    hs_common_virtio_rpmb_backend_set_lifecycle_callbacks(NULL, NULL);
    return true;
}

static bool test_rpmb_config(void)
{
    hs_common_virtio_rpmb_backend_config_t cfg;
    memset(&cfg, 0xa5, sizeof(cfg));
    hs_common_virtio_rpmb_backend_config_init(&cfg);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_backend_config_get_capacity(&cfg) == 1u);
    uint8_t max_wr_cnt = 0xffu;
    uint8_t max_rd_cnt = 0xffu;
    hs_common_virtio_rpmb_backend_config_get_limits(&cfg, &max_wr_cnt, &max_rd_cnt);
    HS_VIRTIO_TEST_CHECK(max_wr_cnt == 0u && max_rd_cnt == 0u);

    hs_common_virtio_rpmb_backend_config_set_capacity(&cfg, 7u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_backend_config_get_capacity(&cfg) == 7u);
    hs_common_virtio_rpmb_backend_config_get_limits(&cfg, &max_wr_cnt, &max_rd_cnt);
    HS_VIRTIO_TEST_CHECK(max_wr_cnt == 0u && max_rd_cnt == 0u);

    hs_common_virtio_rpmb_backend_config_set_limits(&cfg, 4u, 8u);
    hs_common_virtio_rpmb_backend_config_get_limits(&cfg, &max_wr_cnt, &max_rd_cnt);
    HS_VIRTIO_TEST_CHECK(max_wr_cnt == 4u && max_rd_cnt == 8u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_backend_config_get_capacity(&cfg) == 7u);

    HS_VIRTIO_TEST_CHECK(hs_common_virtio_rpmb_backend_config_get_capacity(NULL) == 0u);
    hs_common_virtio_rpmb_backend_config_get_limits(NULL, &max_wr_cnt, &max_rd_cnt);
    HS_VIRTIO_TEST_CHECK(max_wr_cnt == 0u && max_rd_cnt == 0u);
    hs_common_virtio_rpmb_backend_config_get_limits(&cfg, NULL, NULL);
    hs_common_virtio_rpmb_backend_config_init(NULL);
    hs_common_virtio_rpmb_backend_config_set_capacity(NULL, 1);
    hs_common_virtio_rpmb_backend_config_set_limits(NULL, 1, 2);
    return true;
}

static bool test_rpmb_frame(void)
{
    hs_common_virtio_rpmb_frame_t frame;
    memset(&frame, 0xa5, sizeof(frame));
    hs_common_virtio_rpmb_frame_init(&frame);
    hs_common_virtio_rpmb_frame_t zero_frame;
    memset(&zero_frame, 0, sizeof(zero_frame));
    HS_VIRTIO_TEST_CHECK(memcmp(&frame, &zero_frame, sizeof(frame)) == 0);

    uint8_t key_mac[32];
    uint8_t data[256];
    uint8_t nonce[16];
    uint8_t key_mac2[32];
    uint8_t data2[256];
    uint8_t nonce2[16];
    for(uint32_t i = 0; i < 32; i++) key_mac[i] = (uint8_t)(0x10u + i);
    for(uint32_t i = 0; i < 256; i++) data[i] = (uint8_t)(i ^ 0x5au);
    for(uint32_t i = 0; i < 16; i++) nonce[i] = (uint8_t)(0x80u + i);

    hs_common_virtio_rpmb_frame_set_key_mac(&frame, key_mac);
    hs_common_virtio_rpmb_frame_set_data(&frame, data);
    hs_common_virtio_rpmb_frame_set_nonce(&frame, nonce);
    memset(key_mac2, 0, sizeof(key_mac2));
    memset(data2, 0, sizeof(data2));
    memset(nonce2, 0, sizeof(nonce2));
    hs_common_virtio_rpmb_frame_get_key_mac(&frame, key_mac2);
    hs_common_virtio_rpmb_frame_get_data(&frame, data2);
    hs_common_virtio_rpmb_frame_get_nonce(&frame, nonce2);
    HS_VIRTIO_TEST_CHECK(memcmp(key_mac2, key_mac, 32) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(data2, data, 256) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(nonce2, nonce, 16) == 0);

    hs_common_virtio_rpmb_frame_set_header(&frame, 0x11223344u, 0x1234u,
            0x0002u, 0x0003u, 0x0400u);
    uint32_t write_counter = 0;
    uint16_t address = 0;
    uint16_t block_count = 0;
    uint16_t result = 0;
    uint16_t req_resp = 0;
    hs_common_virtio_rpmb_frame_get_header(&frame, &write_counter, &address,
            &block_count, &result, &req_resp);
    HS_VIRTIO_TEST_CHECK(write_counter == 0x11223344u && address == 0x1234u &&
            block_count == 0x0002u && result == 0x0003u && req_resp == 0x0400u);
    HS_VIRTIO_TEST_CHECK(frame.write_counter[0] == 0x11u &&
            frame.write_counter[1] == 0x22u &&
            frame.write_counter[2] == 0x33u &&
            frame.write_counter[3] == 0x44u);
    HS_VIRTIO_TEST_CHECK(frame.address[0] == 0x12u && frame.address[1] == 0x34u);
    HS_VIRTIO_TEST_CHECK(frame.block_count[0] == 0x00u && frame.block_count[1] == 0x02u);
    HS_VIRTIO_TEST_CHECK(frame.result[0] == 0x00u && frame.result[1] == 0x03u);
    HS_VIRTIO_TEST_CHECK(frame.req_resp[0] == 0x04u && frame.req_resp[1] == 0x00u);
    memset(key_mac2, 0, sizeof(key_mac2));
    memset(data2, 0, sizeof(data2));
    memset(nonce2, 0, sizeof(nonce2));
    hs_common_virtio_rpmb_frame_get_key_mac(&frame, key_mac2);
    hs_common_virtio_rpmb_frame_get_data(&frame, data2);
    hs_common_virtio_rpmb_frame_get_nonce(&frame, nonce2);
    HS_VIRTIO_TEST_CHECK(memcmp(key_mac2, key_mac, 32) == 0 &&
            memcmp(data2, data, 256) == 0 && memcmp(nonce2, nonce, 16) == 0);

    hs_common_virtio_rpmb_frame_set_key_mac(&frame, NULL);
    hs_common_virtio_rpmb_frame_get_key_mac(&frame, key_mac2);
    for(uint32_t i = 0; i < 32; i++)
    {
        HS_VIRTIO_TEST_CHECK(key_mac2[i] == 0u);
    }
    hs_common_virtio_rpmb_frame_set_data(&frame, NULL);
    hs_common_virtio_rpmb_frame_get_data(&frame, data2);
    for(uint32_t i = 0; i < 256; i++)
    {
        HS_VIRTIO_TEST_CHECK(data2[i] == 0u);
    }
    hs_common_virtio_rpmb_frame_set_nonce(&frame, NULL);
    hs_common_virtio_rpmb_frame_get_nonce(&frame, nonce2);
    for(uint32_t i = 0; i < 16; i++)
    {
        HS_VIRTIO_TEST_CHECK(nonce2[i] == 0u);
    }
    hs_common_virtio_rpmb_frame_get_header(&frame, &write_counter, &address,
            &block_count, &result, &req_resp);
    HS_VIRTIO_TEST_CHECK(write_counter == 0x11223344u && address == 0x1234u &&
            block_count == 0x0002u && result == 0x0003u && req_resp == 0x0400u);

    memset(key_mac2, 0xa5, sizeof(key_mac2));
    memset(data2, 0xa5, sizeof(data2));
    memset(nonce2, 0xa5, sizeof(nonce2));
    hs_common_virtio_rpmb_frame_get_key_mac(NULL, key_mac2);
    hs_common_virtio_rpmb_frame_get_data(NULL, data2);
    hs_common_virtio_rpmb_frame_get_nonce(NULL, nonce2);
    for(uint32_t i = 0; i < 32; i++)
    {
        HS_VIRTIO_TEST_CHECK(key_mac2[i] == 0u);
    }
    for(uint32_t i = 0; i < 256; i++)
    {
        HS_VIRTIO_TEST_CHECK(data2[i] == 0u);
    }
    for(uint32_t i = 0; i < 16; i++)
    {
        HS_VIRTIO_TEST_CHECK(nonce2[i] == 0u);
    }
    hs_common_virtio_rpmb_frame_get_header(NULL, &write_counter, &address,
            &block_count, &result, &req_resp);
    HS_VIRTIO_TEST_CHECK(write_counter == 0u && address == 0u && block_count == 0u &&
            result == 0u && req_resp == 0u);
    hs_common_virtio_rpmb_frame_get_key_mac(&frame, NULL);
    hs_common_virtio_rpmb_frame_get_data(&frame, NULL);
    hs_common_virtio_rpmb_frame_get_nonce(&frame, NULL);
    hs_common_virtio_rpmb_frame_get_header(&frame, NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_rpmb_frame_init(NULL);
    hs_common_virtio_rpmb_frame_set_key_mac(NULL, key_mac);
    hs_common_virtio_rpmb_frame_set_data(NULL, data);
    hs_common_virtio_rpmb_frame_set_nonce(NULL, nonce);
    hs_common_virtio_rpmb_frame_set_header(NULL, 0, 0, 0, 0, 0);
    return true;
}

static bool test_rpmb_req_ctx(void)
{
    hs_common_virtio_rpmb_req_ctx_t ctx;
    memset(&ctx, 0xa5, sizeof(ctx));
    hs_common_virtio_rpmb_req_ctx_init(&ctx);
    hs_common_virtio_rpmb_req_ctx_t zero_ctx;
    memset(&zero_ctx, 0, sizeof(zero_ctx));
    HS_VIRTIO_TEST_CHECK(memcmp(&ctx, &zero_ctx, sizeof(ctx)) == 0);

    hs_common_virtio_chain_t chain;
    memset(&chain, 0, sizeof(chain));
    chain.id = 7u;
    chain.ndescs = 3u;
    chain.seq = 2u;
    chain.seg_count = 3u;
    chain.readable_len = 100u;
    chain.writable_len = 50u;
    chain.has_write = 1u;
    chain.indirect = 1u;
    chain.legacy = 1u;
    chain.segs[0].addr = 0x1000u;
    chain.segs[0].len = 64u;
    chain.segs[0].write = 1u;
    hs_common_virtio_rpmb_req_ctx_set(&ctx, &chain, 5u);
    hs_common_virtio_chain_t chain2;
    memset(&chain2, 0xa5, sizeof(chain2));
    uint32_t state = 0;
    hs_common_virtio_rpmb_req_ctx_get(&ctx, &chain2, &state);
    HS_VIRTIO_TEST_CHECK(memcmp(&chain2, &chain, sizeof(chain)) == 0);
    HS_VIRTIO_TEST_CHECK(state == 5u && ctx.reserved_flags == 0u);

    hs_common_virtio_rpmb_req_ctx_set(&ctx, NULL, 9u);
    memset(&chain2, 0xa5, sizeof(chain2));
    hs_common_virtio_rpmb_req_ctx_get(&ctx, &chain2, &state);
    HS_VIRTIO_TEST_CHECK(memcmp(&chain2, &zero_ctx.chain, sizeof(chain)) == 0);
    HS_VIRTIO_TEST_CHECK(state == 9u);
    hs_common_virtio_rpmb_req_ctx_get(&ctx, NULL, NULL);
    hs_common_virtio_rpmb_req_ctx_get(NULL, &chain2, &state);
    HS_VIRTIO_TEST_CHECK(memcmp(&chain2, &zero_ctx.chain, sizeof(chain)) == 0);
    HS_VIRTIO_TEST_CHECK(state == 0u);
    hs_common_virtio_rpmb_req_ctx_get(NULL, NULL, NULL);
    hs_common_virtio_rpmb_req_ctx_init(NULL);
    hs_common_virtio_rpmb_req_ctx_set(NULL, &chain, 1u);
    return true;
}

static bool run(void)
{
    if(!test_rpmb_runtime()) return false;
    if(!test_rpmb_backend()) return false;
    if(!test_rpmb_config()) return false;
    if(!test_rpmb_frame()) return false;
    if(!test_rpmb_req_ctx()) return false;
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
