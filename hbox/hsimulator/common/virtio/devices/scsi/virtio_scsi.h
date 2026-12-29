/***************************************************************
 * Name:      virtio_scsi.h
 * Purpose:   声明virtio-scsi设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_SCSI_H__
#define __HS_COMMON_VIRTIO_DEVICE_SCSI_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_SCSI_MAX_QUEUES
#define HS_COMMON_VIRTIO_SCSI_MAX_QUEUES 4u
#endif
#ifndef HS_COMMON_VIRTIO_SCSI_QUEUE_SIZE_MAX
#define HS_COMMON_VIRTIO_SCSI_QUEUE_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_SCSI_REQ_SLOTS
#define HS_COMMON_VIRTIO_SCSI_REQ_SLOTS 16u
#endif
#ifndef HS_COMMON_VIRTIO_SCSI_CTRL_SLOTS
#define HS_COMMON_VIRTIO_SCSI_CTRL_SLOTS 16u
#endif
#ifndef HS_COMMON_VIRTIO_SCSI_PENDING_EVENTS
#define HS_COMMON_VIRTIO_SCSI_PENDING_EVENTS 16u
#endif
#ifndef HS_COMMON_VIRTIO_SCSI_MAX_SUBSCRIPTIONS
#define HS_COMMON_VIRTIO_SCSI_MAX_SUBSCRIPTIONS 8u
#endif

#define HS_COMMON_VIRTIO_SCSI_NUM_FIXED_QUEUES 2u
#define HS_COMMON_VIRTIO_SCSI_ROLE_CONTROL 1u
#define HS_COMMON_VIRTIO_SCSI_ROLE_EVENT 2u
#define HS_COMMON_VIRTIO_SCSI_ROLE_REQUEST 3u

#define HS_COMMON_VIRTIO_SCSI_F_INOUT 0u
#define HS_COMMON_VIRTIO_SCSI_F_HOTPLUG 1u
#define HS_COMMON_VIRTIO_SCSI_F_CHANGE 2u
#define HS_COMMON_VIRTIO_SCSI_F_T10_PI 3u

#define HS_COMMON_VIRTIO_SCSI_S_OK 0u
#define HS_COMMON_VIRTIO_SCSI_S_OVERRUN 1u
#define HS_COMMON_VIRTIO_SCSI_S_ABORTED 2u
#define HS_COMMON_VIRTIO_SCSI_S_BAD_TARGET 3u
#define HS_COMMON_VIRTIO_SCSI_S_RESET 4u
#define HS_COMMON_VIRTIO_SCSI_S_BUSY 5u
#define HS_COMMON_VIRTIO_SCSI_S_TRANSPORT_FAILURE 6u
#define HS_COMMON_VIRTIO_SCSI_S_TARGET_FAILURE 7u
#define HS_COMMON_VIRTIO_SCSI_S_NEXUS_FAILURE 8u
#define HS_COMMON_VIRTIO_SCSI_S_FAILURE 9u
#define HS_COMMON_VIRTIO_SCSI_S_FUNCTION_SUCCEEDED 10u
#define HS_COMMON_VIRTIO_SCSI_S_FUNCTION_REJECTED 11u
#define HS_COMMON_VIRTIO_SCSI_S_INCORRECT_LUN 12u

#define HS_COMMON_VIRTIO_SCSI_T_TMF 0u
#define HS_COMMON_VIRTIO_SCSI_T_AN_QUERY 1u
#define HS_COMMON_VIRTIO_SCSI_T_AN_SUBSCRIBE 2u

#define HS_COMMON_VIRTIO_SCSI_TMF_ABORT_TASK 0u
#define HS_COMMON_VIRTIO_SCSI_TMF_ABORT_TASK_SET 1u
#define HS_COMMON_VIRTIO_SCSI_TMF_CLEAR_ACA 2u
#define HS_COMMON_VIRTIO_SCSI_TMF_CLEAR_TASK_SET 3u
#define HS_COMMON_VIRTIO_SCSI_TMF_I_T_NEXUS_RESET 4u
#define HS_COMMON_VIRTIO_SCSI_TMF_LOGICAL_UNIT_RESET 5u
#define HS_COMMON_VIRTIO_SCSI_TMF_QUERY_TASK 6u
#define HS_COMMON_VIRTIO_SCSI_TMF_QUERY_TASK_SET 7u

#define HS_COMMON_VIRTIO_SCSI_T_NO_EVENT 0u
#define HS_COMMON_VIRTIO_SCSI_T_TRANSPORT_RESET 1u
#define HS_COMMON_VIRTIO_SCSI_T_ASYNC_NOTIFY 2u
#define HS_COMMON_VIRTIO_SCSI_T_PARAM_CHANGE 3u
#define HS_COMMON_VIRTIO_SCSI_T_EVENTS_MISSED 0x80000000u

#define HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_HARD 0u
#define HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_RESCAN 1u
#define HS_COMMON_VIRTIO_SCSI_TRANSPORT_RESET_REMOVED 2u

#define HS_COMMON_VIRTIO_SCSI_AN_OPERATIONAL_CHANGE 0x02u
#define HS_COMMON_VIRTIO_SCSI_AN_POWER_MGMT 0x04u
#define HS_COMMON_VIRTIO_SCSI_AN_EXTERNAL_REQUEST 0x08u
#define HS_COMMON_VIRTIO_SCSI_AN_MEDIA_CHANGE 0x10u
#define HS_COMMON_VIRTIO_SCSI_AN_MULTI_HOST 0x20u
#define HS_COMMON_VIRTIO_SCSI_AN_DEVICE_BUSY 0x40u

typedef struct hs_common_virtio_scsi_backend_config
{
    uint32_t num_queues;
    uint32_t seg_max;
    uint32_t max_sectors;
    uint32_t cmd_per_lun;
    uint16_t max_channel;
    uint16_t max_target;
    uint32_t max_lun;
    uint8_t supports_inout;
    uint8_t supports_hotplug;
    uint8_t supports_change;
    uint8_t supports_t10_pi;
} hs_common_virtio_scsi_backend_config_t;

/** \brief 初始化 scsi 后端配置结构体并设置默认值
 *
 * \param config 后端配置结构体指针；为空时无操作
 */
void hs_common_virtio_scsi_backend_config_init(hs_common_virtio_scsi_backend_config_t *config);
/** \brief 设置 scsi 后端配置的队列数量与每 LUN 命令数
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param num_queues 队列数量（set 为输入，get 为输出指针，可为空）
 * \param cmd_per_lun 每个 LUN 允许的最大命令数（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_backend_config_set_queues(
        hs_common_virtio_scsi_backend_config_t *config,
        uint32_t num_queues, uint32_t cmd_per_lun);
/** \brief 获取 scsi 后端配置的队列数量与每 LUN 命令数
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param num_queues 队列数量（set 为输入，get 为输出指针，可为空）
 * \param cmd_per_lun 每个 LUN 允许的最大命令数（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_backend_config_get_queues(
        const hs_common_virtio_scsi_backend_config_t *config,
        uint32_t *num_queues, uint32_t *cmd_per_lun);
/** \brief 设置 scsi 后端配置的段数与最大扇区数
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param seg_max 最大描述符段数（set 为输入，get 为输出指针，可为空）
 * \param max_sectors 单请求最大扇区数（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_backend_config_set_limits(
        hs_common_virtio_scsi_backend_config_t *config,
        uint32_t seg_max, uint32_t max_sectors);
/** \brief 获取 scsi 后端配置的段数与最大扇区数
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param seg_max 最大描述符段数（set 为输入，get 为输出指针，可为空）
 * \param max_sectors 单请求最大扇区数（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_backend_config_get_limits(
        const hs_common_virtio_scsi_backend_config_t *config,
        uint32_t *seg_max, uint32_t *max_sectors);
/** \brief 设置 scsi 后端配置的SCSI 地址范围
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param max_channel 最大通道号（set 为输入，get 为输出指针，可为空）
 * \param max_target 最大目标号（set 为输入，get 为输出指针，可为空）
 * \param max_lun 最大 LUN 号（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_backend_config_set_addressing(
        hs_common_virtio_scsi_backend_config_t *config,
        uint16_t max_channel, uint16_t max_target, uint32_t max_lun);
/** \brief 获取 scsi 后端配置的SCSI 地址范围
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param max_channel 最大通道号（set 为输入，get 为输出指针，可为空）
 * \param max_target 最大目标号（set 为输入，get 为输出指针，可为空）
 * \param max_lun 最大 LUN 号（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_backend_config_get_addressing(
        const hs_common_virtio_scsi_backend_config_t *config,
        uint16_t *max_channel, uint16_t *max_target, uint32_t *max_lun);
/** \brief 设置 scsi 后端配置的SCSI 特性能力
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param supports_inout 是否支持双向传输（0/1；set 为输入，get 为输出指针，可为空）
 * \param supports_hotplug 是否支持热插拔（0/1；set 为输入，get 为输出指针，可为空）
 * \param supports_change 是否支持介质变更（0/1；set 为输入，get 为输出指针，可为空）
 * \param supports_t10_pi 是否支持 T10 PI（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_backend_config_set_features(
        hs_common_virtio_scsi_backend_config_t *config,
        uint8_t supports_inout, uint8_t supports_hotplug,
        uint8_t supports_change, uint8_t supports_t10_pi);
/** \brief 获取 scsi 后端配置的SCSI 特性能力
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param supports_inout 是否支持双向传输（0/1；set 为输入，get 为输出指针，可为空）
 * \param supports_hotplug 是否支持热插拔（0/1；set 为输入，get 为输出指针，可为空）
 * \param supports_change 是否支持介质变更（0/1；set 为输入，get 为输出指针，可为空）
 * \param supports_t10_pi 是否支持 T10 PI（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_backend_config_get_features(
        const hs_common_virtio_scsi_backend_config_t *config,
        uint8_t *supports_inout, uint8_t *supports_hotplug,
        uint8_t *supports_change, uint8_t *supports_t10_pi);

typedef struct hs_common_virtio_scsi_lun_info
{
    uint8_t exists;
    uint8_t inquiry_type;
    uint8_t reserved[2];
} hs_common_virtio_scsi_lun_info_t;

/** \brief 初始化 SCSI LUN 信息结构体
 *
 * \param info LUN 信息结构体指针；为空时无操作或输出零值
 */
void hs_common_virtio_scsi_lun_info_init(hs_common_virtio_scsi_lun_info_t *info);
/** \brief 设置 SCSI LUN 信息字段
 *
 * \param info LUN 信息结构体指针；为空时无操作或输出零值
 * \param exists LUN 是否存在标志（0/1；set 为输入，get 为输出指针，可为空）
 * \param inquiry_type INQUIRY 类型（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_lun_info_set(hs_common_virtio_scsi_lun_info_t *info,
        uint8_t exists, uint8_t inquiry_type);
/** \brief 获取 SCSI LUN 信息字段
 *
 * \param info LUN 信息结构体指针；为空时无操作或输出零值
 * \param exists LUN 是否存在标志（0/1；set 为输入，get 为输出指针，可为空）
 * \param inquiry_type INQUIRY 类型（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_lun_info_get(const hs_common_virtio_scsi_lun_info_t *info,
        uint8_t *exists, uint8_t *inquiry_type);

typedef enum
{
    HS_COMMON_VIRTIO_SCSI_BACKEND_OK = 0,
    HS_COMMON_VIRTIO_SCSI_BACKEND_PENDING = 1,
    HS_COMMON_VIRTIO_SCSI_BACKEND_ERROR = 2
} hs_common_virtio_scsi_backend_status_t;

typedef struct hs_common_virtio_scsi_cmd_result
{
    uint32_t sense_len;
    uint32_t residual;
    uint16_t status_qualifier;
    uint8_t status;
    uint8_t response;
    uint32_t data_in_len;
} hs_common_virtio_scsi_cmd_result_t;

/** \brief 初始化 SCSI 命令结果结构体
 *
 * \param result 命令结果结构体指针（可为空，为空时使用默认成功结果）
 */
void hs_common_virtio_scsi_cmd_result_init(hs_common_virtio_scsi_cmd_result_t *result);
/** \brief 设置 SCSI 命令结果字段
 *
 * \param result 命令结果结构体指针（可为空，为空时使用默认成功结果）
 * \param sense_len Sense 数据长度（字节；set 为输入，get 为输出指针，可为空）
 * \param residual 剩余未传输字节数（set 为输入，get 为输出指针，可为空）
 * \param status_qualifier SCSI 状态限定符（set 为输入，get 为输出指针，可为空）
 * \param status SCSI 状态码（set 为输入，get 为输出指针，可为空）
 * \param response SCSI 响应码（complete/set 为输入；get 为输出指针，可为空）
 * \param data_in_len 数据输入长度（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_cmd_result_set(hs_common_virtio_scsi_cmd_result_t *result,
        uint32_t sense_len, uint32_t residual, uint16_t status_qualifier,
        uint8_t status, uint8_t response, uint32_t data_in_len);
/** \brief 获取 SCSI 命令结果字段
 *
 * \param result 命令结果源结构体指针（可为空；为空时输出零值）
 * \param sense_len Sense 数据长度（字节；set 为输入，get 为输出指针，可为空）
 * \param residual 剩余未传输字节数（set 为输入，get 为输出指针，可为空）
 * \param status_qualifier SCSI 状态限定符（set 为输入，get 为输出指针，可为空）
 * \param status SCSI 状态码（set 为输入，get 为输出指针，可为空）
 * \param response SCSI 响应码（complete/set 为输入；get 为输出指针，可为空）
 * \param data_in_len 数据输入长度（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_cmd_result_get(const hs_common_virtio_scsi_cmd_result_t *result,
        uint32_t *sense_len, uint32_t *residual, uint16_t *status_qualifier,
        uint8_t *status, uint8_t *response, uint32_t *data_in_len);

typedef struct hs_common_virtio_scsi_t hs_common_virtio_scsi_t;

typedef struct hs_common_virtio_scsi_req_view
{
    uint8_t lun[8];
    uint64_t id;
    uint8_t task_attr;
    uint8_t prio;
    uint8_t crn;
    uint32_t cdb_size;
    uint32_t sense_size;
    uint32_t pi_bytesout;
    uint32_t pi_bytesin;
    uint32_t dataout_len;
    uint32_t datain_len;
    uint32_t readable_len;
    uint32_t writable_len;
    uint32_t bidirectional;
    uint32_t legacy;
    uint32_t dataout_offset;
    uint32_t datain_offset;
} hs_common_virtio_scsi_req_view_t;

/** \brief 初始化 SCSI 请求视图结构体
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 */
void hs_common_virtio_scsi_req_view_init(hs_common_virtio_scsi_req_view_t *view);
/** \brief 设置 SCSI 请求视图的请求头字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param lun 8 字节 LUN 数组（set/注入为输入，可为空按全零处理；get 为输出指针，可为空）
 * \param id 命令/请求唯一 ID（set 为输入，get 为输出指针，可为空）
 * \param task_attr 任务属性（set 为输入，get 为输出指针，可为空）
 * \param prio 任务优先级（set 为输入，get 为输出指针，可为空）
 * \param crn 命令参考号(CRN)（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_req_view_set_header(hs_common_virtio_scsi_req_view_t *view,
        const uint8_t lun[8], uint64_t id, uint8_t task_attr, uint8_t prio, uint8_t crn);
/** \brief 获取 SCSI 请求视图的请求头字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param lun 8 字节 LUN 数组（set/注入为输入，可为空按全零处理；get 为输出指针，可为空）
 * \param id 命令/请求唯一 ID（set 为输入，get 为输出指针，可为空）
 * \param task_attr 任务属性（set 为输入，get 为输出指针，可为空）
 * \param prio 任务优先级（set 为输入，get 为输出指针，可为空）
 * \param crn 命令参考号(CRN)（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_req_view_get_header(const hs_common_virtio_scsi_req_view_t *view,
        uint8_t lun[8], uint64_t *id, uint8_t *task_attr, uint8_t *prio, uint8_t *crn);
/** \brief 设置 SCSI 请求视图的布局字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param cdb_size CDB 大小（字节；set 为输入，get 为输出指针，可为空）
 * \param sense_size Sense 缓冲区大小（字节；set 为输入，get 为输出指针，可为空）
 * \param readable_len 可读数据长度（字节；set 为输入，get 为输出指针，可为空）
 * \param writable_len 可写数据长度（字节；set 为输入，get 为输出指针，可为空）
 * \param legacy 是否为 legacy 布局（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_req_view_set_layout(hs_common_virtio_scsi_req_view_t *view,
        uint32_t cdb_size, uint32_t sense_size,
        uint32_t readable_len, uint32_t writable_len, uint32_t legacy);
/** \brief 获取 SCSI 请求视图的布局字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param cdb_size CDB 大小（字节；set 为输入，get 为输出指针，可为空）
 * \param sense_size Sense 缓冲区大小（字节；set 为输入，get 为输出指针，可为空）
 * \param readable_len 可读数据长度（字节；set 为输入，get 为输出指针，可为空）
 * \param writable_len 可写数据长度（字节；set 为输入，get 为输出指针，可为空）
 * \param legacy 是否为 legacy 布局（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_req_view_get_layout(const hs_common_virtio_scsi_req_view_t *view,
        uint32_t *cdb_size, uint32_t *sense_size,
        uint32_t *readable_len, uint32_t *writable_len, uint32_t *legacy);
/** \brief 设置 SCSI 请求视图的传输字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param pi_bytesout 输出端 T10 PI 字节数（set 为输入，get 为输出指针，可为空）
 * \param pi_bytesin 输入端 T10 PI 字节数（set 为输入，get 为输出指针，可为空）
 * \param dataout_len 数据输出长度（字节；set 为输入，get 为输出指针，可为空）
 * \param datain_len 数据输入长度（字节；set 为输入，get 为输出指针，可为空）
 * \param bidirectional 是否双向传输标志（0/1；set 为输入，get 为输出指针，可为空）
 * \param dataout_offset 数据输出偏移（字节；set 为输入，get 为输出指针，可为空）
 * \param datain_offset 数据输入偏移（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_req_view_set_transfer(hs_common_virtio_scsi_req_view_t *view,
        uint32_t pi_bytesout, uint32_t pi_bytesin,
        uint32_t dataout_len, uint32_t datain_len, uint32_t bidirectional,
        uint32_t dataout_offset, uint32_t datain_offset);
/** \brief 获取 SCSI 请求视图的传输字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param pi_bytesout 输出端 T10 PI 字节数（set 为输入，get 为输出指针，可为空）
 * \param pi_bytesin 输入端 T10 PI 字节数（set 为输入，get 为输出指针，可为空）
 * \param dataout_len 数据输出长度（字节；set 为输入，get 为输出指针，可为空）
 * \param datain_len 数据输入长度（字节；set 为输入，get 为输出指针，可为空）
 * \param bidirectional 是否双向传输标志（0/1；set 为输入，get 为输出指针，可为空）
 * \param dataout_offset 数据输出偏移（字节；set 为输入，get 为输出指针，可为空）
 * \param datain_offset 数据输入偏移（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_req_view_get_transfer(const hs_common_virtio_scsi_req_view_t *view,
        uint32_t *pi_bytesout, uint32_t *pi_bytesin,
        uint32_t *dataout_len, uint32_t *datain_len, uint32_t *bidirectional,
        uint32_t *dataout_offset, uint32_t *datain_offset);

typedef struct hs_common_virtio_scsi_ctrl_view
{
    uint32_t type;
    uint32_t subtype;
    uint8_t lun[8];
    uint64_t id;
    uint32_t event_requested;
    uint32_t legacy;
} hs_common_virtio_scsi_ctrl_view_t;

/** \brief 初始化 SCSI 控制请求视图结构体
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 */
void hs_common_virtio_scsi_ctrl_view_init(hs_common_virtio_scsi_ctrl_view_t *view);
/** \brief 设置 SCSI 控制请求视图字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param type 控制请求类型（HS_COMMON_VIRTIO_SCSI_T_*）（set 为输入，get 为输出指针，可为空）
 * \param subtype 控制请求子类型（set 为输入，get 为输出指针，可为空）
 * \param lun 8 字节 LUN 数组（set/注入为输入，可为空按全零处理；get 为输出指针，可为空）
 * \param id 命令/请求唯一 ID（set 为输入，get 为输出指针，可为空）
 * \param event_requested 请求订阅的事件位掩码（set 为输入，get 为输出指针，可为空）
 * \param legacy 是否为 legacy 布局（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_ctrl_view_set(hs_common_virtio_scsi_ctrl_view_t *view,
        uint32_t type, uint32_t subtype, const uint8_t lun[8],
        uint64_t id, uint32_t event_requested, uint32_t legacy);
/** \brief 获取 SCSI 控制请求视图字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param type 控制请求类型（HS_COMMON_VIRTIO_SCSI_T_*）（set 为输入，get 为输出指针，可为空）
 * \param subtype 控制请求子类型（set 为输入，get 为输出指针，可为空）
 * \param lun 8 字节 LUN 数组（set/注入为输入，可为空按全零处理；get 为输出指针，可为空）
 * \param id 命令/请求唯一 ID（set 为输入，get 为输出指针，可为空）
 * \param event_requested 请求订阅的事件位掩码（set 为输入，get 为输出指针，可为空）
 * \param legacy 是否为 legacy 布局（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_ctrl_view_get(const hs_common_virtio_scsi_ctrl_view_t *view,
        uint32_t *type, uint32_t *subtype, uint8_t lun[8],
        uint64_t *id, uint32_t *event_requested, uint32_t *legacy);

typedef hs_common_virtio_scsi_backend_status_t (*hs_common_virtio_scsi_submit_callback_t)(
        hs_common_virtio_scsi_t *dev,
        const hs_common_virtio_scsi_req_view_t *req_view,
        uint64_t token, void *ctx);
typedef hs_common_virtio_scsi_backend_status_t (*hs_common_virtio_scsi_tmf_callback_t)(
        hs_common_virtio_scsi_t *dev,
        const hs_common_virtio_scsi_ctrl_view_t *ctrl_view,
        uint64_t token, void *ctx, uint8_t *response);
typedef hs_common_virtio_scsi_backend_status_t (*hs_common_virtio_scsi_an_callback_t)(
        hs_common_virtio_scsi_t *dev,
        const hs_common_virtio_scsi_ctrl_view_t *ctrl_view,
        uint64_t token, void *ctx, uint32_t *event_actual, uint8_t *response);
typedef bool (*hs_common_virtio_scsi_lun_info_callback_t)(
        hs_common_virtio_scsi_t *dev, const uint8_t lun[8],
        hs_common_virtio_scsi_lun_info_t *info);
typedef void (*hs_common_virtio_scsi_cancel_callback_t)(
        hs_common_virtio_scsi_t *dev, uint64_t token, void *ctx);
typedef void (*hs_common_virtio_scsi_reset_callback_t)(hs_common_virtio_scsi_t *dev);
typedef void (*hs_common_virtio_scsi_poll_callback_t)(hs_common_virtio_scsi_t *dev);
typedef void (*hs_common_virtio_scsi_deinit_callback_t)(hs_common_virtio_scsi_t *dev);

typedef struct hs_common_virtio_scsi_backend
{
    void *usr;
    const hs_common_virtio_scsi_backend_config_t *config;
    hs_common_virtio_scsi_submit_callback_t submit;
    hs_common_virtio_scsi_tmf_callback_t tmf;
    hs_common_virtio_scsi_an_callback_t an;
    hs_common_virtio_scsi_lun_info_callback_t lun_info;
    hs_common_virtio_scsi_cancel_callback_t cancel;
    hs_common_virtio_scsi_reset_callback_t reset;
    hs_common_virtio_scsi_poll_callback_t poll;
    hs_common_virtio_scsi_deinit_callback_t deinit;
} hs_common_virtio_scsi_backend_t;

/** \brief 初始化 scsi 后端结构体
 *
 * \param backend 后端结构体指针；为空时安全返回
 */
void hs_common_virtio_scsi_backend_init(hs_common_virtio_scsi_backend_t *backend);
/** \brief 设置 scsi 后端用户参数
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param usr 后端用户参数指针（可为空）
 */
void hs_common_virtio_scsi_backend_set_usr(hs_common_virtio_scsi_backend_t *backend, void *usr);
/** \brief 获取 scsi 后端用户参数
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \return 返回后端用户参数；backend 为空时返回 NULL
 */
void *hs_common_virtio_scsi_backend_get_usr(const hs_common_virtio_scsi_backend_t *backend);
/** \brief 设置 scsi 后端配置指针
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param config 后端配置结构体指针（可为空，表示不关联配置）
 */
void hs_common_virtio_scsi_backend_set_config(hs_common_virtio_scsi_backend_t *backend,
        const hs_common_virtio_scsi_backend_config_t *config);
/** \brief 获取 scsi 后端配置指针
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \return 返回后端配置指针；backend 为空时返回 NULL
 */
const hs_common_virtio_scsi_backend_config_t *hs_common_virtio_scsi_backend_get_config(
        const hs_common_virtio_scsi_backend_t *backend);
/** \brief 设置 scsi 后端的请求提交回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param submit 请求提交回调函数，可为空表示不提供
 */
void hs_common_virtio_scsi_backend_set_request_callbacks(
        hs_common_virtio_scsi_backend_t *backend,
        hs_common_virtio_scsi_submit_callback_t submit);
/** \brief 获取 scsi 后端的请求提交回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param submit 请求提交回调函数输出指针，可为空
 */
void hs_common_virtio_scsi_backend_get_request_callbacks(
        const hs_common_virtio_scsi_backend_t *backend,
        hs_common_virtio_scsi_submit_callback_t *submit);
/** \brief 设置 scsi 后端的任务管理与异步事件回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param tmf 任务管理(TMF)请求回调函数，可为空表示不提供
 * \param an 异步事件(AN)请求回调函数，可为空表示不提供
 */
void hs_common_virtio_scsi_backend_set_ctrl_callbacks(
        hs_common_virtio_scsi_backend_t *backend,
        hs_common_virtio_scsi_tmf_callback_t tmf,
        hs_common_virtio_scsi_an_callback_t an);
/** \brief 获取 scsi 后端的任务管理与异步事件回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param tmf 任务管理(TMF)请求回调函数输出指针，可为空
 * \param an 异步事件(AN)请求回调函数输出指针，可为空
 */
void hs_common_virtio_scsi_backend_get_ctrl_callbacks(
        const hs_common_virtio_scsi_backend_t *backend,
        hs_common_virtio_scsi_tmf_callback_t *tmf,
        hs_common_virtio_scsi_an_callback_t *an);
/** \brief 设置 scsi 后端的LUN 信息查询回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param lun_info LUN 信息查询回调函数，可为空表示不提供
 */
void hs_common_virtio_scsi_backend_set_lun_callbacks(
        hs_common_virtio_scsi_backend_t *backend,
        hs_common_virtio_scsi_lun_info_callback_t lun_info);
/** \brief 获取 scsi 后端的LUN 信息查询回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param lun_info LUN 信息查询回调函数输出指针，可为空
 */
void hs_common_virtio_scsi_backend_get_lun_callbacks(
        const hs_common_virtio_scsi_backend_t *backend,
        hs_common_virtio_scsi_lun_info_callback_t *lun_info);
/** \brief 设置 scsi 后端的异步取消与轮询回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param cancel 异步请求取消回调函数，可为空表示不提供
 * \param poll 异步完成轮询回调函数，可为空表示不提供
 */
void hs_common_virtio_scsi_backend_set_async_callbacks(
        hs_common_virtio_scsi_backend_t *backend,
        hs_common_virtio_scsi_cancel_callback_t cancel,
        hs_common_virtio_scsi_poll_callback_t poll);
/** \brief 获取 scsi 后端的异步取消与轮询回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param cancel 异步请求取消回调函数输出指针，可为空
 * \param poll 异步完成轮询回调函数输出指针，可为空
 */
void hs_common_virtio_scsi_backend_get_async_callbacks(
        const hs_common_virtio_scsi_backend_t *backend,
        hs_common_virtio_scsi_cancel_callback_t *cancel,
        hs_common_virtio_scsi_poll_callback_t *poll);
/** \brief 设置 scsi 后端的复位与反初始化回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param reset 设备复位回调函数，可为空表示不提供
 * \param deinit 设备反初始化回调函数，可为空表示不提供
 */
void hs_common_virtio_scsi_backend_set_lifecycle_callbacks(
        hs_common_virtio_scsi_backend_t *backend,
        hs_common_virtio_scsi_reset_callback_t reset,
        hs_common_virtio_scsi_deinit_callback_t deinit);
/** \brief 获取 scsi 后端的复位与反初始化回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param reset 设备复位回调函数输出指针，可为空
 * \param deinit 设备反初始化回调函数输出指针，可为空
 */
void hs_common_virtio_scsi_backend_get_lifecycle_callbacks(
        const hs_common_virtio_scsi_backend_t *backend,
        hs_common_virtio_scsi_reset_callback_t *reset,
        hs_common_virtio_scsi_deinit_callback_t *deinit);


#define VIRTIO_SCSI_SLOT_IDLE 0u
#define VIRTIO_SCSI_SLOT_ACTIVE 1u

typedef struct hs_common_virtio_scsi_slot
{
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t state;
    uint32_t queue_index;
    uint32_t pool_index;
    uint32_t order;
    uint32_t legacy;
    uint32_t is_ctrl;
    uint32_t ctrl_type;
    uint32_t ctrl_subtype;
    uint32_t event_requested;
    uint32_t event_actual;
    uint32_t ctrl_response;
    uint32_t cdb_size;
    uint32_t sense_size;
    uint32_t readable_len;
    uint32_t writable_len;
    uint32_t pi_bytesout;
    uint32_t pi_bytesin;
    uint32_t dataout_len;
    uint32_t datain_len;
    uint32_t dataout_offset;
    uint32_t datain_offset;
    uint32_t need;
    uint8_t lun[8];
    uint64_t id;
    uint8_t task_attr;
    uint8_t prio;
    uint8_t crn;
    uint32_t done;
    uint32_t has_result;
    uint32_t tmf_canceled;
    hs_common_virtio_scsi_cmd_result_t result;
} hs_common_virtio_scsi_slot_t;

typedef struct hs_common_virtio_scsi_event
{
    uint32_t event;
    uint8_t lun[8];
    uint32_t reason;
} hs_common_virtio_scsi_event_t;

/** \brief 初始化 SCSI 事件结构体
 *
 * \param event SCSI 事件结构体指针；为空时无操作或输出零值
 */
void hs_common_virtio_scsi_event_init(hs_common_virtio_scsi_event_t *event);
/** \brief 设置 SCSI 事件字段
 *
 * \param event SCSI 事件结构体指针；为空时无操作或输出零值
 * \param type 事件类型码（HS_COMMON_VIRTIO_SCSI_T_*）（set 为输入，get 为输出指针，可为空）
 * \param lun 8 字节 LUN 数组（set/注入为输入，可为空按全零处理；get 为输出指针，可为空）
 * \param reason 事件原因码（set/注入为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_event_set(hs_common_virtio_scsi_event_t *event,
        uint32_t type, const uint8_t lun[8], uint32_t reason);
/** \brief 获取 SCSI 事件字段
 *
 * \param event SCSI 事件结构体指针；为空时无操作或输出零值
 * \param type 事件类型码（HS_COMMON_VIRTIO_SCSI_T_*）（set 为输入，get 为输出指针，可为空）
 * \param lun 8 字节 LUN 数组（set/注入为输入，可为空按全零处理；get 为输出指针，可为空）
 * \param reason 事件原因码（set/注入为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_event_get(const hs_common_virtio_scsi_event_t *event,
        uint32_t *type, uint8_t lun[8], uint32_t *reason);

typedef struct hs_common_virtio_scsi_subscription
{
    uint8_t lun[8];
    uint32_t mask;
    uint32_t valid;
} hs_common_virtio_scsi_subscription_t;

/** \brief 初始化 SCSI 事件订阅结构体
 *
 * \param subscription SCSI 事件订阅结构体指针；为空时无操作或输出零值
 */
void hs_common_virtio_scsi_subscription_init(
        hs_common_virtio_scsi_subscription_t *subscription);
/** \brief 设置 SCSI 事件订阅字段
 *
 * \param subscription SCSI 事件订阅结构体指针；为空时无操作或输出零值
 * \param lun 8 字节 LUN 数组（set/注入为输入，可为空按全零处理；get 为输出指针，可为空）
 * \param mask 事件订阅掩码（set 为输入，get 为输出指针，可为空）
 * \param valid 订阅有效标志（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_subscription_set(
        hs_common_virtio_scsi_subscription_t *subscription,
        const uint8_t lun[8], uint32_t mask, uint32_t valid);
/** \brief 获取 SCSI 事件订阅字段
 *
 * \param subscription SCSI 事件订阅结构体指针；为空时无操作或输出零值
 * \param lun 8 字节 LUN 数组（set/注入为输入，可为空按全零处理；get 为输出指针，可为空）
 * \param mask 事件订阅掩码（set 为输入，get 为输出指针，可为空）
 * \param valid 订阅有效标志（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_scsi_subscription_get(
        const hs_common_virtio_scsi_subscription_t *subscription,
        uint8_t lun[8], uint32_t *mask, uint32_t *valid);

struct hs_common_virtio_scsi_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_scsi_backend_t *backend;
    hs_common_virtio_scsi_backend_t backend_copy;
    hs_common_virtio_scsi_backend_config_t config;
    hs_common_virtio_scsi_slot_t ctrl_slots[HS_COMMON_VIRTIO_SCSI_CTRL_SLOTS];
    hs_common_virtio_scsi_slot_t req_slots[HS_COMMON_VIRTIO_SCSI_MAX_QUEUES]
            [HS_COMMON_VIRTIO_SCSI_REQ_SLOTS];
    uint64_t next_token;
    uint32_t next_order;
    uint32_t sense_size;
    uint32_t cdb_size;
    hs_common_virtio_scsi_event_t pending_events[HS_COMMON_VIRTIO_SCSI_PENDING_EVENTS];
    uint32_t pending_event_count;
    hs_common_virtio_scsi_subscription_t
            subscriptions[HS_COMMON_VIRTIO_SCSI_MAX_SUBSCRIPTIONS];
    struct
    {
        uint32_t events_dropped : 1;
        uint32_t reserved_flags : 31;
    } flags;
};

typedef struct hs_common_virtio_scsi_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_scsi_runtime_t;

/** \brief 初始化 scsi 运行时参数结构体并设置默认传输版本
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 */
void hs_common_virtio_scsi_runtime_init(hs_common_virtio_scsi_runtime_t *runtime);
/** \brief 设置 scsi 运行时 I/O 回调、锁与中断
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \param mem guest 内存回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param lock 锁回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param irq 中断回调函数指针（set 时可为空；get 时输出指针可为空）
 * \param irq_usr 中断回调用户参数（set 时原样保存；get 时输出指针可为空）
 */
void hs_common_virtio_scsi_runtime_set_io(hs_common_virtio_scsi_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/** \brief 获取 scsi 运行时 I/O 回调、锁与中断
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \param mem guest 内存回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param lock 锁回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param irq 中断回调函数指针（set 时可为空；get 时输出指针可为空）
 * \param irq_usr 中断回调用户参数（set 时原样保存；get 时输出指针可为空）
 */
void hs_common_virtio_scsi_runtime_get_io(const hs_common_virtio_scsi_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/** \brief 设置 scsi 运行时 MMIO 传输版本
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \param transport_version MMIO 传输版本（如 HS_COMMON_VIRTIO_MMIO_VERSION_3）
 */
void hs_common_virtio_scsi_runtime_set_transport_version(
        hs_common_virtio_scsi_runtime_t *runtime, uint32_t transport_version);
/** \brief 获取 scsi 运行时 MMIO 传输版本
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \return 返回当前 MMIO 传输版本；runtime 为空时返回 0
 */
uint32_t hs_common_virtio_scsi_runtime_get_transport_version(
        const hs_common_virtio_scsi_runtime_t *runtime);

/** \brief 获取 scsi 设备结构体所需字节数
 *
 * \return 返回 scsi 设备结构体所需的字节数
 */
size_t hs_common_virtio_scsi_get_size(void);
/** \brief 初始化 scsi 设备
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param backend 后端结构体指针，不可为空（提供配置与回调）
 * \param runtime 运行时结构体指针，不可为空（提供 I/O、锁与中断配置）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数非法或初始化失败返回相应错误码
 */
hs_common_virtio_error_t hs_common_virtio_scsi_init(hs_common_virtio_scsi_t *dev,
        const hs_common_virtio_scsi_backend_t *backend,
        const hs_common_virtio_scsi_runtime_t *runtime);
/** \brief 反初始化 scsi 设备并释放资源
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 */
void hs_common_virtio_scsi_deinit(hs_common_virtio_scsi_t *dev);
/** \brief 执行一次 scsi 设备轮询循环
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；dev 为空返回 HS_COMMON_VIRTIO_ERR_INVALID_ARG
 */
hs_common_virtio_error_t hs_common_virtio_scsi_loop(hs_common_virtio_scsi_t *dev);

/** \brief 向 scsi 设备注入异步事件（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param event 事件类型码（HS_COMMON_VIRTIO_SCSI_T_*）
 * \param lun 8 字节 LUN 数组（set/注入为输入，可为空按全零处理；get 为输出指针，可为空）
 * \param reason 事件原因码（set/注入为输入，get 为输出指针，可为空）
 * \return 事件成功入队或投递返回 true；dev 为空、事件无效或未投递返回 false
 */
bool hs_common_virtio_scsi_event_inject(hs_common_virtio_scsi_t *dev,
        uint32_t event, const uint8_t lun[8], uint32_t reason);
/** \brief 在持锁状态下向 scsi 设备注入异步事件
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param event 事件类型码（HS_COMMON_VIRTIO_SCSI_T_*）
 * \param lun 8 字节 LUN 数组（set/注入为输入，可为空按全零处理；get 为输出指针，可为空）
 * \param reason 事件原因码（set/注入为输入，get 为输出指针，可为空）
 * \return 事件成功入队或投递返回 true；dev 为空、事件无效或未投递返回 false
 */
bool hs_common_virtio_scsi_event_inject_locked(hs_common_virtio_scsi_t *dev,
        uint32_t event, const uint8_t lun[8], uint32_t reason);

/** \brief 在持锁状态下从 scsi 请求可读区读取数据
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param offset 请求数据偏移（字节）
 * \param buf 输出数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_scsi_req_read_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len);
/** \brief 在持锁状态下向 scsi 请求可写区写入数据
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param offset 请求数据偏移（字节）
 * \param buf 输入数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_scsi_req_write_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t offset, const void *buf, uint32_t len);
/** \brief 在持锁状态下读取 scsi 请求 CDB
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param buf 输出数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_scsi_req_read_cdb_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint8_t *buf, uint32_t len);
/** \brief 在持锁状态下读取 scsi 请求数据输出区
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param off 数据区偏移（字节）
 * \param buf 输出数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_scsi_req_read_dataout_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, void *buf, uint32_t len);
/** \brief 在持锁状态下写入 scsi 请求数据输入区
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param off 数据区偏移（字节）
 * \param buf 输入数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_scsi_req_write_datain_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, const void *buf, uint32_t len);
/** \brief 在持锁状态下写入 scsi 请求 Sense 区
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param off 数据区偏移（字节）
 * \param buf 输入数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_scsi_req_write_sense_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, const void *buf, uint32_t len);
/** \brief 在持锁状态下写入 scsi 请求 PI 输入区
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param off 数据区偏移（字节）
 * \param buf 输入数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_scsi_req_write_pi_in_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, const void *buf, uint32_t len);
/** \brief 从 scsi 请求可读区读取数据（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param offset 请求数据偏移（字节）
 * \param buf 输出数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_scsi_req_read(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len);
/** \brief 向 scsi 请求可写区写入数据（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param offset 请求数据偏移（字节）
 * \param buf 输入数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_scsi_req_write(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t offset, const void *buf, uint32_t len);
/** \brief 读取 scsi 请求 CDB（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param buf 输出数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_scsi_req_read_cdb(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint8_t *buf, uint32_t len);
/** \brief 读取 scsi 请求数据输出区（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param off 数据区偏移（字节）
 * \param buf 输出数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_scsi_req_read_dataout(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, void *buf, uint32_t len);
/** \brief 写入 scsi 请求数据输入区（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param off 数据区偏移（字节）
 * \param buf 输入数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_scsi_req_write_datain(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, const void *buf, uint32_t len);
/** \brief 写入 scsi 请求 Sense 区（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param off 数据区偏移（字节）
 * \param buf 输入数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_scsi_req_write_sense(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, const void *buf, uint32_t len);
/** \brief 写入 scsi 请求 PI 输入区（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param off 数据区偏移（字节）
 * \param buf 输入数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_scsi_req_write_pi_in(hs_common_virtio_scsi_t *dev, uint64_t token,
        uint32_t off, const void *buf, uint32_t len);
/** \brief 在持锁状态下完成 scsi 请求
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param ctx 后端请求上下文指针（可为空；非空时需与设备内部上下文一致）
 * \param result 命令结果结构体指针（可为空，为空时使用默认成功结果）
 */
void hs_common_virtio_scsi_req_complete_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        void *ctx, const hs_common_virtio_scsi_cmd_result_t *result);
/** \brief 在持锁状态下完成 scsi 控制请求
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param ctx 后端请求上下文指针（可为空；非空时需与设备内部上下文一致）
 * \param response SCSI 响应码（complete/set 为输入；get 为输出指针，可为空）
 * \param event_actual 控制请求实际返回事件数/值（AN 查询或订阅使用）
 */
void hs_common_virtio_scsi_ctrl_complete_locked(hs_common_virtio_scsi_t *dev, uint64_t token,
        void *ctx, uint8_t response, uint32_t event_actual);
/** \brief 完成 scsi 请求（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param ctx 后端请求上下文指针（可为空；非空时需与设备内部上下文一致）
 * \param result 命令结果结构体指针（可为空，为空时使用默认成功结果）
 */
void hs_common_virtio_scsi_req_complete(hs_common_virtio_scsi_t *dev, uint64_t token,
        void *ctx, const hs_common_virtio_scsi_cmd_result_t *result);
/** \brief 完成 scsi 控制请求（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param ctx 后端请求上下文指针（可为空；非空时需与设备内部上下文一致）
 * \param response SCSI 响应码（complete/set 为输入；get 为输出指针，可为空）
 * \param event_actual 控制请求实际返回事件数/值（AN 查询或订阅使用）
 */
void hs_common_virtio_scsi_ctrl_complete(hs_common_virtio_scsi_t *dev, uint64_t token,
        void *ctx, uint8_t response, uint32_t event_actual);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_SCSI_H__
