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

/** \brief 初始化 RPMB 帧结构体
 *
 * \param frame RPMB 帧结构体指针；为空时无操作或输出零值
 */
void hs_common_virtio_rpmb_frame_init(hs_common_virtio_rpmb_frame_t *frame);
/** \brief 设置 RPMB 帧的密钥/MAC 字段
 *
 * \param frame RPMB 帧结构体指针；为空时无操作或输出零值
 * \param key_mac 32 字节密钥/MAC 数据（set 为输入且可为空表示清零；get 为输出指针，可为空）
 */
void hs_common_virtio_rpmb_frame_set_key_mac(hs_common_virtio_rpmb_frame_t *frame,
        const uint8_t key_mac[32]);
/** \brief 获取 RPMB 帧的密钥/MAC 字段
 *
 * \param frame RPMB 帧结构体指针；为空时无操作或输出零值
 * \param key_mac 32 字节密钥/MAC 数据（set 为输入且可为空表示清零；get 为输出指针，可为空）
 */
void hs_common_virtio_rpmb_frame_get_key_mac(const hs_common_virtio_rpmb_frame_t *frame,
        uint8_t key_mac[32]);
/** \brief 设置 RPMB 帧的数据字段
 *
 * \param frame RPMB 帧结构体指针；为空时无操作或输出零值
 * \param data 256 字节数据（set 为输入且可为空表示清零；get 为输出指针，可为空）
 */
void hs_common_virtio_rpmb_frame_set_data(hs_common_virtio_rpmb_frame_t *frame,
        const uint8_t data[256]);
/** \brief 获取 RPMB 帧的数据字段
 *
 * \param frame RPMB 帧结构体指针；为空时无操作或输出零值
 * \param data 256 字节数据（set 为输入且可为空表示清零；get 为输出指针，可为空）
 */
void hs_common_virtio_rpmb_frame_get_data(const hs_common_virtio_rpmb_frame_t *frame,
        uint8_t data[256]);
/** \brief 设置 RPMB 帧的随机数字段
 *
 * \param frame RPMB 帧结构体指针；为空时无操作或输出零值
 * \param nonce 16 字节随机数（set 为输入且可为空表示清零；get 为输出指针，可为空）
 */
void hs_common_virtio_rpmb_frame_set_nonce(hs_common_virtio_rpmb_frame_t *frame,
        const uint8_t nonce[16]);
/** \brief 获取 RPMB 帧的随机数字段
 *
 * \param frame RPMB 帧结构体指针；为空时无操作或输出零值
 * \param nonce 16 字节随机数（set 为输入且可为空表示清零；get 为输出指针，可为空）
 */
void hs_common_virtio_rpmb_frame_get_nonce(const hs_common_virtio_rpmb_frame_t *frame,
        uint8_t nonce[16]);
/** \brief 设置 RPMB 帧的头部字段
 *
 * \param frame RPMB 帧结构体指针；为空时无操作或输出零值
 * \param write_counter RPMB 写计数器值（set 为输入，get 为输出指针，可为空）
 * \param address RPMB 块地址（set 为输入，get 为输出指针，可为空）
 * \param block_count RPMB 传输块数量（set 为输入，get 为输出指针，可为空）
 * \param result RPMB 操作结果码（set 为输入，get 为输出指针，可为空）
 * \param req_resp RPMB 请求/响应类型码（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_rpmb_frame_set_header(hs_common_virtio_rpmb_frame_t *frame,
        uint32_t write_counter, uint16_t address, uint16_t block_count,
        uint16_t result, uint16_t req_resp);
/** \brief 获取 RPMB 帧的头部字段
 *
 * \param frame RPMB 帧结构体指针；为空时无操作或输出零值
 * \param write_counter RPMB 写计数器值（set 为输入，get 为输出指针，可为空）
 * \param address RPMB 块地址（set 为输入，get 为输出指针，可为空）
 * \param block_count RPMB 传输块数量（set 为输入，get 为输出指针，可为空）
 * \param result RPMB 操作结果码（set 为输入，get 为输出指针，可为空）
 * \param req_resp RPMB 请求/响应类型码（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_rpmb_frame_get_header(const hs_common_virtio_rpmb_frame_t *frame,
        uint32_t *write_counter, uint16_t *address, uint16_t *block_count,
        uint16_t *result, uint16_t *req_resp);

typedef struct hs_common_virtio_rpmb_backend_config
{
    uint8_t capacity;
    uint8_t max_wr_cnt;
    uint8_t max_rd_cnt;
} hs_common_virtio_rpmb_backend_config_t;

/** \brief 初始化 rpmb 后端配置结构体并设置默认值
 *
 * \param config 后端配置结构体指针；为空时无操作
 */
void hs_common_virtio_rpmb_backend_config_init(hs_common_virtio_rpmb_backend_config_t *config);
/** \brief 设置 rpmb 后端配置的容量
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param capacity RPMB 容量配置值（set 为输入，get 为返回值）
 */
void hs_common_virtio_rpmb_backend_config_set_capacity(
        hs_common_virtio_rpmb_backend_config_t *config, uint8_t capacity);
/** \brief 获取 rpmb 后端配置的容量
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \return 返回当前配置字段值；config 为空时返回 0
 */
uint8_t hs_common_virtio_rpmb_backend_config_get_capacity(
        const hs_common_virtio_rpmb_backend_config_t *config);
/** \brief 设置 rpmb 后端配置的读写块数上限
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param max_wr_cnt 单次 DATA_WRITE 最大块数（0 表示不限制；set 为输入，get 为输出指针，可为空）
 * \param max_rd_cnt 单次 DATA_READ 最大块数（0 表示不限制；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_rpmb_backend_config_set_limits(
        hs_common_virtio_rpmb_backend_config_t *config,
        uint8_t max_wr_cnt, uint8_t max_rd_cnt);
/** \brief 获取 rpmb 后端配置的读写块数上限
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param max_wr_cnt 单次 DATA_WRITE 最大块数（0 表示不限制；set 为输入，get 为输出指针，可为空）
 * \param max_rd_cnt 单次 DATA_READ 最大块数（0 表示不限制；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_rpmb_backend_config_get_limits(
        const hs_common_virtio_rpmb_backend_config_t *config,
        uint8_t *max_wr_cnt, uint8_t *max_rd_cnt);

typedef struct hs_common_virtio_rpmb_t hs_common_virtio_rpmb_t;

typedef bool (*hs_common_virtio_rpmb_key_present_callback_t)(
        hs_common_virtio_rpmb_t *dev);
typedef bool (*hs_common_virtio_rpmb_key_program_callback_t)(
        hs_common_virtio_rpmb_t *dev, const uint8_t key[32]);
typedef uint32_t (*hs_common_virtio_rpmb_counter_get_callback_t)(
        hs_common_virtio_rpmb_t *dev);
typedef bool (*hs_common_virtio_rpmb_counter_commit_callback_t)(
        hs_common_virtio_rpmb_t *dev, uint32_t new_counter);
typedef bool (*hs_common_virtio_rpmb_data_read_block_callback_t)(
        hs_common_virtio_rpmb_t *dev, uint16_t address, uint8_t data[256]);
typedef bool (*hs_common_virtio_rpmb_data_write_block_callback_t)(
        hs_common_virtio_rpmb_t *dev, uint16_t address, const uint8_t data[256]);
typedef bool (*hs_common_virtio_rpmb_mac_begin_callback_t)(
        hs_common_virtio_rpmb_t *dev, const uint8_t key[32]);
typedef bool (*hs_common_virtio_rpmb_mac_update_callback_t)(
        hs_common_virtio_rpmb_t *dev, const uint8_t *data, uint32_t len);
typedef bool (*hs_common_virtio_rpmb_mac_final_callback_t)(
        hs_common_virtio_rpmb_t *dev, uint8_t out[32]);
typedef void (*hs_common_virtio_rpmb_deinit_callback_t)(
        hs_common_virtio_rpmb_t *dev);

typedef struct hs_common_virtio_rpmb_backend
{
    void *usr;
    const hs_common_virtio_rpmb_backend_config_t *config;
    hs_common_virtio_rpmb_key_present_callback_t key_present;
    hs_common_virtio_rpmb_key_program_callback_t key_program;
    hs_common_virtio_rpmb_counter_get_callback_t counter_get;
    hs_common_virtio_rpmb_counter_commit_callback_t counter_commit;
    hs_common_virtio_rpmb_data_read_block_callback_t data_read_block;
    hs_common_virtio_rpmb_data_write_block_callback_t data_write_block;
    hs_common_virtio_rpmb_mac_begin_callback_t mac_begin;
    hs_common_virtio_rpmb_mac_update_callback_t mac_update;
    hs_common_virtio_rpmb_mac_final_callback_t mac_final;
    hs_common_virtio_rpmb_deinit_callback_t deinit;
} hs_common_virtio_rpmb_backend_t;

/** \brief 初始化 rpmb 后端结构体
 *
 * \param backend 后端结构体指针；为空时安全返回
 */
void hs_common_virtio_rpmb_backend_init(hs_common_virtio_rpmb_backend_t *backend);
/** \brief 设置 rpmb 后端用户参数
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param usr 后端用户参数指针（可为空）
 */
void hs_common_virtio_rpmb_backend_set_usr(hs_common_virtio_rpmb_backend_t *backend, void *usr);
/** \brief 获取 rpmb 后端用户参数
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \return 返回后端用户参数；backend 为空时返回 NULL
 */
void *hs_common_virtio_rpmb_backend_get_usr(const hs_common_virtio_rpmb_backend_t *backend);
/** \brief 设置 rpmb 后端配置指针
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param config 后端配置结构体指针（可为空，表示不关联配置）
 */
void hs_common_virtio_rpmb_backend_set_config(hs_common_virtio_rpmb_backend_t *backend,
        const hs_common_virtio_rpmb_backend_config_t *config);
/** \brief 获取 rpmb 后端配置指针
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \return 返回后端配置指针；backend 为空时返回 NULL
 */
const hs_common_virtio_rpmb_backend_config_t *hs_common_virtio_rpmb_backend_get_config(
        const hs_common_virtio_rpmb_backend_t *backend);
/** \brief 设置 rpmb 后端的密钥与 MAC 回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param key_present 密钥存在性检查回调函数，可为空表示不提供
 * \param key_program 密钥写入回调函数，可为空表示不提供
 * \param mac_begin MAC 计算开始回调函数，可为空表示不提供
 * \param mac_update MAC 数据更新回调函数，可为空表示不提供
 * \param mac_final MAC 计算结束回调函数，可为空表示不提供
 */
void hs_common_virtio_rpmb_backend_set_key_callbacks(
        hs_common_virtio_rpmb_backend_t *backend,
        hs_common_virtio_rpmb_key_present_callback_t key_present,
        hs_common_virtio_rpmb_key_program_callback_t key_program,
        hs_common_virtio_rpmb_mac_begin_callback_t mac_begin,
        hs_common_virtio_rpmb_mac_update_callback_t mac_update,
        hs_common_virtio_rpmb_mac_final_callback_t mac_final);
/** \brief 获取 rpmb 后端的密钥与 MAC 回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param key_present 密钥存在性检查回调函数输出指针，可为空
 * \param key_program 密钥写入回调函数输出指针，可为空
 * \param mac_begin MAC 计算开始回调函数输出指针，可为空
 * \param mac_update MAC 数据更新回调函数输出指针，可为空
 * \param mac_final MAC 计算结束回调函数输出指针，可为空
 */
void hs_common_virtio_rpmb_backend_get_key_callbacks(
        const hs_common_virtio_rpmb_backend_t *backend,
        hs_common_virtio_rpmb_key_present_callback_t *key_present,
        hs_common_virtio_rpmb_key_program_callback_t *key_program,
        hs_common_virtio_rpmb_mac_begin_callback_t *mac_begin,
        hs_common_virtio_rpmb_mac_update_callback_t *mac_update,
        hs_common_virtio_rpmb_mac_final_callback_t *mac_final);
/** \brief 设置 rpmb 后端的写计数器回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param counter_get 写计数器读取回调函数，可为空表示不提供
 * \param counter_commit 写计数器提交回调函数，可为空表示不提供
 */
void hs_common_virtio_rpmb_backend_set_counter_callbacks(
        hs_common_virtio_rpmb_backend_t *backend,
        hs_common_virtio_rpmb_counter_get_callback_t counter_get,
        hs_common_virtio_rpmb_counter_commit_callback_t counter_commit);
/** \brief 获取 rpmb 后端的写计数器回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param counter_get 写计数器读取回调函数输出指针，可为空
 * \param counter_commit 写计数器提交回调函数输出指针，可为空
 */
void hs_common_virtio_rpmb_backend_get_counter_callbacks(
        const hs_common_virtio_rpmb_backend_t *backend,
        hs_common_virtio_rpmb_counter_get_callback_t *counter_get,
        hs_common_virtio_rpmb_counter_commit_callback_t *counter_commit);
/** \brief 设置 rpmb 后端的数据块读写回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param data_read_block 数据块读取回调函数，可为空表示不提供
 * \param data_write_block 数据块写入回调函数，可为空表示不提供
 */
void hs_common_virtio_rpmb_backend_set_frame_callbacks(
        hs_common_virtio_rpmb_backend_t *backend,
        hs_common_virtio_rpmb_data_read_block_callback_t data_read_block,
        hs_common_virtio_rpmb_data_write_block_callback_t data_write_block);
/** \brief 获取 rpmb 后端的数据块读写回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param data_read_block 数据块读取回调函数输出指针，可为空
 * \param data_write_block 数据块写入回调函数输出指针，可为空
 */
void hs_common_virtio_rpmb_backend_get_frame_callbacks(
        const hs_common_virtio_rpmb_backend_t *backend,
        hs_common_virtio_rpmb_data_read_block_callback_t *data_read_block,
        hs_common_virtio_rpmb_data_write_block_callback_t *data_write_block);
/** \brief 设置 rpmb 后端的反初始化回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param deinit 设备反初始化回调函数，可为空表示不提供
 */
void hs_common_virtio_rpmb_backend_set_lifecycle_callbacks(
        hs_common_virtio_rpmb_backend_t *backend,
        hs_common_virtio_rpmb_deinit_callback_t deinit);
/** \brief 获取 rpmb 后端的反初始化回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param deinit 设备反初始化回调函数输出指针，可为空
 */
void hs_common_virtio_rpmb_backend_get_lifecycle_callbacks(
        const hs_common_virtio_rpmb_backend_t *backend,
        hs_common_virtio_rpmb_deinit_callback_t *deinit);


typedef struct hs_common_virtio_rpmb_req_ctx
{
    hs_common_virtio_chain_t chain;
    uint32_t state;
    uint32_t reserved_flags;
} hs_common_virtio_rpmb_req_ctx_t;

/** \brief 初始化 RPMB 请求上下文结构体
 *
 * \param ctx 请求上下文结构体指针；为空时无操作或输出零值
 */
void hs_common_virtio_rpmb_req_ctx_init(hs_common_virtio_rpmb_req_ctx_t *ctx);
/** \brief 设置 RPMB 请求上下文字段
 *
 * \param ctx 请求上下文结构体指针；为空时无操作或输出零值
 * \param chain virtio 描述符链结构体指针（set 时可为空表示默认初始化；get 时输出指针可为空）
 * \param state 请求处理状态值（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_rpmb_req_ctx_set(hs_common_virtio_rpmb_req_ctx_t *ctx,
        const hs_common_virtio_chain_t *chain, uint32_t state);
/** \brief 获取 RPMB 请求上下文字段
 *
 * \param ctx 请求上下文结构体指针；为空时无操作或输出零值
 * \param chain virtio 描述符链结构体指针（set 时可为空表示默认初始化；get 时输出指针可为空）
 * \param state 请求处理状态值（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_rpmb_req_ctx_get(const hs_common_virtio_rpmb_req_ctx_t *ctx,
        hs_common_virtio_chain_t *chain, uint32_t *state);

struct hs_common_virtio_rpmb_t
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
};

typedef struct hs_common_virtio_rpmb_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_rpmb_runtime_t;

/** \brief 初始化 rpmb 运行时参数结构体并设置默认传输版本
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 */
void hs_common_virtio_rpmb_runtime_init(hs_common_virtio_rpmb_runtime_t *runtime);
/** \brief 设置 rpmb 运行时 I/O 回调、锁与中断
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \param mem guest 内存回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param lock 锁回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param irq 中断回调函数指针（set 时可为空；get 时输出指针可为空）
 * \param irq_usr 中断回调用户参数（set 时原样保存；get 时输出指针可为空）
 */
void hs_common_virtio_rpmb_runtime_set_io(hs_common_virtio_rpmb_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/** \brief 获取 rpmb 运行时 I/O 回调、锁与中断
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \param mem guest 内存回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param lock 锁回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param irq 中断回调函数指针（set 时可为空；get 时输出指针可为空）
 * \param irq_usr 中断回调用户参数（set 时原样保存；get 时输出指针可为空）
 */
void hs_common_virtio_rpmb_runtime_get_io(const hs_common_virtio_rpmb_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/** \brief 设置 rpmb 运行时 MMIO 传输版本
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \param transport_version MMIO 传输版本（如 HS_COMMON_VIRTIO_MMIO_VERSION_3）
 */
void hs_common_virtio_rpmb_runtime_set_transport_version(
        hs_common_virtio_rpmb_runtime_t *runtime, uint32_t transport_version);
/** \brief 获取 rpmb 运行时 MMIO 传输版本
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \return 返回当前 MMIO 传输版本；runtime 为空时返回 0
 */
uint32_t hs_common_virtio_rpmb_runtime_get_transport_version(
        const hs_common_virtio_rpmb_runtime_t *runtime);

/** \brief 获取 rpmb 设备结构体所需字节数
 *
 * \return 返回 rpmb 设备结构体所需的字节数
 */
size_t hs_common_virtio_rpmb_get_size(void);
/** \brief 初始化 rpmb 设备
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param backend 后端结构体指针，不可为空（提供配置与回调）
 * \param runtime 运行时结构体指针，不可为空（提供 I/O、锁与中断配置）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数非法或初始化失败返回相应错误码
 */
hs_common_virtio_error_t hs_common_virtio_rpmb_init(hs_common_virtio_rpmb_t *dev,
        const hs_common_virtio_rpmb_backend_t *backend,
        const hs_common_virtio_rpmb_runtime_t *runtime);
/** \brief 反初始化 rpmb 设备并释放资源
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 */
void hs_common_virtio_rpmb_deinit(hs_common_virtio_rpmb_t *dev);
/** \brief 执行一次 rpmb 设备轮询循环
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；dev 为空返回 HS_COMMON_VIRTIO_ERR_INVALID_ARG
 */
hs_common_virtio_error_t hs_common_virtio_rpmb_loop(hs_common_virtio_rpmb_t *dev);

/** \brief 在持锁状态下从当前 rpmb 请求可读区读取数据
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param offset 请求数据偏移（字节）
 * \param buf 输出数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；无活动请求、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_rpmb_req_read_locked(hs_common_virtio_rpmb_t *dev,
        uint32_t offset, void *buf, uint32_t len);
/** \brief 在持锁状态下按帧读取 rpmb 请求数据
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param frame_idx 帧索引（从 0 开始，每帧 512 字节）
 * \param frame_off 帧内偏移（字节，范围 0..512）
 * \param buf 输出数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；无活动请求、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_rpmb_req_frame_read_locked(hs_common_virtio_rpmb_t *dev,
        uint32_t frame_idx, uint32_t frame_off, void *buf, uint32_t len);
/** \brief 在持锁状态下向当前 rpmb 请求可写区写入数据
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param offset 请求数据偏移（字节）
 * \param buf 输入数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；无活动请求、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_rpmb_req_write_locked(hs_common_virtio_rpmb_t *dev,
        uint32_t offset, const void *buf, uint32_t len);
/** \brief 从当前 rpmb 请求可读区读取数据（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param offset 请求数据偏移（字节）
 * \param buf 输出数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；无活动请求、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_rpmb_req_read(hs_common_virtio_rpmb_t *dev,
        uint32_t offset, void *buf, uint32_t len);
/** \brief 按帧读取 rpmb 请求数据（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param frame_idx 帧索引（从 0 开始，每帧 512 字节）
 * \param frame_off 帧内偏移（字节，范围 0..512）
 * \param buf 输出数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；无活动请求、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_rpmb_req_frame_read(hs_common_virtio_rpmb_t *dev,
        uint32_t frame_idx, uint32_t frame_off, void *buf, uint32_t len);
/** \brief 向当前 rpmb 请求可写区写入数据（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param offset 请求数据偏移（字节）
 * \param buf 输入数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；无活动请求、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_rpmb_req_write(hs_common_virtio_rpmb_t *dev,
        uint32_t offset, const void *buf, uint32_t len);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_RPMB_H__
