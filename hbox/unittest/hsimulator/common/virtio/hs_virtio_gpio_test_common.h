#ifndef __HS_VIRTIO_GPIO_TEST_COMMON_H__
#define __HS_VIRTIO_GPIO_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

typedef struct hs_gpio_test_mock
{
    uint32_t fail_flags;
    uint32_t fail_line;
    uint32_t get_calls;
    uint32_t set_value_calls;
    uint32_t set_direction_calls;
    uint32_t set_irq_calls;
    uint32_t reset_calls;
    uint32_t deinit_calls;
    uint8_t levels[HS_COMMON_VIRTIO_GPIO_MAX_LINES];
    uint8_t directions[HS_COMMON_VIRTIO_GPIO_MAX_LINES];
    uint8_t irq_types[HS_COMMON_VIRTIO_GPIO_MAX_LINES];
    hs_common_virtio_suspend_result_t suspend_result;
} hs_gpio_test_mock_t;

enum
{
    HS_GPIO_FAIL_GET = 1u << 0,
    HS_GPIO_FAIL_SET_VALUE = 1u << 1,
    HS_GPIO_FAIL_SET_DIR = 1u << 2,
    HS_GPIO_FAIL_SET_IRQ = 1u << 3,
};

static inline bool hs_gpio_mock_fail(hs_gpio_test_mock_t *m, uint32_t flag,
        uint16_t gpio)
{
    if((m->fail_flags & flag) == 0)
    {
        return false;
    }
    return m->fail_line == 0xffffu || m->fail_line == gpio;
}

static inline bool hs_gpio_mock_get_value(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t *level)
{
    hs_gpio_test_mock_t *m = (hs_gpio_test_mock_t *)dev->backend_copy.usr;
    m->get_calls++;
    if(hs_gpio_mock_fail(m, HS_GPIO_FAIL_GET, gpio)) return false;
    if(level != NULL) *level = m->levels[gpio] & 1u;
    return true;
}

static inline bool hs_gpio_mock_set_value(hs_common_virtio_gpio_t *dev, uint16_t gpio, uint8_t level)
{
    hs_gpio_test_mock_t *m = (hs_gpio_test_mock_t *)dev->backend_copy.usr;
    m->set_value_calls++;
    if(hs_gpio_mock_fail(m, HS_GPIO_FAIL_SET_VALUE, gpio)) return false;
    m->levels[gpio] = level ? 1u : 0u;
    return true;
}

static inline bool hs_gpio_mock_set_direction(hs_common_virtio_gpio_t *dev, uint16_t gpio,
        uint8_t direction)
{
    hs_gpio_test_mock_t *m = (hs_gpio_test_mock_t *)dev->backend_copy.usr;
    m->set_direction_calls++;
    if(hs_gpio_mock_fail(m, HS_GPIO_FAIL_SET_DIR, gpio)) return false;
    m->directions[gpio] = direction;
    return true;
}

static inline bool hs_gpio_mock_set_irq_type(hs_common_virtio_gpio_t *dev, uint16_t gpio,
        uint8_t irq_type)
{
    hs_gpio_test_mock_t *m = (hs_gpio_test_mock_t *)dev->backend_copy.usr;
    m->set_irq_calls++;
    if(hs_gpio_mock_fail(m, HS_GPIO_FAIL_SET_IRQ, gpio)) return false;
    m->irq_types[gpio] = irq_type;
    return true;
}

static inline void hs_gpio_mock_reset(hs_common_virtio_gpio_t *dev)
{
    hs_gpio_test_mock_t *m = (hs_gpio_test_mock_t *)dev->backend_copy.usr;
    m->reset_calls++;
    memset(m->directions, 0, sizeof(m->directions));
    memset(m->irq_types, 0, sizeof(m->irq_types));
}

static inline hs_common_virtio_suspend_result_t hs_gpio_mock_suspend(hs_common_virtio_gpio_t *dev,
        bool suspend)
{
    hs_gpio_test_mock_t *m = (hs_gpio_test_mock_t *)dev->backend_copy.usr;
    (void)suspend;
    return m->suspend_result;
}

static inline void hs_gpio_mock_deinit(hs_common_virtio_gpio_t *dev)
{
    hs_gpio_test_mock_t *m = (hs_gpio_test_mock_t *)dev->backend_copy.usr;
    m->deinit_calls++;
}

static inline hs_common_virtio_error_t hs_gpio_setup(
        hs_common_virtio_gpio_t *dev, hs_vt_env_t *env,
        hs_gpio_test_mock_t *mock, hs_common_virtio_gpio_backend_t *backend,
        uint32_t version, uint16_t ngpio, const uint8_t *names,
        uint32_t names_size, bool irq)
{
    hs_vt_env_init(env);
    memset(mock, 0, sizeof(*mock));
    mock->fail_line = 0xffffu;
    mock->suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    hs_common_virtio_gpio_backend_init(backend);
    hs_common_virtio_gpio_backend_set_usr(backend, mock);
    hs_common_virtio_gpio_backend_set_config(backend, ngpio, names, names_size);
    hs_common_virtio_gpio_backend_set_irq_supported(backend, irq);
    hs_common_virtio_gpio_backend_set_io_callbacks(backend,
            hs_gpio_mock_get_value, hs_gpio_mock_set_value,
            hs_gpio_mock_set_direction);
    hs_common_virtio_gpio_backend_set_irq_callback(backend,
            hs_gpio_mock_set_irq_type);
    hs_common_virtio_gpio_backend_set_lifecycle(backend,
            hs_gpio_mock_reset, hs_gpio_mock_suspend, hs_gpio_mock_deinit);
    hs_common_virtio_gpio_runtime_t rt;
    hs_common_virtio_gpio_runtime_init(&rt);
    hs_common_virtio_guest_mem_t mem = hs_vt_mem_get(&env->mem);
    hs_common_virtio_lock_t lock = hs_vt_lock_get(&env->lock);
    hs_common_virtio_gpio_runtime_set_io(&rt, &mem, &lock,
            hs_virtio_test_irq_cb, &env->irq);
    hs_common_virtio_gpio_runtime_set_transport_version(&rt, version);
    return hs_common_virtio_gpio_init(dev, backend, &rt);
}

static inline void hs_gpio_make_req(hs_virtio_test_mem_t *m, uint16_t slot,
        uint16_t new_idx, uint16_t type, uint16_t gpio, uint32_t value,
        uint64_t out_addr, uint64_t in_addr, uint32_t in_len)
{
    uint8_t req[8];
    hs_common_virtio_encode_u16(req, type, false);
    hs_common_virtio_encode_u16(req + 2, gpio, false);
    hs_common_virtio_encode_u32(req + 4, value, false);
    hs_virtio_test_mem_store_bytes(m, out_addr, req, sizeof(req));
    hs_vt_split_desc(m, HS_VT_Q0_DESC, 0, out_addr, 8,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(m, HS_VT_Q0_DESC, 1, in_addr, in_len,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(m, 0, slot, 0, new_idx);
}

static inline void hs_gpio_make_irq_buf(hs_virtio_test_mem_t *m, uint32_t qidx,
        uint16_t slot, uint16_t new_idx, uint16_t gpio, uint64_t out_addr,
        uint64_t in_addr, uint32_t in_len)
{
    uint8_t buf[2];
    hs_common_virtio_encode_u16(buf, gpio, false);
    hs_virtio_test_mem_store_bytes(m, out_addr, buf, 2);
    uint64_t desc_base = qidx == 1 ? HS_VT_Q1_DESC : HS_VT_Q0_DESC;
    hs_vt_split_desc(m, desc_base, 0, out_addr, 2,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(m, desc_base, 1, in_addr, in_len,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(m, qidx, slot, 0, new_idx);
}

#endif // __HS_VIRTIO_GPIO_TEST_COMMON_H__
