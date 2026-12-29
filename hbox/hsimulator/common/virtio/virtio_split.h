/***************************************************************
 * Name:      virtio_split.h
 * Purpose:   声明virtio split ring接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_SPLIT_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_SPLIT_H__
#include "virtio_queue.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/**
 * \brief 从 split ring 弹出下一条可用描述符链；调用者须已持锁，函数不自动加锁
 * \param q split 队列实例指针，不可为空
 * \param chain 输出解析到的链结构，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 * \note 先判断是否有可用链再检查容量；无可用链返回 ERR_EMPTY 且不破环。
 */
hs_common_virtio_error_t hs_common_virtio_split_pop_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_chain_t *chain);
/**
 * \brief 按 peek 游标预解析 split ring 下一条可用链；调用者须已持锁，函数不自动加锁
 * \param q split 队列实例指针，不可为空
 * \param cursor peek 游标指针，不可为空
 * \param chain 输出解析到的链结构，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 * \note 先确认存在可用链再检查暂定 inuse 容量；无可用链返回 ERR_EMPTY 且不破环。
 */
hs_common_virtio_error_t hs_common_virtio_split_peek_next_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor,
        hs_common_virtio_chain_t *chain);
/**
 * \brief 提交 split ring peek 游标消费进度并更新 avail_event；调用者须已持锁，函数不自动加锁
 * \param q split 队列实例指针，不可为空
 * \param cursor peek 游标指针，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_split_peek_commit_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor);
/**
 * \brief 统计 split ring 可用缓冲数量（不因 inuse 满报错）；调用者须已持锁，函数不自动加锁
 * \param q split 队列实例指针，不可为空
 * \param max_count 最多统计的可用缓冲数量
 * \param count 输出可用缓冲数量，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_split_avail_count_locked(
        hs_common_virtio_queue_t *q, uint32_t max_count, uint32_t *count);
/**
 * \brief 批量完成 split ring 缓冲并写回 used ring；调用者须已持锁，函数不自动加锁
 * \param q split 队列实例指针，不可为空
 * \param items 完成项数组指针，不可为空
 * \param count 完成项数量（须大于0）
 * \param defer_notify true 时累计通知窗口并延迟判断
 * \param notified 输出是否已请求 used 中断，可为 NULL
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 * \note 批量写回 used 元素并一次更新 used.idx；IN_ORDER 时校验 seq 连续。
 */
hs_common_virtio_error_t hs_common_virtio_split_complete_batch_locked(
        hs_common_virtio_queue_t *q, const hs_common_virtio_completion_t *items,
        uint32_t count, bool defer_notify, bool *notified);
/**
 * \brief 判断并触发 split ring 的 used 缓冲通知；调用者须已持锁，函数不自动加锁
 * \param q split 队列实例指针，不可为空
 * \return 已触发 used 中断返回 true；无待通知或被抑制/门控返回 false
 * \note 入口先检查队列状态；EVENT_IDX 时使用 used_event，否则读取 avail.flags。
 */
bool hs_common_virtio_split_notify_used_locked(hs_common_virtio_queue_t *q);
/**
 * \brief 设置 split ring 设备侧可用通知抑制字段；调用者须已持锁，函数不自动加锁
 * \param q split 队列实例指针，不可为空
 * \param enable_notify true 允许驱动通知，false 请求抑制
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 * \note EVENT_IDX 协商时写 avail_event，否则读改写 used.flags bit0。
 */
hs_common_virtio_error_t hs_common_virtio_split_set_avail_notify_suppress_locked(
        hs_common_virtio_queue_t *q, bool enable_notify);
/**
 * \brief 初始化 split ring 启用后的 used 通知字段；调用者须已持锁，函数不自动加锁
 * \param q split 队列实例指针，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_split_enable_init_locked(
        hs_common_virtio_queue_t *q);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_SPLIT_H__
