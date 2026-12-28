/***************************************************************
 * Name:      virtio_can.h
 * Purpose:   声明virtio-can设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_CAN_H__
#define __HS_COMMON_VIRTIO_DEVICE_CAN_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_CAN_TXQ_SIZE_MAX
#define HS_COMMON_VIRTIO_CAN_TXQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_CAN_RXQ_SIZE_MAX
#define HS_COMMON_VIRTIO_CAN_RXQ_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_CAN_CONTROLQ_SIZE_MAX
#define HS_COMMON_VIRTIO_CAN_CONTROLQ_SIZE_MAX 16u
#endif

#define HS_COMMON_VIRTIO_CAN_F_CAN_CLASSIC 0u
#define HS_COMMON_VIRTIO_CAN_F_CAN_FD 1u
#define HS_COMMON_VIRTIO_CAN_F_RTR_FRAMES 2u
#define HS_COMMON_VIRTIO_CAN_F_LATE_TX_ACK 3u

#define HS_COMMON_VIRTIO_CAN_S_CTRL_BUSOFF 0x0001u
#define HS_COMMON_VIRTIO_CAN_RESULT_OK 0u
#define HS_COMMON_VIRTIO_CAN_RESULT_NOT_OK 1u
#define HS_COMMON_VIRTIO_CAN_FLAGS_RTR 0x2000u
#define HS_COMMON_VIRTIO_CAN_FLAGS_FD 0x4000u
#define HS_COMMON_VIRTIO_CAN_FLAGS_EXTENDED 0x8000u
#define HS_COMMON_VIRTIO_CAN_MSG_TX 0x0001u
#define HS_COMMON_VIRTIO_CAN_MSG_RX 0x0101u
#define HS_COMMON_VIRTIO_CAN_CTRL_START 0x0201u
#define HS_COMMON_VIRTIO_CAN_CTRL_STOP 0x0202u

typedef enum
{
    HS_COMMON_VIRTIO_CAN_BACKEND_OK = 0,
    HS_COMMON_VIRTIO_CAN_BACKEND_NOT_OK = 1,
    HS_COMMON_VIRTIO_CAN_BACKEND_PENDING = 2
} hs_common_virtio_can_backend_result_t;

typedef struct hs_common_virtio_can_frame
{
    uint16_t length;
    uint8_t reserved_classic_dlc;
    uint8_t padding;
    uint16_t reserved_xl_priority;
    uint32_t flags;
    uint32_t can_id;
} hs_common_virtio_can_frame_t;

typedef struct hs_common_virtio_can_t hs_common_virtio_can_t;

typedef struct hs_common_virtio_can_backend
{
    void *usr;
    uint32_t supports_classic : 1;
    uint32_t supports_fd : 1;
    uint32_t supports_rtr_frames : 1;
    uint32_t supports_late_tx_ack : 1;
    uint32_t reserved_flags : 28;
    hs_common_virtio_can_backend_result_t (*start)(hs_common_virtio_can_t *dev,
            uint64_t token, void *ctx);
    hs_common_virtio_can_backend_result_t (*stop)(hs_common_virtio_can_t *dev,
            uint64_t token, void *ctx);
    hs_common_virtio_can_backend_result_t (*transmit)(
            hs_common_virtio_can_t *dev, uint64_t token, void *ctx,
            const hs_common_virtio_can_frame_t *frame, const uint8_t *sdu);
    bool (*receive)(hs_common_virtio_can_t *dev, void *ctx,
            hs_common_virtio_can_frame_t *frame,
            uint8_t *data, size_t max_len, size_t *len);
    void (*cancel)(hs_common_virtio_can_t *dev, uint64_t token, void *ctx);
    hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_can_t *dev, bool suspend);
    void (*reset)(hs_common_virtio_can_t *dev);
    void (*deinit)(hs_common_virtio_can_t *dev);
} hs_common_virtio_can_backend_t;

void hs_common_virtio_can_backend_set_supports_classic(
        hs_common_virtio_can_backend_t *backend, bool supported);
void hs_common_virtio_can_backend_set_supports_fd(
        hs_common_virtio_can_backend_t *backend, bool supported);
void hs_common_virtio_can_backend_set_supports_rtr(
        hs_common_virtio_can_backend_t *backend, bool supported);
void hs_common_virtio_can_backend_set_supports_late_tx_ack(
        hs_common_virtio_can_backend_t *backend, bool supported);
bool hs_common_virtio_can_backend_get_supports_classic(
        const hs_common_virtio_can_backend_t *backend);
bool hs_common_virtio_can_backend_get_supports_fd(
        const hs_common_virtio_can_backend_t *backend);
bool hs_common_virtio_can_backend_get_supports_rtr(
        const hs_common_virtio_can_backend_t *backend);
bool hs_common_virtio_can_backend_get_supports_late_tx_ack(
        const hs_common_virtio_can_backend_t *backend);

#define HS_COMMON_VIRTIO_CAN_SLOT_IDLE 0u
#define HS_COMMON_VIRTIO_CAN_SLOT_QUEUED 1u
#define HS_COMMON_VIRTIO_CAN_SLOT_WAIT_SCHED 2u
#define HS_COMMON_VIRTIO_CAN_SLOT_WAIT_ACK 3u
#define HS_COMMON_VIRTIO_CAN_SLOT_WAIT_CTRL 4u
#define HS_COMMON_VIRTIO_CAN_SLOT_DONE 5u

typedef struct hs_common_virtio_can_tx_slot
{
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t generation;
    uint32_t state;
    uint8_t result;
    hs_common_virtio_can_frame_t frame;
    uint8_t sdu[64];
    uint32_t cancelled : 1;
    uint32_t reject_at_submit : 1;
    uint32_t done : 1;
    uint32_t reserved_bits : 29;
} hs_common_virtio_can_tx_slot_t;

typedef struct hs_common_virtio_can_rx_slot
{
    hs_common_virtio_chain_t chain;
} hs_common_virtio_can_rx_slot_t;

typedef struct hs_common_virtio_can_control_slot
{
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t generation;
    uint32_t state;
    uint16_t msg_type;
    uint8_t result;
    uint32_t done : 1;
    uint32_t forced : 1;
    uint32_t reserved_bits : 30;
} hs_common_virtio_can_control_slot_t;

#define HS_COMMON_VIRTIO_CAN_STATE_STOPPED 0u
#define HS_COMMON_VIRTIO_CAN_STATE_STARTING 1u
#define HS_COMMON_VIRTIO_CAN_STATE_STARTED 2u
#define HS_COMMON_VIRTIO_CAN_STATE_STOPPING 3u

struct hs_common_virtio_can_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_can_backend_t *backend;
    hs_common_virtio_can_backend_t backend_copy;
    hs_common_virtio_can_tx_slot_t tx_slots[HS_COMMON_VIRTIO_CAN_TXQ_SIZE_MAX];
    uint32_t tx_head, tx_tail, tx_count;
    hs_common_virtio_can_rx_slot_t rx_slots[HS_COMMON_VIRTIO_CAN_RXQ_SIZE_MAX];
    uint32_t rx_head, rx_tail, rx_count;
    hs_common_virtio_can_control_slot_t control_slots[HS_COMMON_VIRTIO_CAN_CONTROLQ_SIZE_MAX];
    uint32_t control_head, control_tail, control_count;
    hs_common_virtio_can_frame_t rx_pending;
    uint8_t rx_pending_data[64];
    uint16_t rx_pending_len;
    uint64_t next_token;
    uint32_t priv_generation;
    uint8_t state;
    uint32_t status_busoff : 1;
    uint32_t busoff_pending : 1;
    uint32_t pending_status_busoff_set : 1;
    uint32_t pending_status_busoff_clear : 1;
    uint32_t tx_wait : 1;
    uint32_t ctrl_wait : 1;
    uint32_t rx_pending_valid : 1;
    uint32_t reserved_bits : 25;
};

typedef struct hs_common_virtio_can_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_can_runtime_t;

size_t hs_common_virtio_can_get_size(void);
hs_common_virtio_error_t hs_common_virtio_can_init(hs_common_virtio_can_t *dev,
        const hs_common_virtio_can_backend_t *backend,
        const hs_common_virtio_can_runtime_t *runtime);
void hs_common_virtio_can_deinit(hs_common_virtio_can_t *dev);
hs_common_virtio_error_t hs_common_virtio_can_loop(hs_common_virtio_can_t *dev);
void hs_common_virtio_can_control_complete_locked(hs_common_virtio_can_t *dev,
        void *ctx, uint64_t token, uint8_t result);
void hs_common_virtio_can_control_complete(hs_common_virtio_can_t *dev,
        void *ctx, uint64_t token, uint8_t result);
void hs_common_virtio_can_tx_complete_locked(hs_common_virtio_can_t *dev,
        void *ctx, uint64_t token, uint8_t result);
void hs_common_virtio_can_tx_complete(hs_common_virtio_can_t *dev,
        void *ctx, uint64_t token, uint8_t result);
void hs_common_virtio_can_notify_busoff_locked(hs_common_virtio_can_t *dev);
void hs_common_virtio_can_notify_busoff(hs_common_virtio_can_t *dev);

void hs_common_virtio_can_runtime_init(hs_common_virtio_can_runtime_t *runtime);
void hs_common_virtio_can_runtime_set_io(hs_common_virtio_can_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
void hs_common_virtio_can_runtime_get_io(const hs_common_virtio_can_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
void hs_common_virtio_can_runtime_set_transport_version(hs_common_virtio_can_runtime_t *runtime,
        uint32_t transport_version);
uint32_t hs_common_virtio_can_runtime_get_transport_version(const hs_common_virtio_can_runtime_t *runtime);

void hs_common_virtio_can_frame_init(hs_common_virtio_can_frame_t *frame);
void hs_common_virtio_can_frame_set_identifier(hs_common_virtio_can_frame_t *frame,
        uint32_t can_id);
uint32_t hs_common_virtio_can_frame_get_identifier(
        const hs_common_virtio_can_frame_t *frame);
void hs_common_virtio_can_frame_set_flags(hs_common_virtio_can_frame_t *frame,
        uint32_t flags);
uint32_t hs_common_virtio_can_frame_get_flags(
        const hs_common_virtio_can_frame_t *frame);
void hs_common_virtio_can_frame_set_length(hs_common_virtio_can_frame_t *frame,
        uint16_t length, uint8_t reserved_classic_dlc);
void hs_common_virtio_can_frame_get_length(const hs_common_virtio_can_frame_t *frame,
        uint16_t *length, uint8_t *reserved_classic_dlc);
void hs_common_virtio_can_frame_set_reserved(hs_common_virtio_can_frame_t *frame,
        uint8_t padding, uint16_t reserved_xl_priority);
void hs_common_virtio_can_frame_get_reserved(const hs_common_virtio_can_frame_t *frame,
        uint8_t *padding, uint16_t *reserved_xl_priority);

void hs_common_virtio_can_backend_init(hs_common_virtio_can_backend_t *backend);
void hs_common_virtio_can_backend_set_usr(hs_common_virtio_can_backend_t *backend,
        void *usr);
void *hs_common_virtio_can_backend_get_usr(const hs_common_virtio_can_backend_t *backend);
void hs_common_virtio_can_backend_set_capabilities(hs_common_virtio_can_backend_t *backend,
        bool classic, bool fd, bool rtr_frames, bool late_tx_ack);
void hs_common_virtio_can_backend_get_capabilities(
        const hs_common_virtio_can_backend_t *backend, bool *classic, bool *fd,
        bool *rtr_frames, bool *late_tx_ack);
void hs_common_virtio_can_backend_set_io_callbacks(
        hs_common_virtio_can_backend_t *backend,
        hs_common_virtio_can_backend_result_t (*start)(hs_common_virtio_can_t *dev,
                uint64_t token, void *ctx),
        hs_common_virtio_can_backend_result_t (*stop)(hs_common_virtio_can_t *dev,
                uint64_t token, void *ctx),
        hs_common_virtio_can_backend_result_t (*transmit)(hs_common_virtio_can_t *dev,
                uint64_t token, void *ctx, const hs_common_virtio_can_frame_t *frame,
                const uint8_t *sdu),
        bool (*receive)(hs_common_virtio_can_t *dev, void *ctx,
                hs_common_virtio_can_frame_t *frame, uint8_t *data, size_t max_len,
                size_t *len));
void hs_common_virtio_can_backend_get_io_callbacks(
        const hs_common_virtio_can_backend_t *backend,
        hs_common_virtio_can_backend_result_t (**start)(hs_common_virtio_can_t *dev,
                uint64_t token, void *ctx),
        hs_common_virtio_can_backend_result_t (**stop)(hs_common_virtio_can_t *dev,
                uint64_t token, void *ctx),
        hs_common_virtio_can_backend_result_t (**transmit)(hs_common_virtio_can_t *dev,
                uint64_t token, void *ctx, const hs_common_virtio_can_frame_t *frame,
                const uint8_t *sdu),
        bool (**receive)(hs_common_virtio_can_t *dev, void *ctx,
                hs_common_virtio_can_frame_t *frame, uint8_t *data, size_t max_len,
                size_t *len));
void hs_common_virtio_can_backend_set_lifecycle(
        hs_common_virtio_can_backend_t *backend,
        void (*cancel)(hs_common_virtio_can_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (*suspend)(hs_common_virtio_can_t *dev,
                bool suspend),
        void (*reset)(hs_common_virtio_can_t *dev),
        void (*deinit)(hs_common_virtio_can_t *dev));
void hs_common_virtio_can_backend_get_lifecycle(
        const hs_common_virtio_can_backend_t *backend,
        void (**cancel)(hs_common_virtio_can_t *dev, uint64_t token, void *ctx),
        hs_common_virtio_suspend_result_t (**suspend)(hs_common_virtio_can_t *dev,
                bool suspend),
        void (**reset)(hs_common_virtio_can_t *dev),
        void (**deinit)(hs_common_virtio_can_t *dev));

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_CAN_H__
