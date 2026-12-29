/***************************************************************
 * Name:      virtio_console.h
 * Purpose:   声明virtio-console设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_CONSOLE_H__
#define __HS_COMMON_VIRTIO_DEVICE_CONSOLE_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS
#define HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS 16u
#endif
#ifndef HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE
#define HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE 4u
#endif
#ifndef HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_SIZE
#define HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_SIZE 4u
#endif
#ifndef HS_COMMON_VIRTIO_CONSOLE_MAX_NAME
#define HS_COMMON_VIRTIO_CONSOLE_MAX_NAME 64u
#endif
#ifndef HS_COMMON_VIRTIO_CONSOLE_TX_CHUNK
#define HS_COMMON_VIRTIO_CONSOLE_TX_CHUNK 256u
#endif
#ifndef HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN
#define HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN (2u * HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS + 8u)
#endif
#define HS_COMMON_VIRTIO_CONSOLE_MAX_QUEUES (2u + 2u * HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS)

#define HS_COMMON_VIRTIO_CONSOLE_ROLE_RX 1u
#define HS_COMMON_VIRTIO_CONSOLE_ROLE_TX 2u
#define HS_COMMON_VIRTIO_CONSOLE_ROLE_CTRL_RX 3u
#define HS_COMMON_VIRTIO_CONSOLE_ROLE_CTRL_TX 4u

#define HS_COMMON_VIRTIO_CONSOLE_F_SIZE 0u
#define HS_COMMON_VIRTIO_CONSOLE_F_MULTIPORT 1u
#define HS_COMMON_VIRTIO_CONSOLE_F_EMERG_WRITE 2u

#define HS_COMMON_VIRTIO_CONSOLE_DEVICE_READY 0u
#define HS_COMMON_VIRTIO_CONSOLE_DEVICE_ADD 1u
#define HS_COMMON_VIRTIO_CONSOLE_DEVICE_REMOVE 2u
#define HS_COMMON_VIRTIO_CONSOLE_PORT_READY 3u
#define HS_COMMON_VIRTIO_CONSOLE_CONSOLE_PORT 4u
#define HS_COMMON_VIRTIO_CONSOLE_RESIZE 5u
#define HS_COMMON_VIRTIO_CONSOLE_PORT_OPEN 6u
#define HS_COMMON_VIRTIO_CONSOLE_PORT_NAME 7u

typedef struct hs_common_virtio_console_t hs_common_virtio_console_t;

typedef struct hs_common_virtio_console_port_cfg
{
    uint16_t cols, rows;
    const char *name;
    uint8_t name_len;
    uint32_t is_console : 1;
    uint32_t exists : 1;
    uint32_t host_open : 1;
    uint32_t reserved : 29;
} hs_common_virtio_console_port_cfg_t;

typedef struct hs_common_virtio_console_params
{
    uint16_t features;
    uint16_t cols, rows;
    uint32_t max_nr_ports;
    uint32_t cols_rows_valid : 1;
    uint32_t reserved : 31;
    const hs_common_virtio_console_port_cfg_t *ports;
} hs_common_virtio_console_params_t;

typedef struct hs_common_virtio_console_backend
{
    void *usr;
    hs_common_virtio_console_params_t params;
    void (*emerg_write)(hs_common_virtio_console_t *dev, uint8_t ch);
    size_t (*port_tx)(hs_common_virtio_console_t *dev, uint32_t port_id, const uint8_t *data, size_t len,
            uint64_t token, void *ctx);
    void (*port_tx_cancel)(hs_common_virtio_console_t *dev, uint64_t token, void *ctx);
    int (*rx_poll)(hs_common_virtio_console_t *dev, uint32_t port_id, const uint8_t **data, size_t *len);
    void (*rx_consume)(hs_common_virtio_console_t *dev, uint32_t port_id, size_t consumed);
    void (*port_open)(hs_common_virtio_console_t *dev, uint32_t port_id, bool open);
    void (*port_ready)(hs_common_virtio_console_t *dev, uint32_t port_id);
    void (*port_removed)(hs_common_virtio_console_t *dev, uint32_t port_id);
    void (*queue_reset)(hs_common_virtio_console_t *dev, uint16_t queue_index);
    void (*reset)(hs_common_virtio_console_t *dev);
    void (*stop)(hs_common_virtio_console_t *dev);
} hs_common_virtio_console_backend_t;

#define VIRTIO_CONSOLE_TX_SLOT_IDLE 0u
#define VIRTIO_CONSOLE_TX_SLOT_HELD 1u
#define VIRTIO_CONSOLE_TX_SLOT_BLOCKED 2u

typedef struct hs_common_virtio_console_tx_slot
{
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t generation;
    uint32_t state;
    uint32_t offset;
} hs_common_virtio_console_tx_slot_t;

typedef struct hs_common_virtio_console_port
{
    uint32_t exists : 1;
    uint32_t added : 1;
    uint32_t add_pending : 1;
    uint32_t remove_pending : 1;
    uint32_t guest_ready : 1;
    uint32_t is_console : 1;
    uint32_t guest_open : 1;
    uint32_t host_open : 1;
    uint32_t name_sent : 1;
    uint32_t console_sent : 1;
    uint32_t open_sent : 1;
    uint32_t initial_exists : 1;
    uint32_t initial_is_console : 1;
    uint32_t tx_blocked : 1;
    uint32_t tx_writable : 1;
    uint32_t rx_pending : 1;
    uint32_t pend_input : 1;
    uint32_t pend_writable : 1;
    uint32_t pend_add : 1;
    uint32_t pend_remove : 1;
    uint32_t pend_open : 1;
    uint32_t pend_resize : 1;
    uint32_t pend_add_is_console : 1;
    uint32_t pend_open_value : 1;
    uint32_t reserved_bits : 8;
    uint8_t name[HS_COMMON_VIRTIO_CONSOLE_MAX_NAME];
    uint8_t name_len;
    uint8_t initial_name[HS_COMMON_VIRTIO_CONSOLE_MAX_NAME];
    uint8_t initial_name_len;
    uint8_t pend_add_name[HS_COMMON_VIRTIO_CONSOLE_MAX_NAME];
    uint8_t pend_add_name_len;
    uint16_t cols, rows;
    uint16_t pend_resize_cols, pend_resize_rows;
    hs_common_virtio_chain_t rx_pool[HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE];
    uint32_t rx_head, rx_count;
    hs_common_virtio_console_tx_slot_t tx_slots[HS_COMMON_VIRTIO_CONSOLE_DATA_QUEUE_SIZE];
    uint32_t tx_head, tx_tail, tx_count;
    uint8_t tx_chunk[HS_COMMON_VIRTIO_CONSOLE_TX_CHUNK];
    uint32_t tx_chunk_len, tx_chunk_pos;
} hs_common_virtio_console_port_t;

typedef struct hs_common_virtio_console_event
{
    uint16_t id;
    uint16_t event;
    uint16_t value;
    uint16_t cols, rows;
    uint8_t name_len;
    uint8_t name[HS_COMMON_VIRTIO_CONSOLE_MAX_NAME];
} hs_common_virtio_console_event_t;

struct hs_common_virtio_console_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_console_backend_t *backend;
    hs_common_virtio_console_backend_t backend_copy;
    hs_common_virtio_console_params_t params;
    uint16_t cols, rows;
    uint32_t max_nr_ports;
    uint32_t features_requested;
    hs_common_virtio_console_port_t ports[HS_COMMON_VIRTIO_CONSOLE_MAX_PORTS];
    hs_common_virtio_chain_t ctrl_rx_pool[HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_SIZE];
    uint32_t ctrl_rx_count;
    hs_common_virtio_console_event_t events[HS_COMMON_VIRTIO_CONSOLE_CTRL_QUEUE_LEN];
    uint32_t events_head, events_count;
    uint64_t next_token;
    uint32_t next_generation;
    uint32_t driver_device_ready : 1;
    uint32_t drain_for_suspend : 1;
    uint32_t backend_failed : 1;
    uint32_t suspend_failed : 1;
    uint32_t reserved_runtime_flags : 28;
};

typedef struct hs_common_virtio_console_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_console_runtime_t;


/** \brief 初始化virtio-console端口配置为全零
 *
 * \param cfg 端口配置指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_console_port_cfg_init(hs_common_virtio_console_port_cfg_t *cfg);
/** \brief 设置端口配置中的终端行列数
 *
 * \param cfg 端口配置指针，可为NULL；为NULL时不做任何操作
 * \param cols 终端列数
 * \param rows 终端行数
 */
void hs_common_virtio_console_port_cfg_set_size(hs_common_virtio_console_port_cfg_t *cfg,
        uint16_t cols, uint16_t rows);
/** \brief 读取端口配置中的终端行列数
 *
 * \param cfg 输入端口配置指针，可为NULL；为NULL时读取结果为0
 * \param cols 输出终端列数指针，可为NULL
 * \param rows 输出终端行数指针，可为NULL
 */
void hs_common_virtio_console_port_cfg_get_size(const hs_common_virtio_console_port_cfg_t *cfg,
        uint16_t *cols, uint16_t *rows);
/** \brief 设置端口配置中的名称字符串（借用指针）
 *
 * \param cfg 端口配置指针，可为NULL；为NULL时不做任何操作
 * \param name 名称字符串指针，可为NULL或name_len超过最大长度时清空名称
 * \param name_len 名称长度（字节），最大HS_COMMON_VIRTIO_CONSOLE_MAX_NAME
 */
void hs_common_virtio_console_port_cfg_set_name(hs_common_virtio_console_port_cfg_t *cfg,
        const char *name, uint8_t name_len);
/** \brief 读取端口配置中的名称字符串（借用指针）
 *
 * \param cfg 输入端口配置指针，可为NULL；为NULL时读取结果为NULL/0
 * \param name 输出名称字符串指针的指针，可为NULL
 * \param name_len 输出名称长度（字节）指针，可为NULL
 */
void hs_common_virtio_console_port_cfg_get_name(const hs_common_virtio_console_port_cfg_t *cfg,
        const char **name, uint8_t *name_len);
/** \brief 设置端口配置中的端口属性标志
 *
 * \param cfg 端口配置指针，可为NULL；为NULL时不做任何操作
 * \param is_console 是否为控制台端口
 * \param exists 端口是否存在
 * \param host_open 主机端是否已打开
 */
void hs_common_virtio_console_port_cfg_set_flags(hs_common_virtio_console_port_cfg_t *cfg,
        bool is_console, bool exists, bool host_open);
/** \brief 读取端口配置中的端口属性标志
 *
 * \param cfg 输入端口配置指针，可为NULL；为NULL时读取结果为false
 * \param is_console 输出是否为控制台端口指针，可为NULL
 * \param exists 输出端口是否存在指针，可为NULL
 * \param host_open 输出主机端是否已打开指针，可为NULL
 */
void hs_common_virtio_console_port_cfg_get_flags(const hs_common_virtio_console_port_cfg_t *cfg,
        bool *is_console, bool *exists, bool *host_open);

/** \brief 初始化virtio-console后端参数为默认值（80x24、单端口、尺寸有效）
 *
 * \param params 参数指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_console_params_init(hs_common_virtio_console_params_t *params);
/** \brief 设置virtio-console参数中的提供特性位图
 *
 * \param params 参数指针，可为NULL；为NULL时不做任何操作
 * \param features 提供特性位图（HS_COMMON_VIRTIO_CONSOLE_F_*）
 */
void hs_common_virtio_console_params_set_features(hs_common_virtio_console_params_t *params,
        uint16_t features);
/** \brief 读取virtio-console参数中的提供特性位图
 *
 * \param params 输入参数指针，可为NULL；为NULL时读取结果为0
 * \param features 输出特性位图指针，可为NULL
 */
void hs_common_virtio_console_params_get_features(const hs_common_virtio_console_params_t *params,
        uint16_t *features);
/** \brief 设置virtio-console参数中的终端行列数（同时置尺寸有效标志）
 *
 * \param params 参数指针，可为NULL；为NULL时不做任何操作
 * \param cols 终端列数
 * \param rows 终端行数
 */
void hs_common_virtio_console_params_set_size(hs_common_virtio_console_params_t *params,
        uint16_t cols, uint16_t rows);
/** \brief 读取virtio-console参数中的终端行列数及有效标志
 *
 * \param params 输入参数指针，可为NULL；为NULL时读取结果为0/false
 * \param cols 输出终端列数指针，可为NULL
 * \param rows 输出终端行数指针，可为NULL
 * \param cols_rows_valid 输出行列数是否有效指针，可为NULL
 */
void hs_common_virtio_console_params_get_size(const hs_common_virtio_console_params_t *params,
        uint16_t *cols, uint16_t *rows, bool *cols_rows_valid);
/** \brief 设置virtio-console参数中的端口配置数组（借用指针）
 *
 * \param params 参数指针，可为NULL；为NULL时不做任何操作
 * \param ports 端口配置数组指针，可为NULL（同时将max_nr_ports清0）
 * \param max_nr_ports 端口数量
 */
void hs_common_virtio_console_params_set_ports(hs_common_virtio_console_params_t *params,
        const hs_common_virtio_console_port_cfg_t *ports, uint32_t max_nr_ports);
/** \brief 读取virtio-console参数中的端口配置数组
 *
 * \param params 输入参数指针，可为NULL；为NULL时读取结果为NULL/0
 * \param ports 输出端口配置数组指针的指针，可为NULL
 * \param max_nr_ports 输出端口数量指针，可为NULL
 */
void hs_common_virtio_console_params_get_ports(const hs_common_virtio_console_params_t *params,
        const hs_common_virtio_console_port_cfg_t **ports, uint32_t *max_nr_ports);

/** \brief 初始化virtio-console后端结构为默认值（清零、默认参数、回调为NULL）
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_console_backend_init(hs_common_virtio_console_backend_t *backend);
/** \brief 设置virtio-console后端用户私有指针
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param usr 用户私有指针，可为NULL
 */
void hs_common_virtio_console_backend_set_usr(hs_common_virtio_console_backend_t *backend,
        void *usr);
/** \brief 读取virtio-console后端用户私有指针
 *
 * \param backend 后端指针，可为NULL
 * \return 用户私有指针；backend为NULL时返回NULL
 */
void *hs_common_virtio_console_backend_get_usr(const hs_common_virtio_console_backend_t *backend);
/** \brief 设置virtio-console后端参数
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param params 参数指针，可为NULL（重置为默认参数）
 */
void hs_common_virtio_console_backend_set_params(hs_common_virtio_console_backend_t *backend,
        const hs_common_virtio_console_params_t *params);
/** \brief 读取virtio-console后端参数
 *
 * \param backend 后端指针，可为NULL；为NULL时输出默认参数
 * \param params 输出参数指针，可为NULL
 */
void hs_common_virtio_console_backend_get_params(const hs_common_virtio_console_backend_t *backend,
        hs_common_virtio_console_params_t *params);
/** \brief 设置virtio-console后端事件回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param emerg_write 紧急写回调，可为NULL；收到客户机emerg_wr字节时调用
 * \param port_open 端口开关状态回调，可为NULL；port_id为端口号，open为目标开关状态
 * \param port_ready 端口就绪事件回调，可为NULL；port_id为端口号
 * \param port_removed 端口移除事件回调，可为NULL；port_id为端口号
 */
void hs_common_virtio_console_backend_set_event_callbacks(
        hs_common_virtio_console_backend_t *backend,
        void (*emerg_write)(hs_common_virtio_console_t *dev, uint8_t ch),
        void (*port_open)(hs_common_virtio_console_t *dev, uint32_t port_id, bool open),
        void (*port_ready)(hs_common_virtio_console_t *dev, uint32_t port_id),
        void (*port_removed)(hs_common_virtio_console_t *dev, uint32_t port_id));
/** \brief 读取virtio-console后端事件回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时输出全NULL
 * \param emerg_write 输出紧急写回调指针的指针，可为NULL
 * \param port_open 输出端口开关回调指针的指针，可为NULL
 * \param port_ready 输出端口就绪回调指针的指针，可为NULL
 * \param port_removed 输出端口移除回调指针的指针，可为NULL
 */
void hs_common_virtio_console_backend_get_event_callbacks(
        const hs_common_virtio_console_backend_t *backend,
        void (**emerg_write)(hs_common_virtio_console_t *dev, uint8_t ch),
        void (**port_open)(hs_common_virtio_console_t *dev, uint32_t port_id, bool open),
        void (**port_ready)(hs_common_virtio_console_t *dev, uint32_t port_id),
        void (**port_removed)(hs_common_virtio_console_t *dev, uint32_t port_id));
/** \brief 设置virtio-console后端发送回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param port_tx 端口发送回调指针，可为NULL；返回已接受字节数，token/ctx用于取消与代际校验
 * \param port_tx_cancel 发送取消回调指针，可为NULL；按token/ctx取消未完成发送
 */
void hs_common_virtio_console_backend_set_tx_callbacks(
        hs_common_virtio_console_backend_t *backend,
        size_t (*port_tx)(hs_common_virtio_console_t *dev, uint32_t port_id,
                const uint8_t *data, size_t len, uint64_t token, void *ctx),
        void (*port_tx_cancel)(hs_common_virtio_console_t *dev, uint64_t token, void *ctx));
/** \brief 读取virtio-console后端发送回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时输出全NULL
 * \param port_tx 输出端口发送回调指针的指针，可为NULL
 * \param port_tx_cancel 输出发送取消回调指针的指针，可为NULL
 */
void hs_common_virtio_console_backend_get_tx_callbacks(
        const hs_common_virtio_console_backend_t *backend,
        size_t (**port_tx)(hs_common_virtio_console_t *dev, uint32_t port_id,
                const uint8_t *data, size_t len, uint64_t token, void *ctx),
        void (**port_tx_cancel)(hs_common_virtio_console_t *dev, uint64_t token, void *ctx));
/** \brief 设置virtio-console后端接收回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param rx_poll 接收轮询回调指针，可为NULL；返回1有数据/0无数据/负数错误，data和len为输出
 * \param rx_consume 接收消费确认回调指针，可为NULL；consumed为已消费字节数
 */
void hs_common_virtio_console_backend_set_rx_callbacks(
        hs_common_virtio_console_backend_t *backend,
        int (*rx_poll)(hs_common_virtio_console_t *dev, uint32_t port_id,
                const uint8_t **data, size_t *len),
        void (*rx_consume)(hs_common_virtio_console_t *dev, uint32_t port_id,
                size_t consumed));
/** \brief 读取virtio-console后端接收回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时输出全NULL
 * \param rx_poll 输出接收轮询回调指针的指针，可为NULL
 * \param rx_consume 输出接收消费回调指针的指针，可为NULL
 */
void hs_common_virtio_console_backend_get_rx_callbacks(
        const hs_common_virtio_console_backend_t *backend,
        int (**rx_poll)(hs_common_virtio_console_t *dev, uint32_t port_id,
                const uint8_t **data, size_t *len),
        void (**rx_consume)(hs_common_virtio_console_t *dev, uint32_t port_id,
                size_t consumed));
/** \brief 设置virtio-console后端生命周期回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时不做任何操作
 * \param queue_reset 队列复位回调指针，可为NULL；queue_index为队列索引
 * \param reset 设备复位回调指针，可为NULL
 * \param stop 停止回调指针，可为NULL；在deinit时调用
 */
void hs_common_virtio_console_backend_set_lifecycle_callbacks(
        hs_common_virtio_console_backend_t *backend,
        void (*queue_reset)(hs_common_virtio_console_t *dev, uint16_t queue_index),
        void (*reset)(hs_common_virtio_console_t *dev),
        void (*stop)(hs_common_virtio_console_t *dev));
/** \brief 读取virtio-console后端生命周期回调组
 *
 * \param backend 后端指针，可为NULL；为NULL时输出全NULL
 * \param queue_reset 输出队列复位回调指针的指针，可为NULL
 * \param reset 输出设备复位回调指针的指针，可为NULL
 * \param stop 输出停止回调指针的指针，可为NULL
 */
void hs_common_virtio_console_backend_get_lifecycle_callbacks(
        const hs_common_virtio_console_backend_t *backend,
        void (**queue_reset)(hs_common_virtio_console_t *dev, uint16_t queue_index),
        void (**reset)(hs_common_virtio_console_t *dev),
        void (**stop)(hs_common_virtio_console_t *dev));

/** \brief 初始化virtio-console运行时配置（清零并设置默认传输版本V3）
 *
 * \param runtime 运行时配置指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_console_runtime_init(hs_common_virtio_console_runtime_t *runtime);
/** \brief 设置virtio-console运行时I/O相关配置（内存、锁、中断）
 *
 * \param runtime 运行时配置指针，可为NULL；为NULL时不做任何操作
 * \param mem 客户机内存访问配置指针，可为NULL（置空配置）
 * \param lock 锁回调配置指针，可为NULL（置空配置）
 * \param irq 中断回调，可为NULL
 * \param irq_usr 中断回调用户指针，可为NULL
 */
void hs_common_virtio_console_runtime_set_io(hs_common_virtio_console_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem, const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/** \brief 设置virtio-console运行时传输版本（与I/O配置独立）
 *
 * \param runtime 运行时配置指针，可为NULL；为NULL时不做任何操作
 * \param version 传输版本（HS_COMMON_VIRTIO_MMIO_VERSION_x）
 */
void hs_common_virtio_console_runtime_set_transport_version(
        hs_common_virtio_console_runtime_t *runtime, uint32_t version);
/** \brief 读取virtio-console运行时I/O相关配置（内存、锁、中断）
 *
 * \param runtime 运行时配置指针，可为NULL；为NULL时输出空配置
 * \param mem 输出客户机内存访问配置指针，可为NULL
 * \param lock 输出锁回调配置指针，可为NULL
 * \param irq 输出中断回调指针，可为NULL
 * \param irq_usr 输出中断回调用户指针的指针，可为NULL
 */
void hs_common_virtio_console_runtime_get_io(const hs_common_virtio_console_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem, hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/** \brief 读取virtio-console运行时传输版本
 *
 * \param runtime 运行时配置指针，可为NULL
 * \return 传输版本；runtime为NULL时返回0
 */
uint32_t hs_common_virtio_console_runtime_get_transport_version(
        const hs_common_virtio_console_runtime_t *runtime);

/** \brief 获取virtio-console设备结构大小
 *
 * \return virtio-console设备结构字节大小
 */
size_t hs_common_virtio_console_get_size(void);
/** \brief 初始化virtio-console设备
 *
 * \param dev 设备指针，不可为NULL；需由调用方提供足够存储空间
 * \param backend 后端配置指针，不可为NULL；设备内部复制其内容
 * \param runtime 运行时配置指针，不可为NULL；设备内部复制其内容
 * \return HS_COMMON_VIRTIO_OK表示成功；参数、特性、端口数量或名称等不合法时返回对应错误码
 */
hs_common_virtio_error_t hs_common_virtio_console_init(hs_common_virtio_console_t *dev,
        const hs_common_virtio_console_backend_t *backend,
        const hs_common_virtio_console_runtime_t *runtime);
/** \brief 反初始化virtio-console设备
 *
 * \param dev 设备指针，可为NULL；为NULL时不做任何操作
 */
void hs_common_virtio_console_deinit(hs_common_virtio_console_t *dev);
/** \brief 执行一次virtio-console设备循环处理
 *
 * \param dev 设备指针，不可为NULL
 * \return HS_COMMON_VIRTIO_OK表示成功；参数或内部处理错误时返回对应错误码
 */
hs_common_virtio_error_t hs_common_virtio_console_loop(hs_common_virtio_console_t *dev);

/** \brief 通知指定端口有主机输入数据可读
 *
 * \param dev 设备指针，可为NULL
 * \param port 端口号
 * \return 端口有效且存在时返回true（事件已置位或挂起缓存）；否则返回false
 */
bool hs_common_virtio_console_input_event(hs_common_virtio_console_t *dev, uint32_t port);
/** \brief 通知指定端口发送端可写
 *
 * \param dev 设备指针，可为NULL
 * \param port 端口号
 * \return 端口有效且存在时返回true（事件已置位或挂起缓存）；否则返回false
 */
bool hs_common_virtio_console_port_writable(hs_common_virtio_console_t *dev, uint32_t port);
/** \brief 报告端口开关状态变化事件
 *
 * \param dev 设备指针，可为NULL
 * \param port 端口号
 * \param open 主机端目标开关状态，true表示打开
 * \return 端口有效且存在并成功处理/缓存事件时返回true，否则返回false
 */
bool hs_common_virtio_console_port_open_event(hs_common_virtio_console_t *dev,
        uint32_t port, bool open);
/** \brief 报告新增端口事件
 *
 * \param dev 设备指针，可为NULL
 * \param id 端口号（0号端口或MULTIPORT下有效端口）
 * \param is_console 是否为控制台端口
 * \param name 端口名称字符串指针，name_len大于0时不可为NULL，可为NULL当name_len为0
 * \param name_len 端口名称长度（字节），最大HS_COMMON_VIRTIO_CONSOLE_MAX_NAME
 * \return 端口ID有效、未存在且事件成功处理/缓存时返回true，否则返回false
 */
bool hs_common_virtio_console_port_add_event(hs_common_virtio_console_t *dev,
        uint32_t id, bool is_console, const char *name, uint8_t name_len);
/** \brief 报告移除端口事件
 *
 * \param dev 设备指针，可为NULL
 * \param id 端口号（不能为0，需为非0有效端口且提供MULTIPORT）
 * \return 端口存在且移除事件成功处理/缓存时返回true，否则返回false
 */
bool hs_common_virtio_console_port_remove_event(hs_common_virtio_console_t *dev,
        uint32_t id);
/** \brief 报告端口终端尺寸变化事件
 *
 * \param dev 设备指针，可为NULL
 * \param id 端口号
 * \param cols 新的终端列数
 * \param rows 新的终端行数
 * \return 端口有效且存在并成功更新/缓存尺寸事件时返回true，否则返回false
 */
bool hs_common_virtio_console_resize_event(hs_common_virtio_console_t *dev,
        uint32_t id, uint16_t cols, uint16_t rows);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_CONSOLE_H__
