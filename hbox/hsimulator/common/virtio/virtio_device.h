/***************************************************************
 * Name:      virtio_device.h
 * Purpose:   声明virtio设备基类接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_DEVICE_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_DEVICE_H__
#include "virtio_types.h"
#include "virtio_util.h"
#include "virtio_guest_mem.h"
#include "virtio_queue.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_virtio_lock hs_common_virtio_lock_t;

struct hs_common_virtio_lock
{
    void (*lock)(hs_common_virtio_lock_t *lock);
    void (*unlock)(hs_common_virtio_lock_t *lock);
    void *usr;
};

/**
 * \brief 初始化锁结构（清零回调与用户上下文）
 * \param lock 锁结构指针，可为空
 */
void hs_common_virtio_lock_init(hs_common_virtio_lock_t *lock);
/**
 * \brief 设置锁/解锁回调及用户上下文
 * \param lock 锁结构指针，可为空
 * \param lock_cb 加锁回调，可为 NULL
 * \param unlock_cb 解锁回调，可为 NULL
 * \param usr 用户上下文指针，可为 NULL
 */
void hs_common_virtio_lock_set_callbacks(hs_common_virtio_lock_t *lock,
        void (*lock_cb)(hs_common_virtio_lock_t *lock),
        void (*unlock_cb)(hs_common_virtio_lock_t *lock), void *usr);
/**
 * \brief 读取锁/解锁回调
 * \param lock 锁结构指针，可为空
 * \param lock_cb 输出加锁回调指针，可为空
 * \param unlock_cb 输出解锁回调指针，可为空
 */
void hs_common_virtio_lock_get_callbacks(const hs_common_virtio_lock_t *lock,
        void (**lock_cb)(hs_common_virtio_lock_t *lock),
        void (**unlock_cb)(hs_common_virtio_lock_t *lock));
/**
 * \brief 读取锁结构的用户上下文
 * \param lock 锁结构指针，可为空
 * \return 返回保存的用户上下文指针；锁结构为空时返回 NULL
 */
void *hs_common_virtio_lock_get_usr(const hs_common_virtio_lock_t *lock);

typedef struct hs_common_virtio_device hs_common_virtio_device_t;

typedef void (*hs_common_virtio_irq_callback_t)(hs_common_virtio_device_t *dev, bool level);

typedef struct hs_common_virtio_shm_region
{
    uint32_t id;
    uint64_t base;
    uint64_t length;
} hs_common_virtio_shm_region_t;

/**
 * \brief 初始化共享内存区域描述结构（清零所有字段）
 * \param region 共享内存区域描述结构指针，可为空
 */
void hs_common_virtio_shm_region_init(hs_common_virtio_shm_region_t *region);
/**
 * \brief 设置共享内存区域编号、基址与长度
 * \param region 共享内存区域描述结构指针，可为空
 * \param id 共享内存区域 ID
 * \param base 共享内存基址（字节单位）
 * \param length 共享内存长度（字节单位）
 */
void hs_common_virtio_shm_region_set(hs_common_virtio_shm_region_t *region,
        uint32_t id, uint64_t base, uint64_t length);
/**
 * \brief 读取共享内存区域编号、基址与长度
 * \param region 共享内存区域描述结构指针，可为空（为空时输出0）
 * \param id 输出区域 ID，可为空
 * \param base 输出区域基址，可为空
 * \param length 输出区域长度，可为空
 */
void hs_common_virtio_shm_region_get(const hs_common_virtio_shm_region_t *region,
        uint32_t *id, uint64_t *base, uint64_t *length);

typedef enum
{
    HS_COMMON_VIRTIO_SUSPEND_PENDING = 0,
    HS_COMMON_VIRTIO_SUSPEND_READY = 1,
    HS_COMMON_VIRTIO_SUSPEND_FAILED = 2
} hs_common_virtio_suspend_result_t;

typedef struct hs_common_virtio_device_ops
{
    uint8_t device_id;
    uint32_t vendor_id;
    uint32_t supported_versions;
    uint32_t config_size_max;
    uint32_t queue_count_max;
    const uint32_t *queue_max_sizes;
    hs_common_virtio_features_t device_features;
    const hs_common_virtio_shm_region_t *shm_regions;
    uint32_t shm_count;

    hs_common_virtio_error_t (*init)(hs_common_virtio_device_t *dev);
    void (*deinit)(hs_common_virtio_device_t *dev);
    hs_common_virtio_error_t (*get_features)(hs_common_virtio_device_t *dev,
            hs_common_virtio_features_t *out);
    hs_common_virtio_error_t (*validate_features)(hs_common_virtio_device_t *dev,
            const hs_common_virtio_features_t *guest);
    void (*features_commit)(hs_common_virtio_device_t *dev, bool legacy);

    uint32_t (*config_size_get)(hs_common_virtio_device_t *dev);
    bool (*config_read)(hs_common_virtio_device_t *dev, uint32_t offset, uint8_t *buf,
            size_t len, bool legacy_native);
    bool (*config_write)(hs_common_virtio_device_t *dev, uint32_t offset,
            const uint8_t *buf, size_t len, bool legacy_native);

    uint32_t (*queue_size_max_get)(hs_common_virtio_device_t *dev, uint32_t index);
    uint32_t (*queue_role_get)(hs_common_virtio_device_t *dev, uint32_t index);
    bool (*get_shm_region)(hs_common_virtio_device_t *dev,
                           uint32_t shmid, uint64_t *base, uint64_t *length);

    hs_common_virtio_error_t (*queue_notify)(hs_common_virtio_device_t *dev, uint32_t queue_index,
            const hs_common_virtio_notify_data_t *notify);
    hs_common_virtio_error_t (*queue_reset)(hs_common_virtio_device_t *dev, uint32_t queue_index);
    hs_common_virtio_suspend_result_t (*suspend_ready)(hs_common_virtio_device_t *dev, bool suspend);
    void (*reset)(hs_common_virtio_device_t *dev, bool legacy);
    hs_common_virtio_error_t (*loop)(hs_common_virtio_device_t *dev);
} hs_common_virtio_device_ops_t;

/**
 * \brief 初始化设备操作表（清零并设置默认厂商号与支持版本）
 * \param ops 设备操作表指针，可为空（为空时安全返回/无操作）
 */
void hs_common_virtio_device_ops_init(hs_common_virtio_device_ops_t *ops);
/**
 * \brief 设置设备ID、厂商ID与支持的MMIO传输版本掩码
 * \param ops 设备操作表指针，可为空（为空时安全返回/无操作）
 * \param device_id virtio 设备类型 ID
 * \param vendor_id 厂商 ID
 * \param supported_versions 支持的传输版本位掩码
 */
void hs_common_virtio_device_ops_set_identity(hs_common_virtio_device_ops_t *ops,
        uint8_t device_id, uint32_t vendor_id, uint32_t supported_versions);
/**
 * \brief 读取设备ID、厂商ID与支持的MMIO传输版本掩码
 * \param ops 设备操作表指针，可为空（为空时安全返回/无操作）
 * \param device_id 输出设备类型 ID，可为空
 * \param vendor_id 输出厂商 ID，可为空
 * \param supported_versions 输出支持的传输版本位掩码，可为空
 */
void hs_common_virtio_device_ops_get_identity(const hs_common_virtio_device_ops_t *ops,
        uint8_t *device_id, uint32_t *vendor_id, uint32_t *supported_versions);
/**
 * \brief 读取设备ID
 * \param ops 设备操作表指针，可为空（为空时安全返回/无操作）
 * \return 返回设备ID；操作表为空时返回0
 */
uint8_t hs_common_virtio_device_ops_get_device_id(const hs_common_virtio_device_ops_t *ops);
/**
 * \brief 读取厂商ID
 * \param ops 设备操作表指针，可为空（为空时安全返回/无操作）
 * \return 返回厂商ID；操作表为空时返回0
 */
uint32_t hs_common_virtio_device_ops_get_vendor_id(const hs_common_virtio_device_ops_t *ops);
/**
 * \brief 读取支持的MMIO传输版本掩码
 * \param ops 设备操作表指针，可为空（为空时安全返回/无操作）
 * \return 返回支持的传输版本位掩码；操作表为空时返回0
 */
uint32_t hs_common_virtio_device_ops_get_supported_versions(
        const hs_common_virtio_device_ops_t *ops);
/**
 * \brief 设置配置空间上限、队列数量上限与静态队列大小表
 * \param ops 设备操作表指针，可为空（为空时安全返回/无操作）
 * \param config_size_max 配置空间静态上限（字节）
 * \param queue_count_max 静态队列槽数量上限
 * \param queue_max_sizes 可选静态默认队列大小表，可为 NULL（取决于 queue_count_max）
 */
void hs_common_virtio_device_ops_set_capacity(hs_common_virtio_device_ops_t *ops,
        uint32_t config_size_max, uint32_t queue_count_max,
        const uint32_t *queue_max_sizes);
/**
 * \brief 读取配置空间上限、队列数量上限与静态队列大小表
 * \param ops 设备操作表指针，可为空（为空时安全返回/无操作）
 * \param config_size_max 输出配置空间静态上限，可为空
 * \param queue_count_max 输出队列数量上限，可为空
 * \param queue_max_sizes 输出静态队列大小表指针，可为空
 */
void hs_common_virtio_device_ops_get_capacity(const hs_common_virtio_device_ops_t *ops,
        uint32_t *config_size_max, uint32_t *queue_count_max,
        const uint32_t **queue_max_sizes);
/**
 * \brief 设置设备静态提供特性集合
 * \param ops 设备操作表指针，可为空（为空时安全返回/无操作）
 * \param device_features 设备静态提供特性集合，可为 NULL（表示清零）
 */
void hs_common_virtio_device_ops_set_features(hs_common_virtio_device_ops_t *ops,
        const hs_common_virtio_features_t *device_features);
/**
 * \brief 读取设备静态提供特性集合
 * \param ops 设备操作表指针，可为空（为空时安全返回/无操作）
 * \param device_features 输出设备提供特性集合，可为 NULL
 */
void hs_common_virtio_device_ops_get_features(const hs_common_virtio_device_ops_t *ops,
        hs_common_virtio_features_t *device_features);
/**
 * \brief 设置静态共享内存区域表、区域数量与动态查询回调
 * \param ops 设备操作表指针，可为空（为空时安全返回/无操作）
 * \param regions 静态共享内存区域表，可为 NULL
 * \param count 静态共享内存区域数量
 * \param get_shm_region 动态共享内存查询回调，可为 NULL
 */
void hs_common_virtio_device_ops_set_shm(hs_common_virtio_device_ops_t *ops,
        const hs_common_virtio_shm_region_t *regions, uint32_t count,
        bool (*get_shm_region)(hs_common_virtio_device_t *dev, uint32_t shmid,
                uint64_t *base, uint64_t *length));
/**
 * \brief 读取静态共享内存区域表、区域数量与动态查询回调
 * \param ops 设备操作表指针，可为空（为空时安全返回/无操作）
 * \param regions 输出静态共享内存区域表指针，可为空
 * \param count 输出静态共享内存区域数量，可为空
 * \param get_shm_region 输出动态查询回调指针，可为空
 */
void hs_common_virtio_device_ops_get_shm(const hs_common_virtio_device_ops_t *ops,
        const hs_common_virtio_shm_region_t **regions, uint32_t *count,
        bool (**get_shm_region)(hs_common_virtio_device_t *dev, uint32_t shmid,
                uint64_t *base, uint64_t *length));
/**
 * \brief 设置设备生命周期回调（init/deinit/reset/loop/suspend_ready）
 * \param ops 设备操作表指针，可为空（为空时安全返回/无操作）
 * \param init 设备初始化回调，可为 NULL
 * \param deinit 设备注销回调，可为 NULL
 * \param reset 设备复位回调，可为 NULL
 * \param loop 设备后台推进回调，可为 NULL
 * \param suspend_ready 挂起/恢复就绪回调，可为 NULL
 */
void hs_common_virtio_device_ops_set_lifecycle_callbacks(hs_common_virtio_device_ops_t *ops,
        hs_common_virtio_error_t (*init)(hs_common_virtio_device_t *dev),
        void (*deinit)(hs_common_virtio_device_t *dev),
        void (*reset)(hs_common_virtio_device_t *dev, bool legacy),
        hs_common_virtio_error_t (*loop)(hs_common_virtio_device_t *dev),
        hs_common_virtio_suspend_result_t (*suspend_ready)(hs_common_virtio_device_t *dev,
                bool suspend));
/**
 * \brief 设置特性协商回调（get/validate/commit）
 * \param ops 设备操作表指针，可为空（为空时安全返回/无操作）
 * \param get_features 主机特性获取回调，可为 NULL
 * \param validate_features 驱动协商特性校验回调，可为 NULL
 * \param features_commit 特性提交回调，可为 NULL
 */
void hs_common_virtio_device_ops_set_feature_callbacks(hs_common_virtio_device_ops_t *ops,
        hs_common_virtio_error_t (*get_features)(hs_common_virtio_device_t *dev,
                hs_common_virtio_features_t *out),
        hs_common_virtio_error_t (*validate_features)(hs_common_virtio_device_t *dev,
                const hs_common_virtio_features_t *guest),
        void (*features_commit)(hs_common_virtio_device_t *dev, bool legacy));
/**
 * \brief 设置配置空间回调（size_get/read/write）
 * \param ops 设备操作表指针，可为空（为空时安全返回/无操作）
 * \param config_size_get 动态配置空间长度获取回调，可为 NULL
 * \param config_read 配置空间读回调，可为 NULL
 * \param config_write 配置空间写回调，可为 NULL
 */
void hs_common_virtio_device_ops_set_config_callbacks(hs_common_virtio_device_ops_t *ops,
        uint32_t (*config_size_get)(hs_common_virtio_device_t *dev),
        bool (*config_read)(hs_common_virtio_device_t *dev, uint32_t offset,
                uint8_t *buf, size_t len, bool legacy_native),
        bool (*config_write)(hs_common_virtio_device_t *dev, uint32_t offset,
                const uint8_t *buf, size_t len, bool legacy_native));
/**
 * \brief 设置队列回调（size_max/role/notify/reset）
 * \param ops 设备操作表指针，可为空（为空时安全返回/无操作）
 * \param queue_size_max_get 队列最大大小获取回调，可为 NULL
 * \param queue_role_get 队列角色获取回调，可为 NULL
 * \param queue_notify 队列通知回调，可为 NULL
 * \param queue_reset 队列复位回调，可为 NULL
 */
void hs_common_virtio_device_ops_set_queue_callbacks(hs_common_virtio_device_ops_t *ops,
        uint32_t (*queue_size_max_get)(hs_common_virtio_device_t *dev, uint32_t index),
        uint32_t (*queue_role_get)(hs_common_virtio_device_t *dev, uint32_t index),
        hs_common_virtio_error_t (*queue_notify)(hs_common_virtio_device_t *dev,
                uint32_t queue_index, const hs_common_virtio_notify_data_t *notify),
        hs_common_virtio_error_t (*queue_reset)(hs_common_virtio_device_t *dev,
                uint32_t queue_index));

typedef struct hs_common_virtio_device_config
{
    const hs_common_virtio_device_ops_t *ops;
    void *usr;
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_device_config_t;

/**
 * \brief 初始化设备配置结构（清零并默认 transport_version=3）
 * \param cfg 设备配置结构指针，可为空（为空时安全返回/无操作）
 */
void hs_common_virtio_device_config_init(hs_common_virtio_device_config_t *cfg);
/**
 * \brief 设置设备操作表与设备用户上下文
 * \param cfg 设备配置结构指针，可为空（为空时安全返回/无操作）
 * \param ops 设备操作表指针，可为 NULL
 * \param usr 设备用户上下文指针，可为 NULL
 */
void hs_common_virtio_device_config_set_ops(hs_common_virtio_device_config_t *cfg,
        const hs_common_virtio_device_ops_t *ops, void *usr);
/**
 * \brief 设置 guest 内存、锁与中断相关 I/O 配置
 * \param cfg 设备配置结构指针，可为空（为空时安全返回/无操作）
 * \param mem guest 内存访问结构指针；为 NULL 时清零配置中的 mem
 * \param lock 锁结构指针；为 NULL 时清零配置中的 lock
 * \param irq 中断回调指针，可为 NULL
 * \param irq_usr 中断回调用户上下文，可为 NULL
 */
void hs_common_virtio_device_config_set_io(hs_common_virtio_device_config_t *cfg,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/**
 * \brief 设置设备传输版本号（1/2/3）
 * \param cfg 设备配置结构指针，可为空（为空时安全返回/无操作）
 * \param version 传输版本号（1/2/3）
 */
void hs_common_virtio_device_config_set_transport_version(
        hs_common_virtio_device_config_t *cfg, uint32_t version);
/**
 * \brief 读取设备操作表指针
 * \param cfg 设备配置结构指针，可为空（为空时安全返回/无操作）
 * \return 返回设备操作表指针；配置为空时返回 NULL
 */
const hs_common_virtio_device_ops_t *hs_common_virtio_device_config_get_ops(
        const hs_common_virtio_device_config_t *cfg);
/**
 * \brief 读取设备用户上下文指针
 * \param cfg 设备配置结构指针，可为空（为空时安全返回/无操作）
 * \return 返回设备用户上下文指针；配置为空时返回 NULL
 */
void *hs_common_virtio_device_config_get_usr(
        const hs_common_virtio_device_config_t *cfg);
/**
 * \brief 读取 guest 内存、锁与中断相关 I/O 配置
 * \param cfg 设备配置结构指针，可为空（为空时安全返回/无操作）
 * \param mem 输出 guest 内存结构，可为空
 * \param lock 输出锁结构，可为空
 * \param irq 输出中断回调指针，可为空
 * \param irq_usr 输出中断回调用户上下文，可为空
 */
void hs_common_virtio_device_config_get_io(const hs_common_virtio_device_config_t *cfg,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/**
 * \brief 读取设备传输版本号
 * \param cfg 设备配置结构指针，可为空（为空时安全返回/无操作）
 * \return 返回配置结构中的传输版本号；配置为空时返回0
 */
uint32_t hs_common_virtio_device_config_get_transport_version(
        const hs_common_virtio_device_config_t *cfg);

struct hs_common_virtio_device
{
    const hs_common_virtio_device_ops_t *ops;
    void *usr;
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;

    uint8_t device_id;
    uint32_t vendor_id;
    uint32_t transport_version;
    uint32_t config_size_max;
    uint32_t queue_count_max;
    uint32_t config_generation;
    uint8_t status;
    uint32_t isr;
    hs_common_virtio_features_t host_features;
    hs_common_virtio_features_t guest_features;
    hs_common_virtio_queue_t queues[HS_COMMON_VIRTIO_QUEUE_MAX];

    struct
    {
        uint32_t initialized       : 1;
        uint32_t ops_init_called   : 1;
        uint32_t features_ok       : 1;
        uint32_t resetting         : 1;
        uint32_t suspended         : 1;
        uint32_t suspend_pending   : 1;
        uint32_t resume_pending    : 1;
        uint32_t irq_line          : 1;
        uint32_t irq_dirty         : 1;
        uint32_t legacy            : 1;
        uint32_t transport_bound   : 1;
    } flags;
};

/**
 * \brief 获取设备基类结构体占用的字节大小
 * \return 返回设备基类结构体字节大小
 */
size_t hs_common_virtio_device_get_size(void);
/**
 * \brief 校验配置并初始化设备基类及其队列与特性集合
 * \param dev 设备实例指针，不可为空
 * \param cfg 设备配置结构指针，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数非法返回 ERR_INVALID_ARG，版本不支持返回 ERR_NOT_SUPPORTED，失败时设备未初始化
 */
hs_common_virtio_error_t hs_common_virtio_device_init(hs_common_virtio_device_t *dev,
        const hs_common_virtio_device_config_t *cfg);
/**
 * \brief 注销设备基类并在已初始化时调用一次设备 deinit 回调
 * \param dev 设备实例指针，可为空（为空时无操作）
 */
void hs_common_virtio_device_deinit(hs_common_virtio_device_t *dev);
/**
 * \brief 获取设备锁（未配置锁回调时为空操作）
 * \param dev 设备实例指针，可为空（为空时无操作）
 */
void hs_common_virtio_device_lock(hs_common_virtio_device_t *dev);
/**
 * \brief 释放设备锁（未配置锁回调时为空操作）
 * \param dev 设备实例指针，可为空（为空时无操作）
 */
void hs_common_virtio_device_unlock(hs_common_virtio_device_t *dev);

/**
 * \brief 计算并保存设备提供特性集合（按传输版本过滤）；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；失败返回对应 hs_common_virtio_error_t 错误码
 */
hs_common_virtio_error_t hs_common_virtio_device_features_calc_locked(
        hs_common_virtio_device_t *dev);

/**
 * \brief 读取设备传输版本号
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 返回传输版本号（1/2/3）；设备为空时返回0
 * \note 无后缀公共入口会自行加锁并在解锁后刷新中断。
 */
uint32_t hs_common_virtio_device_transport_version_get(const hs_common_virtio_device_t *dev);
/**
 * \brief 读取设备传输版本号；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 返回传输版本号（1/2/3）；设备为空时返回0
 * \note 无后缀公共入口会自行加锁并在解锁后刷新中断。
 */
uint32_t hs_common_virtio_device_transport_version_get_locked(const hs_common_virtio_device_t *dev);
/**
 * \brief 查询设备是否使用 legacy MMIO Version 1
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 使用 legacy 传输时返回 true，否则返回 false
 */
bool hs_common_virtio_device_is_legacy(const hs_common_virtio_device_t *dev);
/**
 * \brief 查询设备是否使用 legacy MMIO Version 1；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 使用 legacy 传输时返回 true，否则返回 false
 */
bool hs_common_virtio_device_is_legacy_locked(const hs_common_virtio_device_t *dev);
/**
 * \brief 查询现代设备是否已接受 FEATURES_OK
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 现代设备已接受 FEATURES_OK 返回 true，否则返回 false
 */
bool hs_common_virtio_device_features_ok(const hs_common_virtio_device_t *dev);
/**
 * \brief 查询现代设备是否已接受 FEATURES_OK；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 现代设备已接受 FEATURES_OK 返回 true，否则返回 false
 */
bool hs_common_virtio_device_features_ok_locked(const hs_common_virtio_device_t *dev);
/**
 * \brief 查询设备特性协商是否完成（legacy 恒为已协商）
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 特性协商已完成（含 legacy）返回 true，否则返回 false
 */
bool hs_common_virtio_device_features_negotiated(const hs_common_virtio_device_t *dev);
/**
 * \brief 查询设备特性协商是否完成（legacy 恒为已协商）；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 特性协商已完成（含 legacy）返回 true，否则返回 false
 */
bool hs_common_virtio_device_features_negotiated_locked(const hs_common_virtio_device_t *dev);
/**
 * \brief 查询指定特性位是否已由驱动协商
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param bit 特性位序号（0..127）
 * \return 指定特性位已协商返回 true，否则返回 false
 */
bool hs_common_virtio_device_feature_negotiated(const hs_common_virtio_device_t *dev, uint32_t bit);
/**
 * \brief 查询指定特性位是否已由驱动协商；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param bit 特性位序号（0..127）
 * \return 指定特性位已协商返回 true，否则返回 false
 */
bool hs_common_virtio_device_feature_negotiated_locked(
        const hs_common_virtio_device_t *dev, uint32_t bit);
/**
 * \brief 读取设备主机提供特性集合指针
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 返回主机提供特性集合指针；设备为空时返回 NULL
 */
const hs_common_virtio_features_t *hs_common_virtio_device_host_features_get(
        const hs_common_virtio_device_t *dev);
/**
 * \brief 读取设备主机提供特性集合指针；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 返回主机提供特性集合指针；设备为空时返回 NULL
 */
const hs_common_virtio_features_t *hs_common_virtio_device_host_features_get_locked(
        const hs_common_virtio_device_t *dev);
/**
 * \brief 读取驱动协商特性集合指针
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 返回驱动协商特性集合指针；设备为空时返回 NULL
 */
const hs_common_virtio_features_t *hs_common_virtio_device_guest_features_get(
        const hs_common_virtio_device_t *dev);
/**
 * \brief 读取驱动协商特性集合指针；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 返回驱动协商特性集合指针；设备为空时返回 NULL
 */
const hs_common_virtio_features_t *hs_common_virtio_device_guest_features_get_locked(
        const hs_common_virtio_device_t *dev);
/**
 * \brief 按特性字选择器读取主机提供特性字
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param sel 特性字选择器（0..3）
 * \return 返回所选中特性字；设备为空或选择器>=4 时返回0
 */
uint32_t hs_common_virtio_device_host_features_read(
        const hs_common_virtio_device_t *dev, uint32_t sel);
/**
 * \brief 按特性字选择器读取主机提供特性字；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param sel 特性字选择器（0..3）
 * \return 返回所选中特性字；设备为空或选择器>=4 时返回0
 */
uint32_t hs_common_virtio_device_host_features_read_locked(
        const hs_common_virtio_device_t *dev, uint32_t sel);
/**
 * \brief 在协商开始前重算主机提供特性并刷新队列
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；已开始协商返回 ERR_STATE，特性回调失败返回对应错误码
 */
hs_common_virtio_error_t hs_common_virtio_device_host_features_refresh(
        hs_common_virtio_device_t *dev);
/**
 * \brief 在协商开始前重算主机提供特性并刷新队列；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；已开始协商返回 ERR_STATE，特性回调失败返回对应错误码
 */
hs_common_virtio_error_t hs_common_virtio_device_host_features_refresh_locked(
        hs_common_virtio_device_t *dev);
/**
 * \brief 写入指定特性字的驱动特性集合（FEATURES_OK 后忽略）
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param sel 特性字选择器（0..3）
 * \param value 待写入的32位特性字值
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数/状态非法返回对应错误码
 */
hs_common_virtio_error_t hs_common_virtio_device_driver_features_write(
        hs_common_virtio_device_t *dev, uint32_t sel, uint32_t value);
/**
 * \brief 写入指定特性字的驱动特性集合（FEATURES_OK 后忽略）；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param sel 特性字选择器（0..3）
 * \param value 待写入的32位特性字值
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数/状态非法返回对应错误码
 */
hs_common_virtio_error_t hs_common_virtio_device_driver_features_write_locked(
        hs_common_virtio_device_t *dev, uint32_t sel, uint32_t value);

/**
 * \brief 读取设备状态寄存器值
 * \param dev 设备实例指针，可为空（为空时返回0）
 * \return 返回设备状态寄存器值
 */
uint8_t hs_common_virtio_device_status_get(hs_common_virtio_device_t *dev);
/**
 * \brief 读取设备状态寄存器值；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时返回0）
 * \return 返回设备状态寄存器值
 */
uint8_t hs_common_virtio_device_status_get_locked(const hs_common_virtio_device_t *dev);
/**
 * \brief 写入设备状态寄存器并推进状态机或触发复位
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param value 写入的状态字节（0 触发复位）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；FEATURES_OK 校验失败返回 ERR_BAD_FEATURES；状态非法返回 ERR_STATE
 * \note 写入 0 触发设备复位；现代设备请求 FEATURES_OK 时校验协商特性子集。
 */
hs_common_virtio_error_t hs_common_virtio_device_status_write(
        hs_common_virtio_device_t *dev, uint8_t value);
/**
 * \brief 写入设备状态寄存器并推进状态机或触发复位；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param value 写入的状态字节（0 触发复位）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；FEATURES_OK 校验失败返回 ERR_BAD_FEATURES；状态非法返回 ERR_STATE
 * \note 写入 0 触发设备复位；现代设备请求 FEATURES_OK 时校验协商特性子集。
 */
hs_common_virtio_error_t hs_common_virtio_device_status_write_locked(
        hs_common_virtio_device_t *dev, uint8_t value);
/**
 * \brief 查询设备当前是否允许消费队列与处理请求；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 允许处理队列与请求返回 true，否则返回 false
 */
bool hs_common_virtio_device_can_process_locked(const hs_common_virtio_device_t *dev);
/**
 * \brief 查询设备是否处于挂起状态；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 处于挂起状态返回 true，否则返回 false
 */
bool hs_common_virtio_device_suspended_locked(const hs_common_virtio_device_t *dev);
/**
 * \brief 查询设备是否处于挂起等待完成状态；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 处于挂起等待状态返回 true，否则返回 false
 */
bool hs_common_virtio_device_suspend_pending_locked(const hs_common_virtio_device_t *dev);
/**
 * \brief 查询设备是否处于恢复等待完成状态；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 处于恢复等待状态返回 true，否则返回 false
 */
bool hs_common_virtio_device_resume_pending_locked(const hs_common_virtio_device_t *dev);
/**
 * \brief 查询设备是否处于异步复位进行中状态；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 处于复位进行中状态返回 true，否则返回 false
 */
bool hs_common_virtio_device_resetting_locked(const hs_common_virtio_device_t *dev);
/**
 * \brief 查询当前是否允许更新可见配置与配置代次；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 允许更新可见配置返回 true，否则返回 false
 */
bool hs_common_virtio_device_config_update_allowed_locked(const hs_common_virtio_device_t *dev);
/**
 * \brief 查询设备是否处于挂起状态
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 处于挂起状态返回 true，否则返回 false
 */
bool hs_common_virtio_device_suspended(const hs_common_virtio_device_t *dev);
/**
 * \brief 查询设备是否处于挂起等待完成状态
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 处于挂起等待状态返回 true，否则返回 false
 */
bool hs_common_virtio_device_suspend_pending(const hs_common_virtio_device_t *dev);
/**
 * \brief 查询设备是否处于恢复等待完成状态
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 处于恢复等待状态返回 true，否则返回 false
 */
bool hs_common_virtio_device_resume_pending(const hs_common_virtio_device_t *dev);
/**
 * \brief 查询设备是否处于异步复位进行中状态
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 处于复位进行中状态返回 true，否则返回 false
 */
bool hs_common_virtio_device_resetting(const hs_common_virtio_device_t *dev);
/**
 * \brief 查询当前是否允许更新可见配置与配置代次
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 允许更新可见配置返回 true，否则返回 false
 */
bool hs_common_virtio_device_config_update_allowed(const hs_common_virtio_device_t *dev);
/**
 * \brief 开始复位流程（停止队列并清除中断与挂起 pending）
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；设备为空或未初始化返回对应错误码
 * \note 仅置复位中标志并停止队列；最终复位由 reset 或传输层 loop 完成。
 */
hs_common_virtio_error_t hs_common_virtio_device_begin_reset(hs_common_virtio_device_t *dev);
/**
 * \brief 开始复位流程（停止队列并清除中断与挂起 pending）；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；设备为空或未初始化返回对应错误码
 * \note 仅置复位中标志并停止队列；最终复位由 reset 或传输层 loop 完成。
 */
hs_common_virtio_error_t hs_common_virtio_device_begin_reset_locked(hs_common_virtio_device_t *dev);
/**
 * \brief 同步完成设备完整复位并递增配置代次
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；设备为空或未初始化返回对应错误码
 * \note 同步执行 ops.reset、清队列/特性/状态并递增 ConfigGeneration。
 */
hs_common_virtio_error_t hs_common_virtio_device_reset(hs_common_virtio_device_t *dev);
/**
 * \brief 同步完成设备完整复位并递增配置代次；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；设备为空或未初始化返回对应错误码
 * \note 同步执行 ops.reset、清队列/特性/状态并递增 ConfigGeneration。
 */
hs_common_virtio_error_t hs_common_virtio_device_reset_locked(hs_common_virtio_device_t *dev);
/**
 * \brief 置位 DEVICE_NEEDS_RESET 并按条件递增配置代次与通知
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；设备为空/未初始化返回对应错误码
 * \note 幂等：已置位 DEVICE_NEEDS_RESET 时不重复递增 generation/通知。
 */
hs_common_virtio_error_t hs_common_virtio_device_needs_reset(hs_common_virtio_device_t *dev);
/**
 * \brief 置位 DEVICE_NEEDS_RESET 并按条件递增配置代次与通知；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；设备为空/未初始化返回对应错误码
 * \note 幂等：已置位 DEVICE_NEEDS_RESET 时不重复递增 generation/通知。
 * \note 幂等：已置位 DEVICE_NEEDS_RESET 时不重复递增 generation/通知。
 */
hs_common_virtio_error_t hs_common_virtio_device_needs_reset_locked(hs_common_virtio_device_t *dev);
/**
 * \brief 将队列标记 broken 并触发设备 NEEDS_RESET；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param queue 出错的队列指针，可为 NULL（仅置设备状态）
 * \note 置队列 broken 并置位设备 DEVICE_NEEDS_RESET（DRIVER_OK 已置位时递增 generation 并置 isr bit1）。
 */
void hs_common_virtio_device_queue_error_locked(hs_common_virtio_device_t *dev,
        hs_common_virtio_queue_t *queue);

/**
 * \brief 读取当前配置空间字节长度
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 返回动态配置空间长度；设备为空时返回0
 */
uint32_t hs_common_virtio_device_config_size_get(const hs_common_virtio_device_t *dev);
/**
 * \brief 读取当前配置空间字节长度；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 返回动态配置空间长度；设备为空时返回0
 */
uint32_t hs_common_virtio_device_config_size_get_locked(const hs_common_virtio_device_t *dev);
/**
 * \brief 读取设备配置空间（宽度为1/2/4字节）
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param offset 配置空间内偏移（字节单位）
 * \param buf 输出配置数据缓冲，至少 len 字节，不可为空
 * \param len 读取长度（字节，仅支持1/2/4）
 * \param legacy_native true 使用 legacy guest native 端序，false 使用小端端序
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数/范围非法返回 ERR_INVALID_ARG/ERR_RANGE，回调缺失或失败返回 ERR_NOT_SUPPORTED
 */
hs_common_virtio_error_t hs_common_virtio_device_config_read(hs_common_virtio_device_t *dev,
        uint32_t offset, uint8_t *buf, size_t len, bool legacy_native);
/**
 * \brief 读取设备配置空间（宽度为1/2/4字节）；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param offset 配置空间内偏移（字节单位）
 * \param buf 输出配置数据缓冲，至少 len 字节，不可为空
 * \param len 读取长度（字节，仅支持1/2/4）
 * \param legacy_native true 使用 legacy guest native 端序，false 使用小端端序
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数/范围非法返回 ERR_INVALID_ARG/ERR_RANGE，回调缺失或失败返回 ERR_NOT_SUPPORTED
 */
hs_common_virtio_error_t hs_common_virtio_device_config_read_locked(hs_common_virtio_device_t *dev,
        uint32_t offset, uint8_t *buf, size_t len, bool legacy_native);
/**
 * \brief 写入设备配置空间（宽度为1/2/4字节）
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param offset 配置空间内偏移（字节单位）
 * \param buf 输入配置数据缓冲，至少 len 字节，不可为空
 * \param len 写入长度（字节，仅支持1/2/4）
 * \param legacy_native true 使用 legacy guest native 端序，false 使用小端端序
 * \return 成功返回 HS_COMMON_VIRTIO_OK；挂起/复位返回 ERR_STATE，参数/范围非法返回 ERR_INVALID_ARG/ERR_RANGE，回调缺失或失败返回 ERR_NOT_SUPPORTED
 */
hs_common_virtio_error_t hs_common_virtio_device_config_write(hs_common_virtio_device_t *dev,
        uint32_t offset, const uint8_t *buf, size_t len, bool legacy_native);
/**
 * \brief 写入设备配置空间（宽度为1/2/4字节）；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param offset 配置空间内偏移（字节单位）
 * \param buf 输入配置数据缓冲，至少 len 字节，不可为空
 * \param len 写入长度（字节，仅支持1/2/4）
 * \param legacy_native true 使用 legacy guest native 端序，false 使用小端端序
 * \return 成功返回 HS_COMMON_VIRTIO_OK；挂起/复位返回 ERR_STATE，参数/范围非法返回 ERR_INVALID_ARG/ERR_RANGE，回调缺失或失败返回 ERR_NOT_SUPPORTED
 */
hs_common_virtio_error_t hs_common_virtio_device_config_write_locked(hs_common_virtio_device_t *dev,
        uint32_t offset, const uint8_t *buf, size_t len, bool legacy_native);
/**
 * \brief 读取配置代次计数器
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 返回配置代次计数器值
 */
uint32_t hs_common_virtio_device_config_generation_get(const hs_common_virtio_device_t *dev);
/**
 * \brief 读取配置代次计数器；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 返回配置代次计数器值
 */
uint32_t hs_common_virtio_device_config_generation_get_locked(const hs_common_virtio_device_t *dev);
/**
 * \brief 静默递增配置代次计数器；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；挂起/复位等状态禁止更新时返回 ERR_STATE
 * \note 静默递增 generation，不置 ISR。
 */
hs_common_virtio_error_t hs_common_virtio_device_config_generation_bump_locked(
        hs_common_virtio_device_t *dev);
/**
 * \brief 静默递增配置代次计数器
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；挂起/复位等状态禁止更新时返回 ERR_STATE
 * \note 静默递增 generation，不置 ISR。
 */
hs_common_virtio_error_t hs_common_virtio_device_config_generation_bump(
        hs_common_virtio_device_t *dev);
/**
 * \brief 递增配置代次并按需触发配置变更中断；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针
 * \param notify 是否允许触发配置变更中断
 * \return 成功返回 HS_COMMON_VIRTIO_OK；挂起/复位等状态禁止更新时返回 ERR_STATE
 * \note 仅在允许更新配置时递增 generation；DRIVER_OK 已置位且 notify=true 时置 isr bit1。
 */
hs_common_virtio_error_t hs_common_virtio_device_config_changed_locked(
        hs_common_virtio_device_t *dev, bool notify);
/**
 * \brief 递增配置代次并按 notify 参数决定是否触发中断
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param notify true 时在 DRIVER_OK 下触发配置变更中断位
 * \return 成功返回 HS_COMMON_VIRTIO_OK；挂起/复位等状态禁止更新时返回 ERR_STATE
 */
hs_common_virtio_error_t hs_common_virtio_device_config_changed_ex(
        hs_common_virtio_device_t *dev, bool notify);
/**
 * \brief 递增配置代次并按需触发配置变更中断
 * \param dev 设备实例指针
 * \return 成功返回 HS_COMMON_VIRTIO_OK；挂起/复位等状态禁止更新时返回 ERR_STATE
 * \note 仅在允许更新配置时递增 generation；DRIVER_OK 已置位且 notify=true 时置 isr bit1。
 */
hs_common_virtio_error_t hs_common_virtio_device_config_changed(
        hs_common_virtio_device_t *dev);

/**
 * \brief 读取中断状态位图（bit0 used、bit1 config）
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 返回中断状态位图（仅低2位有效）
 */
uint32_t hs_common_virtio_device_interrupt_status_get(hs_common_virtio_device_t *dev);
/**
 * \brief 读取中断状态位图（bit0 used、bit1 config）；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 返回中断状态位图（仅低2位有效）
 */
uint32_t hs_common_virtio_device_interrupt_status_get_locked(
        const hs_common_virtio_device_t *dev);
/**
 * \brief 按位清除中断状态并刷新中断线
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param mask 待清除的中断状态位掩码（仅低2位有效）
 */
void hs_common_virtio_device_interrupt_ack(hs_common_virtio_device_t *dev, uint32_t mask);
/**
 * \brief 按位清除中断状态并刷新中断线；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param mask 待清除的中断状态位掩码（仅低2位有效）
 */
void hs_common_virtio_device_interrupt_ack_locked(hs_common_virtio_device_t *dev, uint32_t mask);
/**
 * \brief 置位中断状态位（bit0 used、bit1 config）；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param bits 待置位的中断状态位（bit0 used、bit1 config）
 */
void hs_common_virtio_device_interrupt_raise_locked(hs_common_virtio_device_t *dev, uint32_t bits);
/**
 * \brief 在锁内比较并更新中断线快照，输出是否变化及电平；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param changed 输出中断线电平是否发生变化，可为 NULL
 * \param level 输出当前中断线电平，可为 NULL
 */
void hs_common_virtio_device_irq_flush_prepare_locked(hs_common_virtio_device_t *dev,
        bool *changed, bool *level);
/**
 * \brief 在锁内准备中断快照并在解锁后触发线电平回调
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 */
void hs_common_virtio_device_irq_flush(hs_common_virtio_device_t *dev);

/**
 * \brief 刷新设备全部队列的容量、角色与格式属性
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 */
void hs_common_virtio_device_queues_refresh(hs_common_virtio_device_t *dev);
/**
 * \brief 刷新设备全部队列的容量、角色与格式属性；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 */
void hs_common_virtio_device_queues_refresh_locked(hs_common_virtio_device_t *dev);
/**
 * \brief 刷新指定队列的容量、角色与格式属性
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param index 队列索引
 */
void hs_common_virtio_device_queue_refresh(hs_common_virtio_device_t *dev, uint32_t index);
/**
 * \brief 刷新指定队列的容量、角色与格式属性；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param index 队列索引
 */
void hs_common_virtio_device_queue_refresh_locked(hs_common_virtio_device_t *dev, uint32_t index);
/**
 * \brief 按索引获取设备队列指针
 * \param dev 设备实例指针，不可为空
 * \param index 队列索引
 * \return 返回队列指针；设备为空、索引非法或队列不可用时返回 NULL
 */
hs_common_virtio_queue_t *hs_common_virtio_device_queue_get(
        hs_common_virtio_device_t *dev, uint32_t index);
/**
 * \brief 刷新并读取指定队列的最大可配置大小；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param index 队列索引
 * \return 返回刷新后的队列最大大小；不可用或非法索引返回0
 */
uint32_t hs_common_virtio_device_queue_size_max_locked(
        hs_common_virtio_device_t *dev, uint32_t index);
/**
 * \brief 刷新并读取指定队列的角色值；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \param index 队列索引
 * \return 返回刷新后的队列角色值；不可用或非法索引返回0
 */
uint32_t hs_common_virtio_device_queue_role_locked(
        const hs_common_virtio_device_t *dev, uint32_t index);
/**
 * \brief 按 QueueNotify 通知规则解析并分发到设备队列回调；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，不可为空
 * \param raw QueueNotify 写入的32位原始数据
 * \note 仅在设备可处理且队列 ready 时调用设备 queue_notify 回调；回调错误将队列标记 broken。
 */
void hs_common_virtio_device_queue_notify_locked(
        hs_common_virtio_device_t *dev, uint32_t raw);

/**
 * \brief 驱动一次设备后台循环与挂起/恢复轮询
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 后台循环及挂起/恢复轮询成功返回 HS_COMMON_VIRTIO_OK；复位中或设备回调失败返回对应错误码
 * \note 按设备状态调用 ops.loop，并轮询挂起/恢复条件。
 */
hs_common_virtio_error_t hs_common_virtio_device_loop(hs_common_virtio_device_t *dev);
/**
 * \brief 驱动一次设备后台循环与挂起/恢复轮询；调用者须已持锁，函数不自动加锁
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \return 后台循环及挂起/恢复轮询成功返回 HS_COMMON_VIRTIO_OK；复位中或设备回调失败返回对应错误码
 * \note 按设备状态调用 ops.loop，并轮询挂起/恢复条件。
 */
hs_common_virtio_error_t hs_common_virtio_device_loop_locked(hs_common_virtio_device_t *dev);

/**
 * \brief 持锁状态下生成中断快照、解锁并按电平变化回调中断
 * \param dev 设备实例指针，可为空（为空时安全返回默认值/无操作）
 * \note 调用者须已持设备锁；函数内完成中断快照、解锁并在锁外按变化回调 irq。
 */
static inline void hs_common_virtio_device_unlock_and_flush(hs_common_virtio_device_t *dev)
{
    bool changed = false;
    bool level = false;
    hs_common_virtio_device_irq_flush_prepare_locked(dev, &changed, &level);
    hs_common_virtio_device_unlock(dev);
    if(changed && dev != NULL && dev->irq != NULL)
    {
        dev->irq(dev, level);
    }
}

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_DEVICE_H__
