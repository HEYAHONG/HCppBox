/***************************************************************
 * Name:      virtio_rtc.h
 * Purpose:   声明virtio-rtc设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_RTC_H__
#define __HS_COMMON_VIRTIO_DEVICE_RTC_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_RTC_REQUESTQ_SIZE_MAX
#define HS_COMMON_VIRTIO_RTC_REQUESTQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_RTC_ALARMQ_SIZE_MAX
#define HS_COMMON_VIRTIO_RTC_ALARMQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_RTC_MAX_CLOCKS
#define HS_COMMON_VIRTIO_RTC_MAX_CLOCKS 16u
#endif

#define HS_COMMON_VIRTIO_RTC_F_ALARM 0u
#define HS_COMMON_VIRTIO_RTC_CLOCK_UTC 0u
#define HS_COMMON_VIRTIO_RTC_CLOCK_TAI 1u
#define HS_COMMON_VIRTIO_RTC_CLOCK_MONOTONIC 2u
#define HS_COMMON_VIRTIO_RTC_CLOCK_UTC_SMEARED 3u
#define HS_COMMON_VIRTIO_RTC_CLOCK_UTC_MAYBE_SMEARED 4u

#define HS_COMMON_VIRTIO_RTC_S_OK 0u
#define HS_COMMON_VIRTIO_RTC_S_EOPNOTSUPP 2u
#define HS_COMMON_VIRTIO_RTC_S_ENODEV 3u
#define HS_COMMON_VIRTIO_RTC_S_EINVAL 4u
#define HS_COMMON_VIRTIO_RTC_S_EIO 5u

typedef struct hs_common_virtio_rtc_clock_info
{
    uint8_t type;
    uint8_t leap_second_smearing;
    uint8_t alarm_capable;
    uint8_t reserved;
    uint32_t cross_counter_mask;
} hs_common_virtio_rtc_clock_info_t;

typedef enum
{
    HS_COMMON_VIRTIO_RTC_BACKEND_OK = 0,
    HS_COMMON_VIRTIO_RTC_BACKEND_EOPNOTSUPP = 1,
    HS_COMMON_VIRTIO_RTC_BACKEND_ENODEV = 2,
    HS_COMMON_VIRTIO_RTC_BACKEND_EINVAL = 3,
    HS_COMMON_VIRTIO_RTC_BACKEND_EIO = 4,
    HS_COMMON_VIRTIO_RTC_BACKEND_PENDING = 5
} hs_common_virtio_rtc_backend_result_t;

typedef struct hs_common_virtio_rtc_t hs_common_virtio_rtc_t;

typedef struct hs_common_virtio_rtc_backend
{
    void *usr;
    uint16_t num_clocks;
    const hs_common_virtio_rtc_clock_info_t *clocks;
    hs_common_virtio_rtc_backend_result_t (*read_clock_snapshot)(
            hs_common_virtio_rtc_t *dev, uint16_t clock_id, uint64_t *reading_ns);
    hs_common_virtio_rtc_backend_result_t (*read_clock)(
            hs_common_virtio_rtc_t *dev, uint64_t token, void *ctx, uint16_t clock_id,
            uint64_t *reading_ns);
    hs_common_virtio_rtc_backend_result_t (*read_cross)(
            hs_common_virtio_rtc_t *dev, uint64_t token, void *ctx, uint16_t clock_id,
            uint8_t hw_counter, uint64_t *reading_ns, uint64_t *counter_cycles);
    hs_common_virtio_rtc_backend_result_t (*cross_cap)(
            hs_common_virtio_rtc_t *dev, uint16_t clock_id, uint8_t hw_counter,
            uint8_t *supported);
    void (*cancel)(hs_common_virtio_rtc_t *dev, uint64_t token, void *ctx);
    hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_rtc_t *dev, bool suspend);
    void (*deinit)(hs_common_virtio_rtc_t *dev);
} hs_common_virtio_rtc_backend_t;

typedef struct hs_common_virtio_rtc_req_ctx
{
    hs_common_virtio_chain_t chain;
    uint32_t fifo_seq;
    uint64_t token;
    uint32_t generation;
    uint16_t msg_type;
    uint16_t clock_id;
    uint8_t hw_counter;
    uint8_t reserved0;
    uint32_t state;
    uint8_t result_status;
    uint32_t has_write : 1;
    uint32_t used_len_is_header_only : 1;
    uint32_t done : 1;
    uint32_t async_pending : 1;
    uint32_t reserved_bits : 28;
    uint64_t reading_ns;
    uint64_t counter_cycles;
    uint32_t response_size;
} hs_common_virtio_rtc_req_ctx_t;

typedef struct hs_common_virtio_rtc_clock_state
{
    uint64_t alarm_time;
    uint64_t last_notified_time;
    uint64_t last_mono_reading;
    uint64_t last_sampling;
    uint64_t counter_last[17];
    uint32_t counter_valid;
    uint32_t alarm_enabled : 1;
    uint32_t alarm_armed_above : 1;
    uint32_t alarm_event_pending : 1;
    uint32_t last_notified_valid : 1;
    uint32_t last_monotonic_valid : 1;
    uint32_t last_sampling_valid : 1;
    uint32_t reserved : 26;
} hs_common_virtio_rtc_clock_state_t;

struct hs_common_virtio_rtc_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_rtc_backend_t *backend;
    hs_common_virtio_rtc_backend_t backend_copy;
    hs_common_virtio_rtc_req_ctx_t req_ctx[HS_COMMON_VIRTIO_RTC_REQUESTQ_SIZE_MAX];
    hs_common_virtio_rtc_clock_state_t clock_state[HS_COMMON_VIRTIO_RTC_MAX_CLOCKS];
    uint64_t next_token;
    uint32_t priv_generation;
    uint32_t request_work_pending : 1;
    uint32_t alarm_work_pending : 1;
    uint32_t reserved_flags : 30;
};

typedef struct hs_common_virtio_rtc_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_rtc_runtime_t;

size_t hs_common_virtio_rtc_get_size(void);
hs_common_virtio_error_t hs_common_virtio_rtc_init(
        hs_common_virtio_rtc_t *dev,
        const hs_common_virtio_rtc_backend_t *backend,
        const hs_common_virtio_rtc_runtime_t *runtime);
void hs_common_virtio_rtc_deinit(hs_common_virtio_rtc_t *dev);
hs_common_virtio_error_t hs_common_virtio_rtc_loop(hs_common_virtio_rtc_t *dev);
void hs_common_virtio_rtc_complete_read_locked(hs_common_virtio_rtc_t *dev,
        void *ctx, uint64_t token, uint64_t reading_ns);
void hs_common_virtio_rtc_complete_read(hs_common_virtio_rtc_t *dev,
        void *ctx, uint64_t token, uint64_t reading_ns);
void hs_common_virtio_rtc_complete_read_cross_locked(hs_common_virtio_rtc_t *dev,
        void *ctx, uint64_t token, uint64_t reading_ns, uint64_t counter_cycles);
void hs_common_virtio_rtc_complete_read_cross(hs_common_virtio_rtc_t *dev,
        void *ctx, uint64_t token, uint64_t reading_ns, uint64_t counter_cycles);
void hs_common_virtio_rtc_complete_error_locked(hs_common_virtio_rtc_t *dev,
        void *ctx, uint64_t token, uint8_t status);
void hs_common_virtio_rtc_complete_error(hs_common_virtio_rtc_t *dev,
        void *ctx, uint64_t token, uint8_t status);
void hs_common_virtio_rtc_notify_alarm_locked(hs_common_virtio_rtc_t *dev,
        uint16_t clock_id);
void hs_common_virtio_rtc_notify_alarm(hs_common_virtio_rtc_t *dev,
        uint16_t clock_id);

void hs_common_virtio_rtc_runtime_init(hs_common_virtio_rtc_runtime_t *runtime);
void hs_common_virtio_rtc_runtime_set_io(hs_common_virtio_rtc_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_rtc_runtime_get_io(const hs_common_virtio_rtc_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
void hs_common_virtio_rtc_runtime_set_transport_version(hs_common_virtio_rtc_runtime_t *runtime,
        uint32_t transport_version);
uint32_t hs_common_virtio_rtc_runtime_get_transport_version(const hs_common_virtio_rtc_runtime_t *runtime);

void hs_common_virtio_rtc_clock_info_init(
        hs_common_virtio_rtc_clock_info_t *clock_info);
void hs_common_virtio_rtc_clock_info_set_type(
        hs_common_virtio_rtc_clock_info_t *clock_info, uint8_t type,
        uint8_t leap_second_smearing);
void hs_common_virtio_rtc_clock_info_get_type(
        const hs_common_virtio_rtc_clock_info_t *clock_info, uint8_t *type,
        uint8_t *leap_second_smearing);
void hs_common_virtio_rtc_clock_info_set_alarm_capable(
        hs_common_virtio_rtc_clock_info_t *clock_info, bool alarm_capable);
bool hs_common_virtio_rtc_clock_info_get_alarm_capable(
        const hs_common_virtio_rtc_clock_info_t *clock_info);
void hs_common_virtio_rtc_clock_info_set_cross_counter_mask(
        hs_common_virtio_rtc_clock_info_t *clock_info, uint32_t mask);
uint32_t hs_common_virtio_rtc_clock_info_get_cross_counter_mask(
        const hs_common_virtio_rtc_clock_info_t *clock_info);

void hs_common_virtio_rtc_backend_init(hs_common_virtio_rtc_backend_t *backend);
void hs_common_virtio_rtc_backend_set_usr(hs_common_virtio_rtc_backend_t *backend,
        void *usr);
void *hs_common_virtio_rtc_backend_get_usr(const hs_common_virtio_rtc_backend_t *backend);
void hs_common_virtio_rtc_backend_set_clocks(hs_common_virtio_rtc_backend_t *backend,
        const hs_common_virtio_rtc_clock_info_t *clocks, uint16_t num_clocks);
void hs_common_virtio_rtc_backend_get_clocks(
        const hs_common_virtio_rtc_backend_t *backend,
        const hs_common_virtio_rtc_clock_info_t **clocks, uint16_t *num_clocks);
void hs_common_virtio_rtc_backend_set_clock_callbacks(
        hs_common_virtio_rtc_backend_t *backend,
        hs_common_virtio_rtc_backend_result_t (*read_clock_snapshot)(
                hs_common_virtio_rtc_t *dev, uint16_t clock_id,
                uint64_t *reading_ns),
        hs_common_virtio_rtc_backend_result_t (*read_clock)(hs_common_virtio_rtc_t *dev,
                uint64_t token, void *ctx, uint16_t clock_id, uint64_t *reading_ns),
        hs_common_virtio_rtc_backend_result_t (*read_cross)(hs_common_virtio_rtc_t *dev,
                uint64_t token, void *ctx, uint16_t clock_id, uint8_t hw_counter,
                uint64_t *reading_ns, uint64_t *counter_cycles),
        hs_common_virtio_rtc_backend_result_t (*cross_cap)(hs_common_virtio_rtc_t *dev,
                uint16_t clock_id, uint8_t hw_counter, uint8_t *supported));
void hs_common_virtio_rtc_backend_get_clock_callbacks(
        const hs_common_virtio_rtc_backend_t *backend,
        hs_common_virtio_rtc_backend_result_t (**read_clock_snapshot)(
                hs_common_virtio_rtc_t *dev, uint16_t clock_id,
                uint64_t *reading_ns),
        hs_common_virtio_rtc_backend_result_t (**read_clock)(hs_common_virtio_rtc_t *dev,
                uint64_t token, void *ctx, uint16_t clock_id, uint64_t *reading_ns),
        hs_common_virtio_rtc_backend_result_t (**read_cross)(hs_common_virtio_rtc_t *dev,
                uint64_t token, void *ctx, uint16_t clock_id, uint8_t hw_counter,
                uint64_t *reading_ns, uint64_t *counter_cycles),
        hs_common_virtio_rtc_backend_result_t (**cross_cap)(hs_common_virtio_rtc_t *dev,
                uint16_t clock_id, uint8_t hw_counter, uint8_t *supported));
void hs_common_virtio_rtc_backend_set_lifecycle(
        hs_common_virtio_rtc_backend_t *backend,
        void (*cancel)(hs_common_virtio_rtc_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_rtc_t *dev,
                bool suspend),
        void (*deinit)(hs_common_virtio_rtc_t *dev));
void hs_common_virtio_rtc_backend_get_lifecycle(
        const hs_common_virtio_rtc_backend_t *backend,
        void (**cancel)(hs_common_virtio_rtc_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_rtc_t *dev,
                bool suspend),
        void (**deinit)(hs_common_virtio_rtc_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_RTC_H__
