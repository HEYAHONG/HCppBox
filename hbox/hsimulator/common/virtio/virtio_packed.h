/***************************************************************
 * Name:      virtio_packed.h
 * Purpose:   声明virtio packed ring接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_PACKED_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_PACKED_H__
#include "virtio_queue.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/**
 * \brief 从 packed ring 弹出下一条可用描述符链；调用者须已持锁，函数不自动加锁
 * \param q packed 队列实例指针，不可为空
 * \param chain 输出解析到的链结构，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 * \note 先判断是否有可用链再检查容量；无可用链返回 ERR_EMPTY 且不破环。
 */
hs_common_virtio_error_t hs_common_virtio_packed_pop_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_chain_t *chain);
/**
 * \brief 按 peek 游标预解析 packed ring 下一条可用链；调用者须已持锁，函数不自动加锁
 * \param q packed 队列实例指针，不可为空
 * \param cursor peek 游标指针，不可为空
 * \param chain 输出解析到的链结构，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 * \note 先确认存在可用链再检查暂定 inuse 容量；无可用链返回 ERR_EMPTY 且不破环。
 */
hs_common_virtio_error_t hs_common_virtio_packed_peek_next_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor,
        hs_common_virtio_chain_t *chain);
/**
 * \brief 提交 packed ring peek 游标消费进度；调用者须已持锁，函数不自动加锁
 * \param q packed 队列实例指针，不可为空
 * \param cursor peek 游标指针，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_packed_peek_commit_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor);
/**
 * \brief 统计 packed ring 可用缓冲数量（不因 inuse 满报错）；调用者须已持锁，函数不自动加锁
 * \param q packed 队列实例指针，不可为空
 * \param max_count 最多统计的可用缓冲数量
 * \param count 输出可用缓冲数量，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_packed_avail_count_locked(
        hs_common_virtio_queue_t *q, uint32_t max_count, uint32_t *count);
/**
 * \brief 批量完成 packed ring 缓冲并逆序发布 used flags；调用者须已持锁，函数不自动加锁
 * \param q packed 队列实例指针，不可为空
 * \param items 完成项数组指针，不可为空
 * \param count 完成项数量（须大于0）
 * \param defer_notify true 时累计通知窗口并延迟判断
 * \param notified 输出是否已请求 used 中断，可为 NULL
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 * \note 全量校验后正向写 len/id、屏障后逆序发布 flags；首项描述符最后可见。
 */
hs_common_virtio_error_t hs_common_virtio_packed_complete_batch_locked(
        hs_common_virtio_queue_t *q, const hs_common_virtio_completion_t *items,
        uint32_t count, bool defer_notify, bool *notified);
/**
 * \brief 判断并触发 packed ring 的 used 缓冲通知；调用者须已持锁，函数不自动加锁
 * \param q packed 队列实例指针，不可为空
 * \return 已触发 used 中断返回 true；无待通知或被抑制/门控返回 false
 * \note 入口先检查队列状态；读取 Driver Event Suppression 后按 ENABLE/DISABLE/DESC 判断。
 */
bool hs_common_virtio_packed_notify_used_locked(hs_common_virtio_queue_t *q);
/**
 * \brief 设置 packed ring 的 Device Event Suppression 字段；调用者须已持锁，函数不自动加锁
 * \param q packed 队列实例指针，不可为空
 * \param enable_notify true 允许驱动通知，false 请求抑制
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 * \note 写 Device Event Suppression flags/off_wrap；EVENT_IDX 时按 off_wrap、屏障、flags 顺序。
 */
hs_common_virtio_error_t hs_common_virtio_packed_set_avail_notify_suppress_locked(
        hs_common_virtio_queue_t *q, bool enable_notify);
/**
 * \brief 初始化 packed ring 启用后的 Device Event Suppression 字段；调用者须已持锁，函数不自动加锁
 * \param q packed 队列实例指针，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_packed_enable_init_locked(
        hs_common_virtio_queue_t *q);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_PACKED_H__
