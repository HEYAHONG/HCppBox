/***************************************************************
 * Name:      virtio_queue.h
 * Purpose:   声明virtio队列结构与接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_QUEUE_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_QUEUE_H__
#include "virtio_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

struct hs_common_virtio_device;

typedef struct hs_common_virtio_queue
{
    struct hs_common_virtio_device *dev;
    uint32_t index;
    uint32_t size_max;
    uint32_t size;
    hs_common_virtio_queue_role_t role;

    uint64_t desc_addr, driver_addr, device_addr;
    uint16_t last_avail_idx;
    uint16_t used_idx;
    uint32_t next_avail_off;
    uint32_t avail_wrap;
    uint32_t next_used_off;
    uint32_t used_wrap;
    uint32_t inuse;
    uint32_t seq_next, seq_complete;

    uint16_t signalled_used;
    uint32_t notify_old, notify_new;
    uint32_t legacy_pfn, legacy_align;

    struct
    {
        uint32_t ready        : 1;
        uint32_t resetting    : 1;
        uint32_t broken       : 1;
        uint32_t legacy       : 1;
        uint32_t packed       : 1;
        uint32_t config_dirty : 1;
        uint32_t desc_set     : 1;
        uint32_t driver_set   : 1;
        uint32_t device_set   : 1;
        uint32_t signalled_used_valid : 1;
        uint32_t notify_pending : 1;
        uint32_t notify_wrap_toggled : 1;
    } flags;
} hs_common_virtio_queue_t;

typedef struct hs_common_virtio_queue_cursor
{
    uint32_t initialized : 1;
    uint32_t peeked;
    uint32_t inuse_add;
    uint32_t seq_base;
    uint16_t split_next_idx;
    uint32_t packed_off, packed_wrap;
} hs_common_virtio_queue_cursor_t;

/**
 * \brief 获取队列结构体占用的字节大小
 * \return 返回队列结构体字节大小
 */
size_t hs_common_virtio_queue_get_size(void);
/**
 * \brief 按索引获取设备队列指针；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，不可为空
 * \param index 队列索引
 * \return 返回队列指针；设备为空、索引非法或队列不可用时返回 NULL
 */
hs_common_virtio_queue_t *hs_common_virtio_device_queue_get_locked(
        struct hs_common_virtio_device *dev, uint32_t index);

/**
 * \brief 设置队列大小（仅未就绪且可用的队列允许）；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，不可为空
 * \param size 队列大小（1..size_max）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_queue_set_size_locked(hs_common_virtio_queue_t *q, uint32_t size);
/**
 * \brief 设置完整64位描述符表地址（仅未就绪且可用的队列允许）；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param addr 完整64位描述符表地址
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_queue_set_desc_addr_locked(hs_common_virtio_queue_t *q, uint64_t addr);
/**
 * \brief 设置描述符表地址的低32位（仅未就绪且可用的队列允许）；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param v 描述符表地址低32位
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_queue_set_desc_low_locked(hs_common_virtio_queue_t *q, uint32_t v);
/**
 * \brief 设置描述符表地址的高32位（仅未就绪且可用的队列允许）；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param v 描述符表地址高32位
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_queue_set_desc_high_locked(hs_common_virtio_queue_t *q, uint32_t v);
/**
 * \brief 设置完整64位驱动区地址（仅未就绪且可用的队列允许）；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param addr 完整64位驱动区地址
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_queue_set_driver_addr_locked(hs_common_virtio_queue_t *q, uint64_t addr);
/**
 * \brief 设置驱动区地址的低32位（仅未就绪且可用的队列允许）；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param v 驱动区地址低32位
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_queue_set_driver_low_locked(hs_common_virtio_queue_t *q, uint32_t v);
/**
 * \brief 设置驱动区地址的高32位（仅未就绪且可用的队列允许）；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param v 驱动区地址高32位
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_queue_set_driver_high_locked(hs_common_virtio_queue_t *q, uint32_t v);
/**
 * \brief 设置完整64位设备区地址（仅未就绪且可用的队列允许）；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param addr 完整64位设备区地址
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_queue_set_device_addr_locked(hs_common_virtio_queue_t *q, uint64_t addr);
/**
 * \brief 设置设备区地址的低32位（仅未就绪且可用的队列允许）；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param v 设备区地址低32位
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_queue_set_device_low_locked(hs_common_virtio_queue_t *q, uint32_t v);
/**
 * \brief 设置设备区地址的高32位（仅未就绪且可用的队列允许）；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param v 设备区地址高32位
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_queue_set_device_high_locked(hs_common_virtio_queue_t *q, uint32_t v);
/**
 * \brief 按当前配置启用队列并初始化通知抑制字段；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_queue_enable_locked(hs_common_virtio_queue_t *q);
/**
 * \brief 停用队列并清除未决通知窗口；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空
 */
void hs_common_virtio_queue_disable_locked(hs_common_virtio_queue_t *q);
/**
 * \brief 重置队列动态状态并保留配置与容量/版本属性；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 */
void hs_common_virtio_queue_reset_state_locked(hs_common_virtio_queue_t *q);
/**
 * \brief 完整复位队列（清除配置并保留容量/版本属性）；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 */
void hs_common_virtio_queue_reset_full_locked(hs_common_virtio_queue_t *q);
/**
 * \brief 执行队列复位并在复位期间调用设备 queue_reset 钩子；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，不可为空
 * \param q 队列实例指针，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 * \note 无论设备 queue_reset 钩子成败都完成 full reset；钩子失败置设备 NEEDS_RESET。
 */
hs_common_virtio_error_t hs_common_virtio_queue_reset_with_hook_locked(
        struct hs_common_virtio_device *dev, hs_common_virtio_queue_t *q);
/**
 * \brief 按 legacy GuestPageSize/QueueAlign/QueuePFN 参数激活队列；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，不可为空
 * \param pfn legacy QueuePFN 页帧号（非0）
 * \param guest_page_size legacy GuestPageSize（页大小，字节）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_queue_legacy_activate_locked(
        hs_common_virtio_queue_t *q, uint32_t pfn, uint32_t guest_page_size);
/**
 * \brief 查询队列是否处于就绪状态；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \return 队列已就绪返回 true，否则返回 false
 */
bool hs_common_virtio_queue_is_ready_locked(const hs_common_virtio_queue_t *q);
/**
 * \brief 查询队列是否处于 QueueReset 进行中状态；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \return 队列处于 QueueReset 进行中返回 true，否则返回 false
 */
bool hs_common_virtio_queue_is_resetting_locked(const hs_common_virtio_queue_t *q);
/**
 * \brief 查询队列是否无可用描述符链；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \return 无可用缓冲/未就绪时返回 true，否则返回 false
 */
bool hs_common_virtio_queue_is_empty_locked(hs_common_virtio_queue_t *q);

/**
 * \brief 统计队列可用缓冲数量并受 max_count 限制；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param max_count 最多统计的可用缓冲数量
 * \param count 输出可用缓冲数量，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK 并写入数量；未就绪返回 ERR_STATE，畸形环返回 ERR_DESC/ERR_RANGE/ERR_IO
 */
hs_common_virtio_error_t hs_common_virtio_queue_avail_count_locked(
        hs_common_virtio_queue_t *q, uint32_t max_count, uint32_t *count);
/**
 * \brief 查询队列是否存在至少一条可用缓冲链；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param has 输出是否存在可用缓冲，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK 并写入是否存在可用缓冲；状态非法或解析失败返回对应错误码
 */
hs_common_virtio_error_t hs_common_virtio_queue_has_avail_locked(
        hs_common_virtio_queue_t *q, bool *has);

/**
 * \brief 初始化队列 peek 游标并记录当前读取状态；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param cursor peek 游标指针，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_queue_peek_begin_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor);
/**
 * \brief 按 peek 游标预解析下一条可用链（不修改队列字段）；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param cursor peek 游标指针，不可为空
 * \param chain 输出解析到的链结构，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 * \note 先确认存在可用链再检查暂定 inuse 容量；无可用链返回 ERR_EMPTY 且不破环。
 */
hs_common_virtio_error_t hs_common_virtio_queue_peek_next_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor,
        hs_common_virtio_chain_t *chain);
/**
 * \brief 提交 peek 游标中暂定的队列消费进度；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param cursor peek 游标指针，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_queue_peek_commit_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor);
/**
 * \brief 回滚 peek 游标且不改变队列状态；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param cursor peek 游标指针，不可为空
 */
void hs_common_virtio_queue_peek_rollback_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_queue_cursor_t *cursor);

/**
 * \brief 弹出并解析下一条可用描述符链；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param chain 输出解析到的链结构，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 * \note 先判断是否有可用链再检查容量；无可用链返回 ERR_EMPTY 且不破环。
 */
hs_common_virtio_error_t hs_common_virtio_queue_pop_locked(
        hs_common_virtio_queue_t *q, hs_common_virtio_chain_t *chain);
/**
 * \brief 完成单个队列缓冲并写回 used ring；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param completion 完成项指针，不可为空
 * \param notified 输出是否已请求 used 中断，可为 NULL
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_queue_complete_locked(
        hs_common_virtio_queue_t *q, const hs_common_virtio_completion_t *completion,
        bool *notified);
/**
 * \brief 批量完成队列缓冲并原子按组写回 used ring；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param items 完成项数组指针，不可为空
 * \param count 完成项数量（须大于0）
 * \param defer_notify true 时累计通知窗口并延迟判断
 * \param notified 输出是否已请求 used 中断，可为 NULL
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 * \note 全量校验后一次性发布；split 写全部 used 元素后一次更新 used.idx，packed 逆序发布 flags。
 */
hs_common_virtio_error_t hs_common_virtio_queue_complete_batch_locked(
        hs_common_virtio_queue_t *q, const hs_common_virtio_completion_t *items,
        uint32_t count, bool defer_notify, bool *notified);
/**
 * \brief 按通知抑制规则触发 used 缓冲通知并返回是否已请求中断；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \return 已触发 used 中断返回 true；无待通知或被抑制/门控返回 false
 * \note 入口先检查队列就绪/未 broken/未复位/未挂起，不满足时清窗口且不访问 guest 内存。
 */
bool hs_common_virtio_queue_notify_used_locked(hs_common_virtio_queue_t *q);
/**
 * \brief 设置或清除设备侧可用缓冲通知抑制字段；调用者须已持锁，函数不自动加锁
 * \param q 队列实例指针，可为空（为空时安全返回/无操作）
 * \param enable_notify true 允许驱动通知（清除抑制），false 请求抑制
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 * \note split 写 flags/avail_event，packed 写 Device Event Suppression；要求队列 ready。
 */
hs_common_virtio_error_t hs_common_virtio_queue_set_avail_notify_suppress_locked(
        hs_common_virtio_queue_t *q, bool enable_notify);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_QUEUE_H__
