/***************************************************************
 * Name:      virtio_backend.h
 * Purpose:   声明virtio设备后端公共辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_BACKEND_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_BACKEND_H__
#include "virtio_guest_mem.h"
#include "virtio_queue.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

struct hs_common_virtio_device;

/**
 * \brief 从描述符链的可读段读取数据到宿主缓冲
 * \param chain 描述符链指针，不可为空
 * \param mem guest 内存访问结构指针，不可为空
 * \param offset 链内起始偏移（字节单位，基于可读段累计）
 * \param buf 输出宿主缓冲，len>0 时不可为空
 * \param len 读取长度（字节）
 * \param actual_len 输出实际读取字节数，可为 NULL
 * \return 成功返回 HS_COMMON_VIRTIO_OK；范围不足返回 ERR_RANGE，内存回调失败返回 ERR_IO；actual_len 返回已处理字节数
 */
hs_common_virtio_error_t hs_common_virtio_chain_read(const hs_common_virtio_chain_t *chain,
        const hs_common_virtio_guest_mem_t *mem, uint64_t offset, void *buf, size_t len,
        size_t *actual_len);
/**
 * \brief 将宿主缓冲数据写入描述符链的可写段
 * \param chain 描述符链指针，不可为空
 * \param mem guest 内存访问结构指针，不可为空
 * \param offset 链内起始偏移（字节单位，基于可写段累计）
 * \param buf 输入宿主缓冲，len>0 时不可为空
 * \param len 写入长度（字节）
 * \param actual_len 输出实际写入字节数，可为 NULL
 * \return 成功返回 HS_COMMON_VIRTIO_OK；范围不足返回 ERR_RANGE，内存回调失败返回 ERR_IO；actual_len 返回已处理字节数
 */
hs_common_virtio_error_t hs_common_virtio_chain_write(const hs_common_virtio_chain_t *chain,
        const hs_common_virtio_guest_mem_t *mem, uint64_t offset, const void *buf, size_t len,
        size_t *actual_len);

#ifndef HS_COMMON_VIRTIO_BACKEND_SLOTS
#define HS_COMMON_VIRTIO_BACKEND_SLOTS 16u
#endif

typedef struct hs_common_virtio_backend_slot
{
    hs_common_virtio_queue_t *queue;
    hs_common_virtio_completion_t completion;
    void *ctx;
    uint64_t token;
    int32_t next;
    uint32_t used_len;
    uint32_t in_use : 1;
    uint32_t done : 1;
    uint32_t success : 1;
    uint32_t has_write : 1;
} hs_common_virtio_backend_slot_t;

typedef struct hs_common_virtio_backend
{
    struct hs_common_virtio_device *dev;
    hs_common_virtio_backend_slot_t *slots;
    uint32_t slot_count;
    int32_t head[HS_COMMON_VIRTIO_QUEUE_MAX];
    int32_t tail[HS_COMMON_VIRTIO_QUEUE_MAX];
    uint64_t next_token;
    struct { uint32_t initialized : 1; } flags;
} hs_common_virtio_backend_t;

/**
 * \brief 获取后端辅助结构体占用的字节大小
 * \return 返回后端辅助结构体字节大小
 */
size_t hs_common_virtio_backend_get_size(void);
/**
 * \brief 初始化后端静态完成槽及队列 FIFO 状态
 * \param b 后端辅助实例指针，可为空（为空时安全返回/无操作）
 * \param dev 设备实例指针，不可为空
 * \param slots 外部静态后端槽数组指针，不可为空
 * \param slot_count 槽数量，须大于0
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_backend_init(hs_common_virtio_backend_t *b,
        struct hs_common_virtio_device *dev, hs_common_virtio_backend_slot_t *slots,
        uint32_t slot_count);
/**
 * \brief 清理后端静态完成槽与队列 FIFO 状态
 * \param b 后端辅助实例指针，可为空（为空时安全返回/无操作）
 */
void hs_common_virtio_backend_deinit(hs_common_virtio_backend_t *b);

/**
 * \brief 将链提交到空闲后端槽并分配唯一非0 token；调用者须已持锁，函数不自动加锁
 * \param b 后端辅助实例指针，不可为空
 * \param queue 队列实例指针，不可为空
 * \param chain 已解析的描述符链指针，不可为空
 * \param ctx 设备请求上下文指针，可为 NULL
 * \param slot_index_out 输出分配到的槽索引，可为 NULL
 * \param token_out 输出分配到的唯一 token，可为 NULL
 * \return 成功返回 HS_COMMON_VIRTIO_OK 并输出槽索引/token；槽满返回 ERR_FULL（非致命）；参数非法返回 ERR_INVALID_ARG
 * \note 设备须保存输出的槽索引与 token 用于完成匹配；槽满时返回 ERR_FULL 且不破坏队列。
 */
hs_common_virtio_error_t hs_common_virtio_backend_enqueue_locked(hs_common_virtio_backend_t *b,
        hs_common_virtio_queue_t *queue, const hs_common_virtio_chain_t *chain, void *ctx,
        uint32_t *slot_index_out, uint64_t *token_out);
/**
 * \brief 按槽索引与 token 标记后端异步请求完成；调用者须已持锁，函数不自动加锁
 * \param b 后端辅助实例指针，不可为空
 * \param slot_index 目标后端槽索引
 * \param token 与槽匹配的完成 token
 * \param used_len 写回 used ring 的长度（字节）
 * \param has_write 是否实际写入可写缓冲
 * \param success 设备协议层是否成功
 * \return 成功返回 HS_COMMON_VIRTIO_OK；槽无效/已完成后返回 ERR_STATE，token 不匹配/参数非法返回 ERR_INVALID_ARG
 * \note 仅更新槽状态，不写 guest 环也不触发中断；重复完成或无效 token 不改变槽。
 */
hs_common_virtio_error_t hs_common_virtio_backend_mark_done_locked(hs_common_virtio_backend_t *b,
        uint32_t slot_index, uint64_t token, uint32_t used_len, bool has_write, bool success);
/**
 * \brief 按队列 FIFO 顺序写回已完成请求到 used ring；调用者须已持锁，函数不自动加锁
 * \param b 后端辅助实例指针，不可为空
 * \return 全部写回成功返回 HS_COMMON_VIRTIO_OK；否则返回首个错误码（队列会被标记错误）
 * \note 按队列 FIFO 写回 used ring；队头阻塞保证 IN_ORDER 顺序；失败时标记队列错误并停止该队列。
 */
hs_common_virtio_error_t hs_common_virtio_backend_loop_locked(hs_common_virtio_backend_t *b);
/**
 * \brief 取消指定队列全部在途后端槽（不写 used/IRQ）；调用者须已持锁，函数不自动加锁
 * \param b 后端辅助实例指针，不可为空
 * \param queue_index 待取消的队列索引
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数非法返回 ERR_INVALID_ARG
 * \note 取消后旧 token 不再匹配；不写 used ring、不置 IRQ，next_token 不回退。
 */
hs_common_virtio_error_t hs_common_virtio_backend_cancel_queue_locked(hs_common_virtio_backend_t *b,
        uint32_t queue_index);
/**
 * \brief 取消全部队列在途后端槽（不写 used/IRQ）；调用者须已持锁，函数不自动加锁
 * \param b 后端辅助实例指针，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数非法返回 ERR_INVALID_ARG
 * \note 取消全部队列在途槽；不写 used ring、不置 IRQ，next_token 不回退。
 */
hs_common_virtio_error_t hs_common_virtio_backend_cancel_all_locked(hs_common_virtio_backend_t *b);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_BACKEND_H__
