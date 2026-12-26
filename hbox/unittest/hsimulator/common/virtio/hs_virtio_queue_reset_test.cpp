#include "hs_virtio_test_common.h"

static bool setup_device(hs_virtio_test_fixture_t *fx, uint32_t version)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    hs_common_virtio_feature_set(&f, HS_COMMON_VIRTIO_F_RING_RESET);
    if(!hs_virtio_test_fixture_init_full(fx, version, &f, &f, false, 4))
    {
        return false;
    }
    if(hs_virtio_test_device_init_mmio(&fx->dev) != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    return true;
}

static bool reconfig_queue(hs_virtio_test_fixture_t *fx)
{
    hs_common_virtio_queue_t *q = fx->q;
    if(hs_common_virtio_queue_set_size_locked(q, 4) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_common_virtio_queue_set_desc_addr_locked(q, 0x1000) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_common_virtio_queue_set_driver_addr_locked(q, 0x2000) != HS_COMMON_VIRTIO_OK) return false;
    if(hs_common_virtio_queue_set_device_addr_locked(q, 0x3000) != HS_COMMON_VIRTIO_OK) return false;
    return hs_common_virtio_queue_enable_locked(q) == HS_COMMON_VIRTIO_OK;
}

static bool run(void)
{
    hs_common_virtio_chain_t chain;
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(setup_device(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_2));
        hs_common_virtio_mmio_t *m = &fx.dev.mmio;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 0);
        hs_common_virtio_mmio_bus_write(m, 0x0c0, 4, 1);
        HS_VIRTIO_TEST_CHECK(fx.dev.queue_reset_calls == 1 && fx.dev.last_queue_reset_index == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 0);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.ready == 0 && fx.q->flags.resetting == 0 &&
                             fx.q->size == 0 && fx.q->desc_addr == 0 && fx.q->size_max == 4 && fx.q->role == 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_STATE);
        HS_VIRTIO_TEST_CHECK(reconfig_queue(&fx));
        hs_common_virtio_mmio_deinit(m);
        hs_virtio_test_fixture_finish(&fx);
    }
    {
        hs_virtio_test_fixture_t fx;
        HS_VIRTIO_TEST_CHECK(setup_device(&fx, HS_COMMON_VIRTIO_MMIO_VERSION_3));
        hs_common_virtio_mmio_t *m = &fx.dev.mmio;
        hs_common_virtio_mmio_bus_write(m, 0x0c0, 4, 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 0);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.resetting == 1 && fx.dev.queue_reset_calls == 0);
        hs_common_virtio_mmio_bus_write(m, 0x0c0, 4, 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(fx.q, &chain) == HS_COMMON_VIRTIO_ERR_STATE);
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_locked(fx.q, &c, NULL) == HS_COMMON_VIRTIO_ERR_STATE);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_loop(m) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(fx.dev.queue_reset_calls == 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 0);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.resetting == 0 && fx.q->size == 0 && fx.q->size_max == 4 && fx.q->role == 1);
        hs_common_virtio_mmio_bus_write(m, 0x0c0, 4, 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 1);
        uint32_t gen = hs_common_virtio_device_config_generation_get(&fx.dev.base);
        hs_common_virtio_mmio_bus_write(m, 0x070, 4, 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x0c0, 4) == 0);
        HS_VIRTIO_TEST_CHECK(fx.q->flags.resetting == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_loop(m) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&fx.dev.base) == gen + 1);
        hs_common_virtio_mmio_deinit(m);
        hs_virtio_test_fixture_finish(&fx);
    }
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
