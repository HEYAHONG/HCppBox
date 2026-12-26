#include "hs_virtio_test_common.h"

typedef struct
{
    hs_virtio_test_mem_t mem;
    hs_virtio_test_lock_t lock;
    hs_virtio_test_irq_t irq;
    hs_virtio_test_device_t dev;
    hs_common_virtio_queue_t *q;
    uint32_t apply_event;
    hs_common_virtio_error_t apply_err;
} sw_ctx_t;

static hs_common_virtio_error_t apply_loop(void *usr, const hs_common_virtio_device_t *dev)
{
    hs_virtio_test_device_t *m = (hs_virtio_test_device_t *)usr;
    sw_ctx_t *ctx = (sw_ctx_t *)m->user_ctx;
    if(ctx->apply_event)
    {
        ctx->apply_err = hs_common_virtio_device_config_changed_locked(
                (hs_common_virtio_device_t *)dev, true);
    }
    return HS_COMMON_VIRTIO_OK;
}

static bool sw_init(sw_ctx_t *s)
{
    memset(s, 0, sizeof(*s));
    hs_virtio_test_mem_init(&s->mem);
    hs_virtio_test_lock_init(&s->lock);
    hs_virtio_test_irq_init(&s->irq, &s->lock);
    hs_virtio_test_device_setup(&s->dev, &s->mem, &s->lock, &s->irq,
            HS_COMMON_VIRTIO_MMIO_VERSION_2, 1, 8);
    s->dev.ops.config_size_max = 4;
    s->dev.config_space[0] = 0x5a;
    hs_common_virtio_feature_set(&s->dev.ops.device_features, HS_COMMON_VIRTIO_F_SUSPEND);
    s->dev.ops.loop = apply_loop;
    s->dev.user_ctx = s;
    if(hs_virtio_test_device_init(&s->dev) != HS_COMMON_VIRTIO_OK) return false;
    hs_common_virtio_features_t guest;
    hs_common_virtio_features_zero(&guest);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_VERSION_1);
    hs_common_virtio_feature_set(&guest, HS_COMMON_VIRTIO_F_SUSPEND);
    if(hs_virtio_test_device_negotiate_modern(&s->dev, &guest) != HS_COMMON_VIRTIO_OK) return false;
    s->q = hs_virtio_test_queue_split(&s->dev, 0, 4, 0x1000, 0x2000, 0x3000);
    if(s->q == NULL) return false;
    return hs_virtio_test_device_init_mmio(&s->dev) == HS_COMMON_VIRTIO_OK;
}

static bool run(void)
{
    {
        sw_ctx_t s;
        HS_VIRTIO_TEST_CHECK(sw_init(&s));
        hs_common_virtio_mmio_t *m = &s.dev.mmio;
        hs_common_virtio_queue_t *q = s.q;
        hs_virtio_test_split_desc(&s.mem, 0x1000, 0, 0x4000, 4, 0, 0);
        hs_virtio_test_split_avail(&s.mem, 1);
        hs_virtio_test_split_ring(&s.mem, 0, 0);
        hs_common_virtio_chain_t chain;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(q->inuse == 1);
        hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_SUSPEND);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&s.dev.base));
        HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&s.dev.base));
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0x0fu);
        HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_config_update_allowed(&s.dev.base));
        uint32_t gen = hs_common_virtio_device_config_generation_get(&s.dev.base);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_changed(&s.dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_bump(&s.dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&s.dev.base) == gen);
        hs_common_virtio_mmio_bus_write(m, 0x100, 4, 0xdeadbeefu);
        HS_VIRTIO_TEST_CHECK(s.dev.config_space[0] == 0x5a);
        hs_common_virtio_mmio_bus_write(m, 0x038, 4, 8);
        HS_VIRTIO_TEST_CHECK(q->size == 4);
        hs_common_virtio_mmio_bus_write(m, 0x080, 4, 0x5000);
        HS_VIRTIO_TEST_CHECK(q->desc_addr == 0x1000);
        hs_common_virtio_mmio_bus_write(m, 0x044, 4, 0);
        HS_VIRTIO_TEST_CHECK(q->flags.ready == 1);
        hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0);
        HS_VIRTIO_TEST_CHECK(s.dev.queue_notify_calls == 0);
        hs_common_virtio_mmio_bus_write(m, 0x0ac, 4, 0);
        HS_VIRTIO_TEST_CHECK(m->shm_sel == HS_COMMON_VIRTIO_MMIO_SHM_SEL_NONE);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x100, 1) == 0x5a);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_ERR_STATE);
        hs_common_virtio_queue_cursor_t cur;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_begin_locked(q, &cur) == HS_COMMON_VIRTIO_ERR_STATE);
        hs_common_virtio_completion_t comp;
        memset(&comp, 0, sizeof(comp));
        comp.id = chain.id; comp.len = 4; comp.ndescs = chain.ndescs; comp.seq = chain.seq;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_batch_locked(q, &comp, 1, true, NULL) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(q->inuse == 0 && q->flags.notify_pending == 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_notify_used_locked(q) == true);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&s.dev.base) == 1);
        hs_common_virtio_mmio_bus_write(m, 0x064, 4, 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&s.dev.base) == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_loop(m) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&s.dev.base));
        HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspend_pending(&s.dev.base));
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0x1bu);
        HS_VIRTIO_TEST_CHECK(q->flags.ready == 1);
        hs_common_virtio_mmio_bus_write(m, 0x100, 4, 0x11111111u);
        HS_VIRTIO_TEST_CHECK(s.dev.config_space[0] == 0x5a);
        hs_common_virtio_mmio_bus_write(m, 0x038, 4, 8);
        HS_VIRTIO_TEST_CHECK(q->size == 4);
        hs_common_virtio_mmio_bus_write(m, 0x044, 4, 0);
        HS_VIRTIO_TEST_CHECK(q->flags.ready == 1);
        hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0);
        HS_VIRTIO_TEST_CHECK(s.dev.queue_notify_calls == 0);
        hs_common_virtio_mmio_bus_write(m, 0x0ac, 4, 0);
        HS_VIRTIO_TEST_CHECK(m->shm_sel == HS_COMMON_VIRTIO_MMIO_SHM_SEL_NONE);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x100, 1) == 0x5a);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_changed(&s.dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_bump(&s.dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&s.dev.base) == gen);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_ERR_STATE);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_peek_begin_locked(q, &cur) == HS_COMMON_VIRTIO_ERR_STATE);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_batch_locked(q, &comp, 1, true, NULL) == HS_COMMON_VIRTIO_ERR_STATE);
        uint32_t reads = s.mem.read_calls;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_notify_used_locked(q) == false);
        HS_VIRTIO_TEST_CHECK(s.mem.read_calls == reads);
        hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_DRIVER_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&s.dev.base));
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0x1bu);
        HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_config_update_allowed(&s.dev.base));
        hs_common_virtio_mmio_bus_write(m, 0x100, 4, 0x22222222u);
        HS_VIRTIO_TEST_CHECK(s.dev.config_space[0] == 0x5a);
        hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0);
        HS_VIRTIO_TEST_CHECK(s.dev.queue_notify_calls == 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_complete_batch_locked(q, &comp, 1, true, NULL) == HS_COMMON_VIRTIO_ERR_STATE);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_pop_locked(q, &chain) == HS_COMMON_VIRTIO_ERR_STATE);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_notify_used_locked(q) == false);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_loop(m) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&s.dev.base));
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_update_allowed(&s.dev.base));
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x070, 4) == 0x0fu);
        hs_common_virtio_mmio_bus_write(m, 0x100, 1, 0x77);
        HS_VIRTIO_TEST_CHECK(s.dev.config_space[0] == 0x77);
        hs_common_virtio_mmio_bus_write(m, 0x044, 4, 0);
        hs_common_virtio_mmio_bus_write(m, 0x038, 4, 8);
        HS_VIRTIO_TEST_CHECK(q->size == 8 && q->flags.config_dirty == 1);
        hs_common_virtio_mmio_bus_write(m, 0x044, 4, 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x044, 4) == 1);
        hs_common_virtio_mmio_bus_write(m, 0x050, 4, 0);
        HS_VIRTIO_TEST_CHECK(s.dev.queue_notify_calls == 1);
        gen = hs_common_virtio_device_config_generation_get(&s.dev.base);
        s.apply_event = 1;
        s.apply_err = HS_COMMON_VIRTIO_OK;
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_loop(m) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(s.apply_err == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&s.dev.base) == gen + 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_bus_read(m, 0x060, 4) == 2);
        hs_common_virtio_mmio_deinit(m);
        hs_common_virtio_device_deinit(&s.dev.base);
    }
    {
        sw_ctx_t s;
        HS_VIRTIO_TEST_CHECK(sw_init(&s));
        hs_common_virtio_mmio_t *m = &s.dev.mmio;
        s.dev.ops.suspend_ready = hs_virtio_test_dummy_suspend_ready;
        s.dev.suspend_result = HS_COMMON_VIRTIO_SUSPEND_FAILED;
        uint32_t gen = hs_common_virtio_device_config_generation_get(&s.dev.base);
        hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_SUSPEND);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspend_pending(&s.dev.base));
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_loop(m) != HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspend_pending(&s.dev.base));
        HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_suspended(&s.dev.base));
        HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&s.dev.base) & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) != 0);
        HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&s.dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&s.dev.base) == gen + 1);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get(&s.dev.base) == 2);
        HS_VIRTIO_TEST_CHECK(s.irq.rises == 1);
        hs_common_virtio_mmio_deinit(m);
        hs_common_virtio_device_deinit(&s.dev.base);
    }
    {
        sw_ctx_t s;
        HS_VIRTIO_TEST_CHECK(sw_init(&s));
        hs_common_virtio_mmio_t *m = &s.dev.mmio;
        s.dev.ops.suspend_ready = hs_virtio_test_dummy_suspend_ready;
        s.dev.suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
        hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_SUSPEND);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_loop(m) == HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&s.dev.base));
        hs_common_virtio_mmio_bus_write(m, 0x064, 4, 3);
        uint32_t gen = hs_common_virtio_device_config_generation_get(&s.dev.base);
        uint32_t calls = s.irq.calls;
        s.dev.suspend_result = HS_COMMON_VIRTIO_SUSPEND_FAILED;
        hs_common_virtio_mmio_bus_write(m, 0x070, 4, HS_COMMON_VIRTIO_STATUS_DRIVER_OK);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_resume_pending(&s.dev.base));
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_loop(m) != HS_COMMON_VIRTIO_OK);
        HS_VIRTIO_TEST_CHECK(!hs_common_virtio_device_resume_pending(&s.dev.base));
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_suspended(&s.dev.base));
        HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&s.dev.base) & HS_COMMON_VIRTIO_STATUS_SUSPEND) != 0);
        HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&s.dev.base) & HS_COMMON_VIRTIO_STATUS_DRIVER_OK) == 0);
        HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_status_get(&s.dev.base) & HS_COMMON_VIRTIO_STATUS_DEVICE_NEEDS_RESET) != 0);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(&s.dev.base) == gen);
        HS_VIRTIO_TEST_CHECK((hs_common_virtio_device_interrupt_status_get(&s.dev.base) & 2) == 0);
        HS_VIRTIO_TEST_CHECK(s.irq.calls == calls);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_changed(&s.dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
        HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_bump(&s.dev.base) == HS_COMMON_VIRTIO_ERR_STATE);
        hs_common_virtio_mmio_deinit(m);
        hs_common_virtio_device_deinit(&s.dev.base);
    }
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
