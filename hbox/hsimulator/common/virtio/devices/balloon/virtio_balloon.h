/***************************************************************
 * Name:      virtio_balloon.h
 * Purpose:   声明virtio-balloon设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_BALLOON_H__
#define __HS_COMMON_VIRTIO_DEVICE_BALLOON_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_BALLOON_INFLATEQ_SIZE_MAX
#define HS_COMMON_VIRTIO_BALLOON_INFLATEQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_BALLOON_DEFLATEQ_SIZE_MAX
#define HS_COMMON_VIRTIO_BALLOON_DEFLATEQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_BALLOON_STATSQ_SIZE_MAX
#define HS_COMMON_VIRTIO_BALLOON_STATSQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_BALLOON_FREE_PAGE_VQ_SIZE_MAX
#define HS_COMMON_VIRTIO_BALLOON_FREE_PAGE_VQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_BALLOON_REPORTING_VQ_SIZE_MAX
#define HS_COMMON_VIRTIO_BALLOON_REPORTING_VQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_BALLOON_ID_HISTORY
#define HS_COMMON_VIRTIO_BALLOON_ID_HISTORY 8u
#endif

#define HS_COMMON_VIRTIO_BALLOON_F_MUST_TELL_HOST 0u
#define HS_COMMON_VIRTIO_BALLOON_F_STATS_VQ 1u
#define HS_COMMON_VIRTIO_BALLOON_F_DEFLATE_ON_OOM 2u
#define HS_COMMON_VIRTIO_BALLOON_F_FREE_PAGE_HINT 3u
#define HS_COMMON_VIRTIO_BALLOON_F_PAGE_POISON 4u
#define HS_COMMON_VIRTIO_BALLOON_F_PAGE_REPORTING 5u

#define HS_COMMON_VIRTIO_BALLOON_PFN_SHIFT 12u
#define HS_COMMON_VIRTIO_BALLOON_CMD_ID_STOP 0u
#define HS_COMMON_VIRTIO_BALLOON_CMD_ID_DONE 1u

#define HS_COMMON_VIRTIO_BALLOON_HINT_STATE_STOPPED 0u
#define HS_COMMON_VIRTIO_BALLOON_HINT_STATE_REQUESTED 1u
#define HS_COMMON_VIRTIO_BALLOON_HINT_STATE_ACTIVE 2u
#define HS_COMMON_VIRTIO_BALLOON_PENDING_OP_NONE 0u
#define HS_COMMON_VIRTIO_BALLOON_PENDING_OP_BEGIN 1u
#define HS_COMMON_VIRTIO_BALLOON_PENDING_OP_STOP 2u
#define HS_COMMON_VIRTIO_BALLOON_PENDING_OP_DONE 3u

typedef enum
{
    HS_COMMON_VIRTIO_BALLOON_BACKEND_OK = 0,
    HS_COMMON_VIRTIO_BALLOON_BACKEND_ERROR = 1,
    HS_COMMON_VIRTIO_BALLOON_BACKEND_PENDING = 2
} hs_common_virtio_balloon_backend_result_t;

typedef struct hs_common_virtio_balloon_t hs_common_virtio_balloon_t;
typedef struct hs_common_virtio_balloon_page_ctx hs_common_virtio_balloon_page_ctx_t;

typedef struct hs_common_virtio_balloon_pages
{
    hs_common_virtio_balloon_page_ctx_t *ctx;
    uint16_t count;
    bool (*get)(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
                uint32_t generation, uint16_t index, uint64_t *gpa, size_t *len);
    bool (*write)(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
                  uint32_t generation, uint16_t index, size_t off,
                  const uint8_t *data, size_t len);
} hs_common_virtio_balloon_pages_t;

typedef struct hs_common_virtio_balloon_backend
{
    void *usr;
    uint32_t feature_capabilities;
    uint32_t require_must_tell_host : 1;
    uint32_t reporting_requires_poison : 1;
    uint32_t reserved_flags : 30;
    bool (*inflate_pfn)(hs_common_virtio_balloon_t *dev, uint32_t pfn);
    bool (*deflate_pfn)(hs_common_virtio_balloon_t *dev, uint32_t pfn);
    void (*stats_begin)(hs_common_virtio_balloon_t *dev);
    void (*stats_tag)(hs_common_virtio_balloon_t *dev, uint16_t tag, uint64_t val);
    void (*stats_commit)(hs_common_virtio_balloon_t *dev);
    bool (*stats_poll)(hs_common_virtio_balloon_t *dev);
    void (*stats_reset)(hs_common_virtio_balloon_t *dev);
    hs_common_virtio_balloon_backend_result_t (*hint_pages)(
            hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
            uint32_t cmd_id, const hs_common_virtio_balloon_pages_t *pages);
    hs_common_virtio_balloon_backend_result_t (*report_pages)(
            hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
            const hs_common_virtio_balloon_pages_t *pages,
            bool poison_negotiated, uint32_t poison_val);
    void (*cancel)(hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx);
    void (*actual_changed)(hs_common_virtio_balloon_t *dev, uint32_t actual);
    void (*poison_val_changed)(hs_common_virtio_balloon_t *dev, uint32_t poison_val);
    hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_balloon_t *dev,
            bool suspend);
    void (*reset)(hs_common_virtio_balloon_t *dev);
    void (*deinit)(hs_common_virtio_balloon_t *dev);
} hs_common_virtio_balloon_backend_t;

void hs_common_virtio_balloon_backend_set_feature_capabilities(
        hs_common_virtio_balloon_backend_t *backend, uint32_t capabilities);
uint32_t hs_common_virtio_balloon_backend_get_feature_capabilities(
        const hs_common_virtio_balloon_backend_t *backend);

typedef struct hs_common_virtio_balloon_chain_slot
{
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t generation;
    uint32_t state;
    uint32_t done : 1;
    uint32_t ok : 1;
    uint32_t reserved_bits : 30;
} hs_common_virtio_balloon_chain_slot_t;

struct hs_common_virtio_balloon_page_ctx
{
    hs_common_virtio_balloon_t *owner;
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t generation;
    uint16_t count;
    uint16_t reserved;
    uint32_t phase;
    uint32_t active : 1;
    uint32_t done : 1;
    uint32_t ok : 1;
    uint32_t poison_negotiated : 1;
    uint32_t reserved_bits : 28;
    uint32_t poison_val;
};

struct hs_common_virtio_balloon_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_balloon_backend_t *backend;
    hs_common_virtio_balloon_backend_t backend_copy;
    hs_common_virtio_balloon_chain_slot_t inflate_fifo[HS_COMMON_VIRTIO_BALLOON_INFLATEQ_SIZE_MAX];
    hs_common_virtio_balloon_chain_slot_t deflate_fifo[HS_COMMON_VIRTIO_BALLOON_DEFLATEQ_SIZE_MAX];
    hs_common_virtio_balloon_chain_slot_t stats_fifo[HS_COMMON_VIRTIO_BALLOON_STATSQ_SIZE_MAX];
    hs_common_virtio_balloon_chain_slot_t free_page_fifo[HS_COMMON_VIRTIO_BALLOON_FREE_PAGE_VQ_SIZE_MAX];
    hs_common_virtio_balloon_chain_slot_t reporting_fifo[HS_COMMON_VIRTIO_BALLOON_REPORTING_VQ_SIZE_MAX];
    uint32_t inflate_head, inflate_tail, inflate_count;
    uint32_t deflate_head, deflate_tail, deflate_count;
    uint32_t stats_head, stats_tail, stats_count;
    uint32_t free_page_head, free_page_tail, free_page_count;
    uint32_t reporting_head, reporting_tail, reporting_count;
    hs_common_virtio_balloon_chain_slot_t stats_retained;
    hs_common_virtio_balloon_page_ctx_t hint_ctx;
    hs_common_virtio_balloon_page_ctx_t report_ctx;
    uint32_t num_pages, actual, poison_val, free_page_hint_cmd_id;
    uint8_t actual_shadow[4], poison_shadow[4];
    uint64_t next_token;
    uint32_t priv_generation;
    uint8_t hint_state;
    uint8_t pending_hint_op;
    uint32_t banned_id[HS_COMMON_VIRTIO_BALLOON_ID_HISTORY];
    uint32_t banned_valid_bits;
    uint32_t stats_first_done : 1;
    uint32_t stats_requested : 1;
    uint32_t stop_seen : 1;
    uint32_t hint_done_active : 1;
    uint32_t pending_num_pages_valid : 1;
    uint32_t pending_hint_op_valid : 1;
    uint32_t stats_retained_valid : 1;
    uint32_t reserved_bits : 25;
    uint32_t pending_num_pages;
    uint32_t pending_hint_cmd;
};

typedef struct hs_common_virtio_balloon_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_balloon_runtime_t;

size_t hs_common_virtio_balloon_get_size(void);
hs_common_virtio_error_t hs_common_virtio_balloon_init(
        hs_common_virtio_balloon_t *dev,
        const hs_common_virtio_balloon_backend_t *backend,
        const hs_common_virtio_balloon_runtime_t *runtime);
void hs_common_virtio_balloon_deinit(hs_common_virtio_balloon_t *dev);
hs_common_virtio_error_t hs_common_virtio_balloon_loop(hs_common_virtio_balloon_t *dev);
void hs_common_virtio_balloon_report_complete_locked(hs_common_virtio_balloon_t *dev,
        void *ctx, uint64_t token, bool ok);
void hs_common_virtio_balloon_report_complete(hs_common_virtio_balloon_t *dev,
        void *ctx, uint64_t token, bool ok);
hs_common_virtio_error_t hs_common_virtio_balloon_set_num_pages_locked(
        hs_common_virtio_balloon_t *dev, uint32_t num_pages);
hs_common_virtio_error_t hs_common_virtio_balloon_set_num_pages(
        hs_common_virtio_balloon_t *dev, uint32_t num_pages);
hs_common_virtio_error_t hs_common_virtio_balloon_hint_begin_locked(
        hs_common_virtio_balloon_t *dev, uint32_t cmd_id);
hs_common_virtio_error_t hs_common_virtio_balloon_hint_begin(
        hs_common_virtio_balloon_t *dev, uint32_t cmd_id);
hs_common_virtio_error_t hs_common_virtio_balloon_hint_stop_locked(
        hs_common_virtio_balloon_t *dev);
hs_common_virtio_error_t hs_common_virtio_balloon_hint_stop(
        hs_common_virtio_balloon_t *dev);
hs_common_virtio_error_t hs_common_virtio_balloon_hint_done_locked(
        hs_common_virtio_balloon_t *dev);
hs_common_virtio_error_t hs_common_virtio_balloon_hint_done(
        hs_common_virtio_balloon_t *dev);
void hs_common_virtio_balloon_request_stats_locked(hs_common_virtio_balloon_t *dev);
void hs_common_virtio_balloon_request_stats(hs_common_virtio_balloon_t *dev);
uint32_t hs_common_virtio_balloon_get_num_pages_locked(
        const hs_common_virtio_balloon_t *dev);
uint32_t hs_common_virtio_balloon_get_num_pages(
        const hs_common_virtio_balloon_t *dev);
uint32_t hs_common_virtio_balloon_get_actual_locked(
        const hs_common_virtio_balloon_t *dev);
uint32_t hs_common_virtio_balloon_get_actual(
        const hs_common_virtio_balloon_t *dev);
uint32_t hs_common_virtio_balloon_get_poison_val_locked(
        const hs_common_virtio_balloon_t *dev);
uint32_t hs_common_virtio_balloon_get_poison_val(
        const hs_common_virtio_balloon_t *dev);
uint32_t hs_common_virtio_balloon_get_hint_cmd_id_locked(
        const hs_common_virtio_balloon_t *dev);
uint32_t hs_common_virtio_balloon_get_hint_cmd_id(
        const hs_common_virtio_balloon_t *dev);

void hs_common_virtio_balloon_runtime_init(hs_common_virtio_balloon_runtime_t *runtime);
void hs_common_virtio_balloon_runtime_set_io(hs_common_virtio_balloon_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_balloon_runtime_get_io(const hs_common_virtio_balloon_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
void hs_common_virtio_balloon_runtime_set_transport_version(hs_common_virtio_balloon_runtime_t *runtime,
        uint32_t transport_version);
uint32_t hs_common_virtio_balloon_runtime_get_transport_version(const hs_common_virtio_balloon_runtime_t *runtime);

void hs_common_virtio_balloon_pages_init(hs_common_virtio_balloon_pages_t *pages);
void hs_common_virtio_balloon_pages_set_accessor(hs_common_virtio_balloon_pages_t *pages,
        hs_common_virtio_balloon_page_ctx_t *ctx, uint16_t count,
        bool (*get)(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
                uint32_t generation, uint16_t index, uint64_t *gpa, size_t *len),
        bool (*write)(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
                uint32_t generation, uint16_t index, size_t off,
                const uint8_t *data, size_t len));
void hs_common_virtio_balloon_pages_get_accessor(
        const hs_common_virtio_balloon_pages_t *pages,
        hs_common_virtio_balloon_page_ctx_t **ctx, uint16_t *count,
        bool (**get)(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
                uint32_t generation, uint16_t index, uint64_t *gpa, size_t *len),
        bool (**write)(hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token,
                uint32_t generation, uint16_t index, size_t off,
                const uint8_t *data, size_t len));

void hs_common_virtio_balloon_backend_init(hs_common_virtio_balloon_backend_t *backend);
void hs_common_virtio_balloon_backend_set_usr(hs_common_virtio_balloon_backend_t *backend,
        void *usr);
void *hs_common_virtio_balloon_backend_get_usr(
        const hs_common_virtio_balloon_backend_t *backend);
void hs_common_virtio_balloon_backend_set_policy(
        hs_common_virtio_balloon_backend_t *backend, uint32_t capabilities,
        bool require_must_tell_host, bool reporting_requires_poison);
void hs_common_virtio_balloon_backend_get_policy(
        const hs_common_virtio_balloon_backend_t *backend, uint32_t *capabilities,
        bool *require_must_tell_host, bool *reporting_requires_poison);
void hs_common_virtio_balloon_backend_set_page_callbacks(
        hs_common_virtio_balloon_backend_t *backend,
        bool (*inflate_pfn)(hs_common_virtio_balloon_t *dev, uint32_t pfn),
        bool (*deflate_pfn)(hs_common_virtio_balloon_t *dev, uint32_t pfn));
void hs_common_virtio_balloon_backend_get_page_callbacks(
        const hs_common_virtio_balloon_backend_t *backend,
        bool (**inflate_pfn)(hs_common_virtio_balloon_t *dev, uint32_t pfn),
        bool (**deflate_pfn)(hs_common_virtio_balloon_t *dev, uint32_t pfn));
void hs_common_virtio_balloon_backend_set_stats_callbacks(
        hs_common_virtio_balloon_backend_t *backend,
        void (*stats_begin)(hs_common_virtio_balloon_t *dev),
        void (*stats_tag)(hs_common_virtio_balloon_t *dev, uint16_t tag, uint64_t val),
        void (*stats_commit)(hs_common_virtio_balloon_t *dev),
        bool (*stats_poll)(hs_common_virtio_balloon_t *dev),
        void (*stats_reset)(hs_common_virtio_balloon_t *dev));
void hs_common_virtio_balloon_backend_get_stats_callbacks(
        const hs_common_virtio_balloon_backend_t *backend,
        void (**stats_begin)(hs_common_virtio_balloon_t *dev),
        void (**stats_tag)(hs_common_virtio_balloon_t *dev, uint16_t tag, uint64_t val),
        void (**stats_commit)(hs_common_virtio_balloon_t *dev),
        bool (**stats_poll)(hs_common_virtio_balloon_t *dev),
        void (**stats_reset)(hs_common_virtio_balloon_t *dev));
void hs_common_virtio_balloon_backend_set_request_callbacks(
        hs_common_virtio_balloon_backend_t *backend,
        hs_common_virtio_balloon_backend_result_t (*hint_pages)(
                hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
                uint32_t cmd_id, const hs_common_virtio_balloon_pages_t *pages),
        hs_common_virtio_balloon_backend_result_t (*report_pages)(
                hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
                const hs_common_virtio_balloon_pages_t *pages,
                bool poison_negotiated, uint32_t poison_val),
        void (*cancel)(hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx));
void hs_common_virtio_balloon_backend_get_request_callbacks(
        const hs_common_virtio_balloon_backend_t *backend,
        hs_common_virtio_balloon_backend_result_t (**hint_pages)(
                hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
                uint32_t cmd_id, const hs_common_virtio_balloon_pages_t *pages),
        hs_common_virtio_balloon_backend_result_t (**report_pages)(
                hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
                const hs_common_virtio_balloon_pages_t *pages,
                bool poison_negotiated, uint32_t poison_val),
        void (**cancel)(hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx));
void hs_common_virtio_balloon_backend_set_config_callbacks(
        hs_common_virtio_balloon_backend_t *backend,
        void (*actual_changed)(hs_common_virtio_balloon_t *dev, uint32_t actual),
        void (*poison_val_changed)(hs_common_virtio_balloon_t *dev,
                uint32_t poison_val));
void hs_common_virtio_balloon_backend_get_config_callbacks(
        const hs_common_virtio_balloon_backend_t *backend,
        void (**actual_changed)(hs_common_virtio_balloon_t *dev, uint32_t actual),
        void (**poison_val_changed)(hs_common_virtio_balloon_t *dev,
                uint32_t poison_val));
void hs_common_virtio_balloon_backend_set_lifecycle(
        hs_common_virtio_balloon_backend_t *backend,
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_balloon_t *dev,
                bool suspend),
        void (*reset)(hs_common_virtio_balloon_t *dev),
        void (*deinit)(hs_common_virtio_balloon_t *dev));
void hs_common_virtio_balloon_backend_get_lifecycle(
        const hs_common_virtio_balloon_backend_t *backend,
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_balloon_t *dev,
                bool suspend),
        void (**reset)(hs_common_virtio_balloon_t *dev),
        void (**deinit)(hs_common_virtio_balloon_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_BALLOON_H__
