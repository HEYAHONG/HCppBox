/***************************************************************
 * Name:      virtio_rpmb.h
 * Purpose:   声明virtio-rpmb设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_RPMB_H__
#define __HS_COMMON_VIRTIO_DEVICE_RPMB_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_RPMB_QUEUE_SIZE_MAX
#define HS_COMMON_VIRTIO_RPMB_QUEUE_SIZE_MAX 64u
#endif
#define HS_COMMON_VIRTIO_RPMB_ROLE_REQUEST 1u
#define HS_COMMON_VIRTIO_RPMB_FRAME_SIZE 512u

#define HS_COMMON_VIRTIO_RPMB_REQ_PROGRAM_KEY 0x0001u
#define HS_COMMON_VIRTIO_RPMB_REQ_GET_WRITE_COUNTER 0x0002u
#define HS_COMMON_VIRTIO_RPMB_REQ_DATA_WRITE 0x0003u
#define HS_COMMON_VIRTIO_RPMB_REQ_DATA_READ 0x0004u
#define HS_COMMON_VIRTIO_RPMB_REQ_RESULT_READ 0x0005u

#define HS_COMMON_VIRTIO_RPMB_RESP_PROGRAM_KEY 0x0100u
#define HS_COMMON_VIRTIO_RPMB_RESP_GET_COUNTER 0x0200u
#define HS_COMMON_VIRTIO_RPMB_RESP_DATA_WRITE 0x0300u
#define HS_COMMON_VIRTIO_RPMB_RESP_DATA_READ 0x0400u

#define HS_COMMON_VIRTIO_RPMB_RES_OK 0x0000u
#define HS_COMMON_VIRTIO_RPMB_RES_GENERAL_FAILURE 0x0001u
#define HS_COMMON_VIRTIO_RPMB_RES_AUTH_FAILURE 0x0002u
#define HS_COMMON_VIRTIO_RPMB_RES_COUNT_FAILURE 0x0003u
#define HS_COMMON_VIRTIO_RPMB_RES_ADDR_FAILURE 0x0004u
#define HS_COMMON_VIRTIO_RPMB_RES_WRITE_FAILURE 0x0005u
#define HS_COMMON_VIRTIO_RPMB_RES_READ_FAILURE 0x0006u
#define HS_COMMON_VIRTIO_RPMB_RES_NO_AUTH_KEY 0x0007u
#define HS_COMMON_VIRTIO_RPMB_RES_WRITE_COUNTER_EXPIRED 0x0080u

typedef struct hs_common_virtio_rpmb_frame
{
    uint8_t stuff[196];
    uint8_t key_mac[32];
    uint8_t data[256];
    uint8_t nonce[16];
    uint8_t write_counter[4];
    uint8_t address[2];
    uint8_t block_count[2];
    uint8_t result[2];
    uint8_t req_resp[2];
} hs_common_virtio_rpmb_frame_t;

typedef struct hs_common_virtio_rpmb_backend_config
{
    uint8_t capacity;
    uint8_t max_wr_cnt;
    uint8_t max_rd_cnt;
} hs_common_virtio_rpmb_backend_config_t;

typedef struct hs_common_virtio_rpmb_t hs_common_virtio_rpmb_t;

typedef struct hs_common_virtio_rpmb_backend
{
    void *usr;
    const hs_common_virtio_rpmb_backend_config_t *config;
    bool (*key_present)(hs_common_virtio_rpmb_t *dev);
    bool (*key_program)(hs_common_virtio_rpmb_t *dev, const uint8_t key[32]);
    uint32_t (*counter_get)(hs_common_virtio_rpmb_t *dev);
    bool (*counter_commit)(hs_common_virtio_rpmb_t *dev, uint32_t new_counter);
    bool (*data_read_block)(hs_common_virtio_rpmb_t *dev, uint16_t address,
            uint8_t data[256]);
    bool (*data_write_block)(hs_common_virtio_rpmb_t *dev, uint16_t address,
            const uint8_t data[256]);
    bool (*mac_begin)(hs_common_virtio_rpmb_t *dev, const uint8_t key[32]);
    bool (*mac_update)(hs_common_virtio_rpmb_t *dev, const uint8_t *data,
            uint32_t len);
    bool (*mac_final)(hs_common_virtio_rpmb_t *dev, uint8_t out[32]);
    void (*deinit)(hs_common_virtio_rpmb_t *dev);
} hs_common_virtio_rpmb_backend_t;

typedef struct hs_common_virtio_rpmb_req_ctx
{
    hs_common_virtio_chain_t chain;
    uint32_t state;
    uint32_t reserved_flags;
} hs_common_virtio_rpmb_req_ctx_t;

typedef struct hs_common_virtio_rpmb_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_rpmb_backend_t *backend;
    hs_common_virtio_rpmb_backend_t backend_copy;
    hs_common_virtio_rpmb_backend_config_t config;
    hs_common_virtio_rpmb_req_ctx_t active_ctx;
    uint8_t resp_frame[HS_COMMON_VIRTIO_RPMB_FRAME_SIZE];
    uint8_t data_buf[256];
    uint8_t mac_buf[284];
    uint8_t auth_key[32];
    uint32_t auth_key_valid : 1;
    uint32_t active : 1;
    uint32_t reserved_flags : 30;
} hs_common_virtio_rpmb_t;

typedef struct hs_common_virtio_rpmb_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_rpmb_runtime_t;

size_t hs_common_virtio_rpmb_get_size(void);
hs_common_virtio_error_t hs_common_virtio_rpmb_init(hs_common_virtio_rpmb_t *dev,
        const hs_common_virtio_rpmb_backend_t *backend,
        const hs_common_virtio_rpmb_runtime_t *runtime);
void hs_common_virtio_rpmb_deinit(hs_common_virtio_rpmb_t *dev);
hs_common_virtio_error_t hs_common_virtio_rpmb_loop(hs_common_virtio_rpmb_t *dev);

bool hs_common_virtio_rpmb_req_read_locked(hs_common_virtio_rpmb_t *dev,
        uint32_t offset, void *buf, uint32_t len);
bool hs_common_virtio_rpmb_req_frame_read_locked(hs_common_virtio_rpmb_t *dev,
        uint32_t frame_idx, uint32_t frame_off, void *buf, uint32_t len);
bool hs_common_virtio_rpmb_req_write_locked(hs_common_virtio_rpmb_t *dev,
        uint32_t offset, const void *buf, uint32_t len);
bool hs_common_virtio_rpmb_req_read(hs_common_virtio_rpmb_t *dev,
        uint32_t offset, void *buf, uint32_t len);
bool hs_common_virtio_rpmb_req_frame_read(hs_common_virtio_rpmb_t *dev,
        uint32_t frame_idx, uint32_t frame_off, void *buf, uint32_t len);
bool hs_common_virtio_rpmb_req_write(hs_common_virtio_rpmb_t *dev,
        uint32_t offset, const void *buf, uint32_t len);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_RPMB_H__
