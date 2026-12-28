#ifndef __HS_VIRTIO_RTC_TEST_COMMON_H__
#define __HS_VIRTIO_RTC_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

#define HS_RTC_TEST_MAX_CLOCKS 4u

typedef struct hs_rtc_test_mock
{
    uint16_t num_clocks;
    hs_common_virtio_rtc_clock_info_t clocks[HS_RTC_TEST_MAX_CLOCKS];
    uint64_t snapshot_val[HS_RTC_TEST_MAX_CLOCKS];
    uint32_t snapshot_fail[HS_RTC_TEST_MAX_CLOCKS];
    uint64_t read_val[HS_RTC_TEST_MAX_CLOCKS];
    uint32_t read_mode[HS_RTC_TEST_MAX_CLOCKS];
    uint64_t cross_reading[HS_RTC_TEST_MAX_CLOCKS];
    uint64_t cross_counter[HS_RTC_TEST_MAX_CLOCKS];
    uint32_t cross_mode[HS_RTC_TEST_MAX_CLOCKS];
    uint32_t cross_cap_mode;
    uint32_t read_calls;
    uint32_t cross_calls;
    uint32_t snapshot_calls;
    uint32_t cancel_calls;
    uint32_t deinit_calls;
    uint32_t cross_cap_calls;
    uint64_t last_token;
    void *last_ctx;
    uint16_t last_clock;
    uint8_t last_hw_counter;
    hs_common_virtio_suspend_result_t suspend_result;
} hs_rtc_test_mock_t;

enum
{
    HS_RTC_MOCK_OK = 0,
    HS_RTC_MOCK_EOPNOTSUPP = 1,
    HS_RTC_MOCK_ENODEV = 2,
    HS_RTC_MOCK_EINVAL = 3,
    HS_RTC_MOCK_EIO = 4,
    HS_RTC_MOCK_PENDING = 5,
};

static inline hs_common_virtio_rtc_backend_result_t hs_rtc_mock_map(uint32_t mode)
{
    switch(mode)
    {
    case HS_RTC_MOCK_EOPNOTSUPP: return HS_COMMON_VIRTIO_RTC_BACKEND_EOPNOTSUPP;
    case HS_RTC_MOCK_ENODEV: return HS_COMMON_VIRTIO_RTC_BACKEND_ENODEV;
    case HS_RTC_MOCK_EINVAL: return HS_COMMON_VIRTIO_RTC_BACKEND_EINVAL;
    case HS_RTC_MOCK_EIO: return HS_COMMON_VIRTIO_RTC_BACKEND_EIO;
    case HS_RTC_MOCK_PENDING: return HS_COMMON_VIRTIO_RTC_BACKEND_PENDING;
    default: return HS_COMMON_VIRTIO_RTC_BACKEND_OK;
    }
}

static inline hs_common_virtio_rtc_backend_result_t hs_rtc_mock_snapshot(
        hs_common_virtio_rtc_t *dev, uint16_t clock_id, uint64_t *reading_ns)
{
    hs_rtc_test_mock_t *m = (hs_rtc_test_mock_t *)dev->backend_copy.usr;
    m->snapshot_calls++;
    if(clock_id >= m->num_clocks)
    {
        return HS_COMMON_VIRTIO_RTC_BACKEND_ENODEV;
    }
    if(m->snapshot_fail[clock_id])
    {
        return HS_COMMON_VIRTIO_RTC_BACKEND_EIO;
    }
    if(reading_ns != NULL) *reading_ns = m->snapshot_val[clock_id];
    return HS_COMMON_VIRTIO_RTC_BACKEND_OK;
}

static inline hs_common_virtio_rtc_backend_result_t hs_rtc_mock_read(
        hs_common_virtio_rtc_t *dev, uint64_t token, void *ctx, uint16_t clock_id, uint64_t *reading_ns)
{
    hs_rtc_test_mock_t *m = (hs_rtc_test_mock_t *)dev->backend_copy.usr;
    m->read_calls++;
    m->last_token = token;
    m->last_ctx = ctx;
    m->last_clock = clock_id;
    if(clock_id >= m->num_clocks)
    {
        return HS_COMMON_VIRTIO_RTC_BACKEND_ENODEV;
    }
    if(m->read_mode[clock_id] != HS_RTC_MOCK_OK)
    {
        return hs_rtc_mock_map(m->read_mode[clock_id]);
    }
    if(reading_ns != NULL) *reading_ns = m->read_val[clock_id];
    return HS_COMMON_VIRTIO_RTC_BACKEND_OK;
}

static inline hs_common_virtio_rtc_backend_result_t hs_rtc_mock_read_cross(
        hs_common_virtio_rtc_t *dev, uint64_t token, void *ctx, uint16_t clock_id, uint8_t hw_counter,
        uint64_t *reading_ns, uint64_t *counter_cycles)
{
    hs_rtc_test_mock_t *m = (hs_rtc_test_mock_t *)dev->backend_copy.usr;
    m->cross_calls++;
    m->last_token = token;
    m->last_ctx = ctx;
    m->last_clock = clock_id;
    m->last_hw_counter = hw_counter;
    if(clock_id >= m->num_clocks)
    {
        return HS_COMMON_VIRTIO_RTC_BACKEND_ENODEV;
    }
    if(m->cross_mode[clock_id] != HS_RTC_MOCK_OK)
    {
        return hs_rtc_mock_map(m->cross_mode[clock_id]);
    }
    if(reading_ns != NULL) *reading_ns = m->cross_reading[clock_id];
    if(counter_cycles != NULL) *counter_cycles = m->cross_counter[clock_id];
    return HS_COMMON_VIRTIO_RTC_BACKEND_OK;
}

static inline hs_common_virtio_rtc_backend_result_t hs_rtc_mock_cross_cap(
        hs_common_virtio_rtc_t *dev, uint16_t clock_id, uint8_t hw_counter, uint8_t *supported)
{
    hs_rtc_test_mock_t *m = (hs_rtc_test_mock_t *)dev->backend_copy.usr;
    (void)clock_id;
    m->cross_cap_calls++;
    if(m->cross_cap_mode == 0)
    {
        uint32_t mask = clock_id < m->num_clocks ?
                m->clocks[clock_id].cross_counter_mask : 0;
        *supported = (hw_counter < 32u &&
                      ((mask & (1u << hw_counter)) != 0)) ? 1u : 0u;
        return HS_COMMON_VIRTIO_RTC_BACKEND_OK;
    }
    if(m->cross_cap_mode == 3)
    {
        return HS_COMMON_VIRTIO_RTC_BACKEND_EOPNOTSUPP;
    }
    *supported = (m->cross_cap_mode == 2) ? 1u : 0u;
    return HS_COMMON_VIRTIO_RTC_BACKEND_OK;
}

static inline void hs_rtc_mock_cancel(hs_common_virtio_rtc_t *dev, uint64_t token, void *ctx)
{
    hs_rtc_test_mock_t *m = (hs_rtc_test_mock_t *)dev->backend_copy.usr;
    m->cancel_calls++;
    (void)token;
    (void)ctx;
}

static inline void hs_rtc_mock_deinit(hs_common_virtio_rtc_t *dev)
{
    hs_rtc_test_mock_t *m = (hs_rtc_test_mock_t *)dev->backend_copy.usr;
    m->deinit_calls++;
}

static inline hs_common_virtio_suspend_result_t hs_rtc_mock_suspend(hs_common_virtio_rtc_t *dev,
        bool suspend)
{
    hs_rtc_test_mock_t *m = (hs_rtc_test_mock_t *)dev->backend_copy.usr;
    (void)suspend;
    return m->suspend_result;
}

static inline void hs_rtc_set_clock(hs_common_virtio_rtc_clock_info_t *c,
        uint8_t type, uint8_t smearing, uint8_t alarm, uint32_t mask)
{
    memset(c, 0, sizeof(*c));
    c->type = type;
    c->leap_second_smearing = smearing;
    c->alarm_capable = alarm;
    c->cross_counter_mask = mask;
}

static inline hs_common_virtio_error_t hs_rtc_setup(
        hs_common_virtio_rtc_t *dev, hs_vt_env_t *env,
        hs_rtc_test_mock_t *mock, hs_common_virtio_rtc_backend_t *backend,
        uint32_t version, const hs_common_virtio_rtc_clock_info_t *clocks,
        uint16_t num_clocks)
{
    hs_vt_env_init(env);
    memset(mock, 0, sizeof(*mock));
    mock->num_clocks = num_clocks;
    mock->suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    if(clocks != NULL && num_clocks > 0 && num_clocks <= HS_RTC_TEST_MAX_CLOCKS)
    {
        memcpy(mock->clocks, clocks,
                sizeof(hs_common_virtio_rtc_clock_info_t) * num_clocks);
    }
    for(uint16_t i = 0; i < HS_RTC_TEST_MAX_CLOCKS; i++)
    {
        mock->read_val[i] = 1000u + i;
        mock->cross_reading[i] = 2000u + i;
        mock->cross_counter[i] = 3000u + i;
    }
    hs_common_virtio_rtc_backend_init(backend);
    hs_common_virtio_rtc_backend_set_usr(backend, mock);
    hs_common_virtio_rtc_backend_set_clocks(backend,
            num_clocks > 0 ? mock->clocks : NULL, num_clocks);
    hs_common_virtio_rtc_backend_set_clock_callbacks(backend,
            hs_rtc_mock_snapshot, hs_rtc_mock_read, hs_rtc_mock_read_cross,
            hs_rtc_mock_cross_cap);
    hs_common_virtio_rtc_backend_set_lifecycle(backend,
            hs_rtc_mock_cancel, hs_rtc_mock_suspend, hs_rtc_mock_deinit);
    hs_common_virtio_rtc_runtime_t rt;
    hs_common_virtio_rtc_runtime_init(&rt);
    hs_common_virtio_guest_mem_t mem = hs_vt_mem_get(&env->mem);
    hs_common_virtio_lock_t lock = hs_vt_lock_get(&env->lock);
    hs_common_virtio_rtc_runtime_set_io(&rt, &mem, &lock,
            hs_virtio_test_irq_cb, &env->irq);
    hs_common_virtio_rtc_runtime_set_transport_version(&rt, version);
    return hs_common_virtio_rtc_init(dev, backend, &rt);
}

typedef struct hs_rtc_req_opt
{
    uint16_t msg_type;
    uint16_t clock_id;
    uint8_t hw_counter;
    uint8_t flags;
    uint64_t alarm_time;
    uint64_t out_addr;
    uint64_t in_addr;
    uint32_t out_len;
    uint32_t in_len;
} hs_rtc_req_opt_t;

static inline void hs_rtc_make_req(hs_virtio_test_mem_t *m, uint16_t slot,
        uint16_t new_idx, const hs_rtc_req_opt_t *opt)
{
    uint8_t out[32];
    memset(out, 0, sizeof(out));
    hs_common_virtio_encode_u16(out, opt->msg_type, false);
    if(opt->msg_type == 0x1004u)
    {
        hs_common_virtio_encode_u64(out + 8, opt->alarm_time, false);
        hs_common_virtio_encode_u16(out + 16, opt->clock_id, false);
        out[18] = opt->flags;
    }
    else if(opt->msg_type == 0x1005u)
    {
        hs_common_virtio_encode_u16(out + 8, opt->clock_id, false);
        out[10] = opt->flags;
    }
    else if(opt->msg_type == 0x0001u || opt->msg_type == 0x0002u ||
            opt->msg_type == 0x1001u || opt->msg_type == 0x1003u)
    {
        hs_common_virtio_encode_u16(out + 8, opt->clock_id, false);
        if(opt->msg_type == 0x0002u) out[10] = opt->hw_counter;
    }
    else if(opt->msg_type == 0x1002u)
    {
        hs_common_virtio_encode_u16(out + 8, opt->clock_id, false);
        out[10] = opt->hw_counter;
    }
    uint32_t out_len = opt->out_len;
    if(out_len > sizeof(out)) out_len = sizeof(out);
    if(out_len > 0) hs_virtio_test_mem_store_bytes(m, opt->out_addr, out, out_len);
    uint32_t in_len = opt->in_len;
    uint64_t desc_base = HS_VT_Q0_DESC;
    hs_vt_split_desc(m, desc_base, 0, opt->out_addr, out_len,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(m, desc_base, 1, opt->in_addr, in_len,
            HS_COMMON_VIRTIO_DESC_F_WRITE, 0);
    hs_vt_q_split_publish(m, 0, slot, 0, new_idx);
}

#endif // __HS_VIRTIO_RTC_TEST_COMMON_H__
