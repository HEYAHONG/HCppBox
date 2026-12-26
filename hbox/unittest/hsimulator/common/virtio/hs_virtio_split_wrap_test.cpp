#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_virtio_test_fixture_t fx;
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_fixture_init(&fx, false, 4));
    hs_common_virtio_queue_t *q = fx.q;
    for(uint32_t i = 0; i < 4; i++)
    {
        hs_virtio_test_split_desc(&fx.mem, 0x1000, i, 0x4000 + 0x100u * i, 2 + i, 0, 0);
    }
    q->last_avail_idx = 0xfffe;
    q->used_idx = 0xfffe;
    hs_virtio_test_mem_store_u16(&fx.mem, 0x2004 + 2u * 2, 0);
    hs_virtio_test_mem_store_u16(&fx.mem, 0x2004 + 2u * 3, 1);
    hs_virtio_test_mem_store_u16(&fx.mem, 0x2004 + 0, 2);
    hs_virtio_test_split_avail(&fx.mem, 1);
    hs_virtio_test_split_set_used_idx(&fx.mem, 0xfffe);
    hs_common_virtio_chain_t chains[3];
    hs_common_virtio_completion_t comps[3];
    for(uint32_t i = 0; i < 3; i++)
    {
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chains[i]) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(chains[i].id == i);
        memset(&comps[i], 0, sizeof(comps[i]));
        comps[i].id = chains[i].id;
        comps[i].len = i + 1;
        comps[i].ndescs = chains[i].ndescs;
        comps[i].seq = chains[i].seq;
    }
    HS_VIRTIO_TEST_CHECK(q->last_avail_idx == 1 && q->inuse == 3);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_batch_locked(q, comps, 3, false, NULL) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(q->used_idx == 1 && q->inuse == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u16(&fx.mem, 0x3002) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&fx.mem, 0x3004 + 8u * 2) == 0);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&fx.mem, 0x3004 + 8u * 3) == 1);
    HS_VIRTIO_TEST_CHECK(hs_virtio_test_mem_load_u32(&fx.mem, 0x3004 + 8u * 0) == 2);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chains[0]) == HS_COMMON_VIRTIO_ERR_EMPTY);
    hs_virtio_test_fixture_finish(&fx);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
