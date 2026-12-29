/***************************************************************
 * Name:      virtio_input.h
 * Purpose:   声明virtio-input设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_INPUT_H__
#define __HS_COMMON_VIRTIO_DEVICE_INPUT_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_INPUT_MAX_CFG_ENTRIES
#define HS_COMMON_VIRTIO_INPUT_MAX_CFG_ENTRIES 32u
#endif
#ifndef HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE
#define HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE 32u
#endif
#ifndef HS_COMMON_VIRTIO_INPUT_EVENT_QUEUE_SIZE
#define HS_COMMON_VIRTIO_INPUT_EVENT_QUEUE_SIZE 16u
#endif
#ifndef HS_COMMON_VIRTIO_INPUT_STATUS_QUEUE_SIZE
#define HS_COMMON_VIRTIO_INPUT_STATUS_QUEUE_SIZE 16u
#endif

#define HS_COMMON_VIRTIO_INPUT_ROLE_EVENT 1u
#define HS_COMMON_VIRTIO_INPUT_ROLE_STATUS 2u

#define HS_COMMON_VIRTIO_INPUT_CFG_UNSET 0x00u
#define HS_COMMON_VIRTIO_INPUT_CFG_ID_NAME 0x01u
#define HS_COMMON_VIRTIO_INPUT_CFG_ID_SERIAL 0x02u
#define HS_COMMON_VIRTIO_INPUT_CFG_ID_DEVIDS 0x03u
#define HS_COMMON_VIRTIO_INPUT_CFG_PROP_BITS 0x10u
#define HS_COMMON_VIRTIO_INPUT_CFG_EV_BITS 0x11u
#define HS_COMMON_VIRTIO_INPUT_CFG_ABS_INFO 0x12u

#define HS_COMMON_VIRTIO_INPUT_EV_SYN 0x00u
#define HS_COMMON_VIRTIO_INPUT_SYN_REPORT 0x00u
#define HS_COMMON_VIRTIO_INPUT_EVENT_SIZE 8u
#define HS_COMMON_VIRTIO_INPUT_CONFIG_SIZE 136u

typedef struct hs_common_virtio_input_event
{
    uint16_t type;
    uint16_t code;
    uint32_t value;
} hs_common_virtio_input_event_t;

typedef struct hs_common_virtio_input_cfg_entry
{
    uint8_t select;
    uint8_t subsel;
    uint8_t size;
    uint8_t data[128];
} hs_common_virtio_input_cfg_entry_t;

typedef struct hs_common_virtio_input_t hs_common_virtio_input_t;

typedef struct hs_common_virtio_input_params
{
    const hs_common_virtio_input_cfg_entry_t *entries;
    uint32_t entry_count;
} hs_common_virtio_input_params_t;

typedef struct hs_common_virtio_input_backend
{
    void *usr;
    hs_common_virtio_input_params_t params;
    void (*status)(hs_common_virtio_input_t *dev, const hs_common_virtio_input_event_t *ev);
    void (*active)(hs_common_virtio_input_t *dev, bool active);
    void (*events_dropped)(hs_common_virtio_input_t *dev, uint32_t count);
    void (*queue_reset)(hs_common_virtio_input_t *dev, uint16_t queue_index);
    void (*stop)(hs_common_virtio_input_t *dev);
    void (*reset)(hs_common_virtio_input_t *dev);
} hs_common_virtio_input_backend_t;

struct hs_common_virtio_input_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_input_backend_t *backend;
    hs_common_virtio_input_backend_t backend_copy;
    hs_common_virtio_input_params_t params;
    hs_common_virtio_input_cfg_entry_t cfg_entries[HS_COMMON_VIRTIO_INPUT_MAX_CFG_ENTRIES];
    uint32_t cfg_entry_count;
    uint8_t cfg_select;
    uint8_t cfg_subsel;

    uint16_t seq_type[HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE];
    uint16_t seq_code[HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE];
    uint32_t seq_value[HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE];
    uint8_t seq_close[HS_COMMON_VIRTIO_INPUT_MAX_SEQUENCE];
    uint32_t seq_count;
    uint32_t seq_open_count;
    uint32_t dropped_count;

    hs_common_virtio_chain_t evt_pool[HS_COMMON_VIRTIO_INPUT_EVENT_QUEUE_SIZE];
    uint32_t evt_count;

    uint32_t active_cached : 1;
    uint32_t drain_for_suspend : 1;
    uint32_t suspend_failed : 1;
    uint32_t reserved_flags : 29;
};

typedef struct hs_common_virtio_input_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_input_runtime_t;


/** \brief 初始化virtio-input事件为全零
 *
 * \param ev 事件指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_input_event_init(hs_common_virtio_input_event_t *ev);
/** \brief 设置virtio-input事件的类型与事件码
 *
 * \param ev 事件指针，可为NULL；为NULL时不做任何操作
 * \param type 事件类型（EV_*）
 * \param code 事件码
 */
void hs_common_virtio_input_event_set_type_code(hs_common_virtio_input_event_t *ev,
        uint16_t type, uint16_t code);
/** \brief 读取virtio-input事件的类型与事件码
 *
 * \param ev 输入事件指针，可为NULL；为NULL时读取结果为0
 * \param type 输出事件类型指针，可为NULL
 * \param code 输出事件码指针，可为NULL
 */
void hs_common_virtio_input_event_get_type_code(const hs_common_virtio_input_event_t *ev,
        uint16_t *type, uint16_t *code);
/** \brief 设置virtio-input事件的值
 *
 * \param ev 事件指针，可为NULL；为NULL时不做任何操作
 * \param value 事件值
 */
void hs_common_virtio_input_event_set_value(hs_common_virtio_input_event_t *ev,
        uint32_t value);
/** \brief 读取virtio-input事件的值
 *
 * \param ev 输入事件指针，可为NULL
 * \return 事件值；ev为NULL时返回0
 */
uint32_t hs_common_virtio_input_event_get_value(const hs_common_virtio_input_event_t *ev);

/** \brief 初始化virtio-input配置项为全零
 *
 * \param entry 配置项指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_input_cfg_entry_init(hs_common_virtio_input_cfg_entry_t *entry);
/** \brief 设置virtio-input配置项的选择项与子项
 *
 * \param entry 配置项指针，可为NULL；为NULL时不做任何操作
 * \param select 配置项选择（HS_COMMON_VIRTIO_INPUT_CFG_*）
 * \param subsel 配置项子选择索引
 */
void hs_common_virtio_input_cfg_entry_set_key(hs_common_virtio_input_cfg_entry_t *entry,
        uint8_t select, uint8_t subsel);
/** \brief 读取virtio-input配置项的选择项与子项
 *
 * \param entry 输入配置项指针，可为NULL；为NULL时读取结果为0
 * \param select 输出配置项选择指针，可为NULL
 * \param subsel 输出子选择索引指针，可为NULL
 */
void hs_common_virtio_input_cfg_entry_get_key(const hs_common_virtio_input_cfg_entry_t *entry,
        uint8_t *select, uint8_t *subsel);
/** \brief 设置virtio-input配置项的数据与长度（清零未使用字节）
 *
 * \param entry 配置项指针，可为NULL；为NULL时不做任何操作
 * \param data 配置数据字节数组指针，可为NULL或size为0时清空数据
 * \param size 数据长度（字节），最大128，超出截断
 */
void hs_common_virtio_input_cfg_entry_set_data(hs_common_virtio_input_cfg_entry_t *entry,
        const uint8_t *data, uint8_t size);
/** \brief 读取virtio-input配置项的数据与长度
 *
 * \param entry 输入配置项指针，可为NULL；为NULL时输出全零
 * \param data 输出配置数据缓冲区（至少128字节），可为NULL
 * \param size 输出数据长度（字节）指针，可为NULL
 */
void hs_common_virtio_input_cfg_entry_get_data(const hs_common_virtio_input_cfg_entry_t *entry,
        uint8_t data[128], uint8_t *size);

/** \brief 初始化virtio-input后端参数为默认值（空配置项列表）
 *
 * \param params 参数指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_input_params_init(hs_common_virtio_input_params_t *params);
/** \brief 设置virtio-input参数中的配置项数组（借用指针）
 *
 * \param params 参数指针，可为NULL；为NULL时不做任何操作
 * \param entries 配置项数组指针，可为NULL（同时将entry_count清0）
 * \param entry_count 配置项数量，最大HS_COMMON_VIRTIO_INPUT_MAX_CFG_ENTRIES（由init校验）
 */
void hs_common_virtio_input_params_set_entries(hs_common_virtio_input_params_t *params,
        const hs_common_virtio_input_cfg_entry_t *entries, uint32_t entry_count);
/** \brief 读取virtio-input参数中的配置项数组
 *
 * \param params 输入参数指针，可为NULL；为NULL时读取结果为NULL/0
 * \param entries 输出配置项数组指针的指针，可为NULL
 * \param entry_count 输出配置项数量指针，可为NULL
 */
void hs_common_virtio_input_params_get_entries(const hs_common_virtio_input_params_t *params,
        const hs_common_virtio_input_cfg_entry_t **entries, uint32_t *entry_count);

/** \brief 初始化virtio-input后端结构为默认值（清零、默认参数、回调为NULL）
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_input_backend_init(hs_common_virtio_input_backend_t *backend);
/** \brief 设置virtio-input后端用户私有指针
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param usr 用户私有指针，可为NULL
 */
void hs_common_virtio_input_backend_set_usr(hs_common_virtio_input_backend_t *backend,
        void *usr);
/** \brief 读取virtio-input后端用户私有指针
 *
 * \param backend 后端指针，可为NULL
 * \return 用户私有指针；backend为NULL时返回NULL
 */
void *hs_common_virtio_input_backend_get_usr(const hs_common_virtio_input_backend_t *backend);
/** \brief 设置virtio-input后端参数
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param params 参数指针，可为NULL（重置为默认参数）
 */
void hs_common_virtio_input_backend_set_params(hs_common_virtio_input_backend_t *backend,
        const hs_common_virtio_input_params_t *params);
/** \brief 读取virtio-input后端参数
 *
 * \param backend 后端指针，可为NULL；为NULL时输出默认参数
 * \param params 输出参数指针，可为NULL
 */
void hs_common_virtio_input_backend_get_params(const hs_common_virtio_input_backend_t *backend,
        hs_common_virtio_input_params_t *params);
/** \brief 设置virtio-input后端事件回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param status 状态事件回调指针，可为NULL；ev为发给客户机的状态事件，不可为NULL
 * \param events_dropped 事件丢弃回调指针，可为NULL；count为丢弃数量
 */
void hs_common_virtio_input_backend_set_event_callbacks(
        hs_common_virtio_input_backend_t *backend,
        void (*status)(hs_common_virtio_input_t *dev,
                const hs_common_virtio_input_event_t *ev),
        void (*events_dropped)(hs_common_virtio_input_t *dev, uint32_t count));
/** \brief 读取virtio-input后端事件回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时输出全NULL
 * \param status 输出状态事件回调指针的指针，可为NULL
 * \param events_dropped 输出事件丢弃回调指针的指针，可为NULL
 */
void hs_common_virtio_input_backend_get_event_callbacks(
        const hs_common_virtio_input_backend_t *backend,
        void (**status)(hs_common_virtio_input_t *dev,
                const hs_common_virtio_input_event_t *ev),
        void (**events_dropped)(hs_common_virtio_input_t *dev, uint32_t count));
/** \brief 设置virtio-input后端激活状态回调
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param active 激活状态变化回调指针，可为NULL；active为设备当前激活状态
 */
void hs_common_virtio_input_backend_set_active_callback(
        hs_common_virtio_input_backend_t *backend,
        void (*active)(hs_common_virtio_input_t *dev, bool active));
/** \brief 读取virtio-input后端激活状态回调
 *
 * \param backend 后端指针，可为NULL；为NULL时输出NULL
 * \param active 输出激活状态回调指针的指针，可为NULL
 */
void hs_common_virtio_input_backend_get_active_callback(
        const hs_common_virtio_input_backend_t *backend,
        void (**active)(hs_common_virtio_input_t *dev, bool active));
/** \brief 设置virtio-input后端生命周期回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param queue_reset 队列复位回调指针，可为NULL；queue_index为队列索引
 * \param reset 设备复位回调指针，可为NULL
 * \param stop 停止回调指针，可为NULL；在deinit时调用
 */
void hs_common_virtio_input_backend_set_lifecycle_callbacks(
        hs_common_virtio_input_backend_t *backend,
        void (*queue_reset)(hs_common_virtio_input_t *dev, uint16_t queue_index),
        void (*reset)(hs_common_virtio_input_t *dev),
        void (*stop)(hs_common_virtio_input_t *dev));
/** \brief 读取virtio-input后端生命周期回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时输出全NULL
 * \param queue_reset 输出队列复位回调指针的指针，可为NULL
 * \param reset 输出设备复位回调指针的指针，可为NULL
 * \param stop 输出停止回调指针的指针，可为NULL
 */
void hs_common_virtio_input_backend_get_lifecycle_callbacks(
        const hs_common_virtio_input_backend_t *backend,
        void (**queue_reset)(hs_common_virtio_input_t *dev, uint16_t queue_index),
        void (**reset)(hs_common_virtio_input_t *dev),
        void (**stop)(hs_common_virtio_input_t *dev));

/** \brief 初始化virtio-input运行时配置（清零并设置默认传输版本V3）
 *
 * \param runtime 运行时配置指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_input_runtime_init(hs_common_virtio_input_runtime_t *runtime);
/** \brief 设置virtio-input运行时I/O相关配置（内存、锁、中断）
 *
 * \param runtime 运行时配置指针，可为NULL；为NULL时不做任何操作
 * \param mem 客户机内存访问配置指针，可为NULL（置空配置）
 * \param lock 锁回调配置指针，可为NULL（置空配置）
 * \param irq 中断回调，可为NULL
 * \param irq_usr 中断回调用户指针，可为NULL
 */
void hs_common_virtio_input_runtime_set_io(hs_common_virtio_input_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem, const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/** \brief 设置virtio-input运行时传输版本（与I/O配置独立）
 *
 * \param runtime 运行时配置指针，可为NULL；为NULL时不做任何操作
 * \param version 传输版本（HS_COMMON_VIRTIO_MMIO_VERSION_x）
 */
void hs_common_virtio_input_runtime_set_transport_version(
        hs_common_virtio_input_runtime_t *runtime, uint32_t version);
/** \brief 读取virtio-input运行时I/O相关配置（内存、锁、中断）
 *
 * \param runtime 运行时配置指针，可为NULL；为NULL时输出空配置
 * \param mem 输出客户机内存访问配置指针，可为NULL
 * \param lock 输出锁回调配置指针，可为NULL
 * \param irq 输出中断回调指针，可为NULL
 * \param irq_usr 输出中断回调用户指针的指针，可为NULL
 */
void hs_common_virtio_input_runtime_get_io(const hs_common_virtio_input_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/** \brief 读取virtio-input运行时传输版本
 *
 * \param runtime 运行时配置指针，可为NULL
 * \return 传输版本；runtime为NULL时返回0
 */
uint32_t hs_common_virtio_input_runtime_get_transport_version(
        const hs_common_virtio_input_runtime_t *runtime);

/** \brief 获取virtio-input设备结构大小
 *
 * \return virtio-input设备结构字节大小
 */
size_t hs_common_virtio_input_get_size(void);
/** \brief 初始化virtio-input设备
 *
 * \param dev 设备指针，不可为NULL；需由调用方提供足够存储空间
 * \param backend 后端配置指针，不可为NULL；设备内部复制其内容
 * \param runtime 运行时配置指针，不可为NULL；设备内部复制其内容
 * \return HS_COMMON_VIRTIO_OK表示成功；参数或配置项不合法时返回对应错误码
 */
hs_common_virtio_error_t hs_common_virtio_input_init(hs_common_virtio_input_t *dev,
        const hs_common_virtio_input_backend_t *backend,
        const hs_common_virtio_input_runtime_t *runtime);
/** \brief 反初始化virtio-input设备
 *
 * \param dev 设备指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_input_deinit(hs_common_virtio_input_t *dev);
/** \brief 执行一次virtio-input设备循环处理
 *
 * \param dev 设备指针，不可为NULL
 * \return HS_COMMON_VIRTIO_OK表示成功；参数或内部处理错误时返回对应错误码
 */
hs_common_virtio_error_t hs_common_virtio_input_loop(hs_common_virtio_input_t *dev);

/** \brief 向virtio-input事件队列推入一个输入事件（按顺序发送给客户机）
 *
 * \param dev 设备指针，可为NULL
 * \param type 事件类型（EV_*）
 * \param code 事件码
 * \param value 事件值
 * \return 成功入队返回true；参数/设备未就绪/事件队列满或序列限制时返回false
 */
bool hs_common_virtio_input_event_push(hs_common_virtio_input_t *dev,
        uint16_t type, uint16_t code, uint32_t value);
/** \brief 按顺序向virtio-input事件队列推入多个输入事件
 *
 * \param dev 设备指针，可为NULL
 * \param evs 输入事件数组指针，count大于0时不可为NULL
 * \param count 事件数量，可为0（直接返回true）
 * \return 全部事件成功入队返回true；任一事件入队失败返回false（此前已入队事件保留）
 */
bool hs_common_virtio_input_event_sequence_push(hs_common_virtio_input_t *dev,
        const hs_common_virtio_input_event_t *evs, size_t count);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_INPUT_H__
