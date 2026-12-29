/***************************************************************
 * Name:      virtio_blk.h
 * Purpose:   声明virtio-blk设备接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_DEVICE_BLK_H__
#define __HS_COMMON_VIRTIO_DEVICE_BLK_H__
#include "../../virtio.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HS_COMMON_VIRTIO_BLK_MAX_QUEUES
#define HS_COMMON_VIRTIO_BLK_MAX_QUEUES 4u
#endif
#ifndef HS_COMMON_VIRTIO_BLK_QUEUE_SIZE_MAX
#define HS_COMMON_VIRTIO_BLK_QUEUE_SIZE_MAX 64u
#endif
#ifndef HS_COMMON_VIRTIO_BLK_REQ_SLOTS
#define HS_COMMON_VIRTIO_BLK_REQ_SLOTS 16u
#endif
#ifndef HS_COMMON_VIRTIO_BLK_MAX_ZONES
#define HS_COMMON_VIRTIO_BLK_MAX_ZONES 256u
#endif
#define HS_COMMON_VIRTIO_BLK_ROLE_REQUEST 1u
#define HS_COMMON_VIRTIO_BLK_REQ_HDR_SIZE 16u
#define HS_COMMON_VIRTIO_BLK_ID_BYTES 20u

#define HS_COMMON_VIRTIO_BLK_F_BARRIER 0u
#define HS_COMMON_VIRTIO_BLK_F_SIZE_MAX 1u
#define HS_COMMON_VIRTIO_BLK_F_SEG_MAX 2u
#define HS_COMMON_VIRTIO_BLK_F_GEOMETRY 4u
#define HS_COMMON_VIRTIO_BLK_F_RO 5u
#define HS_COMMON_VIRTIO_BLK_F_BLK_SIZE 6u
#define HS_COMMON_VIRTIO_BLK_F_SCSI 7u
#define HS_COMMON_VIRTIO_BLK_F_FLUSH 9u
#define HS_COMMON_VIRTIO_BLK_F_TOPOLOGY 10u
#define HS_COMMON_VIRTIO_BLK_F_CONFIG_WCE 11u
#define HS_COMMON_VIRTIO_BLK_F_MQ 12u
#define HS_COMMON_VIRTIO_BLK_F_DISCARD 13u
#define HS_COMMON_VIRTIO_BLK_F_WRITE_ZEROES 14u
#define HS_COMMON_VIRTIO_BLK_F_LIFETIME 15u
#define HS_COMMON_VIRTIO_BLK_F_SECURE_ERASE 16u
#define HS_COMMON_VIRTIO_BLK_F_ZONED 17u
#define HS_COMMON_VIRTIO_BLK_F_REQ_FLAGS 18u
#define HS_COMMON_VIRTIO_BLK_F_REQ_FLAGS_OUT_FUA 19u

#define HS_COMMON_VIRTIO_BLK_T_IN 0u
#define HS_COMMON_VIRTIO_BLK_T_OUT 1u
#define HS_COMMON_VIRTIO_BLK_T_SCSI_CMD 2u
#define HS_COMMON_VIRTIO_BLK_T_SCSI_CMD_OUT 3u
#define HS_COMMON_VIRTIO_BLK_T_FLUSH 4u
#define HS_COMMON_VIRTIO_BLK_T_FLUSH_OUT 5u
#define HS_COMMON_VIRTIO_BLK_T_GET_ID 8u
#define HS_COMMON_VIRTIO_BLK_T_GET_LIFETIME 10u
#define HS_COMMON_VIRTIO_BLK_T_DISCARD 11u
#define HS_COMMON_VIRTIO_BLK_T_WRITE_ZEROES 13u
#define HS_COMMON_VIRTIO_BLK_T_SECURE_ERASE 14u
#define HS_COMMON_VIRTIO_BLK_T_ZONE_APPEND 15u
#define HS_COMMON_VIRTIO_BLK_T_ZONE_REPORT 16u
#define HS_COMMON_VIRTIO_BLK_T_ZONE_OPEN 18u
#define HS_COMMON_VIRTIO_BLK_T_ZONE_CLOSE 20u
#define HS_COMMON_VIRTIO_BLK_T_ZONE_FINISH 22u
#define HS_COMMON_VIRTIO_BLK_T_ZONE_RESET 24u
#define HS_COMMON_VIRTIO_BLK_T_ZONE_RESET_ALL 26u
#define HS_COMMON_VIRTIO_BLK_T_BARRIER 0x80000000u

#define HS_COMMON_VIRTIO_BLK_S_OK 0u
#define HS_COMMON_VIRTIO_BLK_S_IOERR 1u
#define HS_COMMON_VIRTIO_BLK_S_UNSUPP 2u
#define HS_COMMON_VIRTIO_BLK_S_ZONE_INVALID_CMD 3u
#define HS_COMMON_VIRTIO_BLK_S_ZONE_UNALIGNED_WP 4u
#define HS_COMMON_VIRTIO_BLK_S_ZONE_OPEN_RESOURCE 5u
#define HS_COMMON_VIRTIO_BLK_S_ZONE_ACTIVE_RESOURCE 6u

#define HS_COMMON_VIRTIO_BLK_Z_NONE 0u
#define HS_COMMON_VIRTIO_BLK_Z_HM 1u
#define HS_COMMON_VIRTIO_BLK_Z_HA 2u
#define HS_COMMON_VIRTIO_BLK_ZT_CONV 1u
#define HS_COMMON_VIRTIO_BLK_ZT_SWR 2u
#define HS_COMMON_VIRTIO_BLK_ZT_SWP 3u
#define HS_COMMON_VIRTIO_BLK_ZS_NOT_WP 0u
#define HS_COMMON_VIRTIO_BLK_ZS_EMPTY 1u
#define HS_COMMON_VIRTIO_BLK_ZS_IOPEN 2u
#define HS_COMMON_VIRTIO_BLK_ZS_EOPEN 3u
#define HS_COMMON_VIRTIO_BLK_ZS_CLOSED 4u
#define HS_COMMON_VIRTIO_BLK_ZS_RDONLY 13u
#define HS_COMMON_VIRTIO_BLK_ZS_FULL 14u
#define HS_COMMON_VIRTIO_BLK_ZS_OFFLINE 15u
#define HS_COMMON_VIRTIO_BLK_PRE_EOL_INFO_UNDEFINED 0u
#define HS_COMMON_VIRTIO_BLK_PRE_EOL_INFO_NORMAL 1u
#define HS_COMMON_VIRTIO_BLK_PRE_EOL_INFO_WARNING 2u
#define HS_COMMON_VIRTIO_BLK_PRE_EOL_INFO_URGENT 3u
#define HS_COMMON_VIRTIO_BLK_REQ_FLAG_OUT_FUA 0u

typedef struct hs_common_virtio_blk_backend_config
{
    uint64_t capacity_sectors;
    uint32_t size_max;
    uint32_t seg_max;
    uint8_t geometry_valid;
    uint16_t geometry_cylinders;
    uint8_t geometry_heads;
    uint8_t geometry_sectors;
    uint32_t blk_size;
    uint8_t topology_valid;
    uint8_t physical_block_exp;
    uint8_t alignment_offset;
    uint16_t min_io_size;
    uint32_t opt_io_size;
    uint8_t read_only;
    uint8_t supports_flush;
    uint8_t supports_config_wce;
    uint8_t initial_writeback;
    uint16_t num_queues;
    uint8_t supports_discard;
    uint32_t max_discard_sectors;
    uint32_t max_discard_seg;
    uint32_t discard_sector_alignment;
    uint8_t supports_write_zeroes;
    uint32_t max_write_zeroes_sectors;
    uint32_t max_write_zeroes_seg;
    uint8_t write_zeroes_may_unmap;
    uint8_t supports_lifetime;
    uint8_t supports_secure_erase;
    uint32_t max_secure_erase_sectors;
    uint32_t max_secure_erase_seg;
    uint32_t secure_erase_sector_alignment;
    uint8_t zoned_model;
    uint32_t zone_sectors;
    uint32_t max_open_zones;
    uint32_t max_active_zones;
    uint32_t max_append_sectors;
    uint32_t write_granularity;
    uint8_t supports_req_flags;
    uint8_t supports_req_flags_fua;
    uint8_t id[20];
} hs_common_virtio_blk_backend_config_t;

/** \brief 初始化 blk 后端配置结构体并设置默认值
 *
 * \param config 后端配置结构体指针；为空时无操作
 */
void hs_common_virtio_blk_backend_config_init(hs_common_virtio_blk_backend_config_t *config);
/** \brief 设置 blk 后端配置的容量与单请求上限
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param capacity_sectors 容量扇区数（单位：512 字节扇区；set 为输入，get 为输出指针，可为空）
 * \param size_max 单请求最大字节数（set 为输入，get 为输出指针，可为空）
 * \param seg_max 最大描述符段数（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_set_capacity(hs_common_virtio_blk_backend_config_t *config,
        uint64_t capacity_sectors, uint32_t size_max, uint32_t seg_max);
/** \brief 获取 blk 后端配置的容量与单请求上限
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param capacity_sectors 容量扇区数（单位：512 字节扇区；set 为输入，get 为输出指针，可为空）
 * \param size_max 单请求最大字节数（set 为输入，get 为输出指针，可为空）
 * \param seg_max 最大描述符段数（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_get_capacity(
        const hs_common_virtio_blk_backend_config_t *config,
        uint64_t *capacity_sectors, uint32_t *size_max, uint32_t *seg_max);
/** \brief 设置 blk 后端配置的逻辑块大小
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param blk_size 逻辑块大小（字节；set 为输入，get 为返回值）
 */
void hs_common_virtio_blk_backend_config_set_block_size(
        hs_common_virtio_blk_backend_config_t *config, uint32_t blk_size);
/** \brief 获取 blk 后端配置的逻辑块大小
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \return 返回当前配置字段值；config 为空时返回 0
 */
uint32_t hs_common_virtio_blk_backend_config_get_block_size(
        const hs_common_virtio_blk_backend_config_t *config);
/** \brief 设置 blk 后端配置的队列数量
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param num_queues 队列数量（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_set_queues(
        hs_common_virtio_blk_backend_config_t *config, uint16_t num_queues);
/** \brief 获取 blk 后端配置的队列数量
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \return 返回当前配置字段值；config 为空时返回 0
 */
uint16_t hs_common_virtio_blk_backend_config_get_queues(
        const hs_common_virtio_blk_backend_config_t *config);
/** \brief 设置 blk 后端配置的只读与缓存写回配置
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param read_only 只读标志（0/1；set 为输入，get 为输出指针，可为空）
 * \param supports_flush 是否支持 FLUSH 特性（0/1；set 为输入，get 为输出指针，可为空）
 * \param supports_config_wce 是否支持 CONFIG_WCE 特性（0/1；set 为输入，get 为输出指针，可为空）
 * \param initial_writeback 初始写回缓存状态（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_set_cache(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t read_only, uint8_t supports_flush,
        uint8_t supports_config_wce, uint8_t initial_writeback);
/** \brief 获取 blk 后端配置的只读与缓存写回配置
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param read_only 只读标志（0/1；set 为输入，get 为输出指针，可为空）
 * \param supports_flush 是否支持 FLUSH 特性（0/1；set 为输入，get 为输出指针，可为空）
 * \param supports_config_wce 是否支持 CONFIG_WCE 特性（0/1；set 为输入，get 为输出指针，可为空）
 * \param initial_writeback 初始写回缓存状态（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_get_cache(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *read_only, uint8_t *supports_flush,
        uint8_t *supports_config_wce, uint8_t *initial_writeback);
/** \brief 设置 blk 后端配置的磁盘几何(CHS)配置
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param valid 有效标志（0/1；set 为输入，get 为输出指针，可为空）
 * \param cylinders 磁盘几何柱面数（set 为输入，get 为输出指针，可为空）
 * \param heads 磁盘几何磁头数（set 为输入，get 为输出指针，可为空）
 * \param sectors 几何每磁道扇区数（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_set_geometry(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t valid, uint16_t cylinders, uint8_t heads, uint8_t sectors);
/** \brief 获取 blk 后端配置的磁盘几何(CHS)配置
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param valid 有效标志（0/1；set 为输入，get 为输出指针，可为空）
 * \param cylinders 磁盘几何柱面数（set 为输入，get 为输出指针，可为空）
 * \param heads 磁盘几何磁头数（set 为输入，get 为输出指针，可为空）
 * \param sectors 几何每磁道扇区数（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_get_geometry(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *valid, uint16_t *cylinders, uint8_t *heads, uint8_t *sectors);
/** \brief 设置 blk 后端配置的拓扑配置
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param valid 有效标志（0/1；set 为输入，get 为输出指针，可为空）
 * \param physical_block_exp 物理块大小指数（set 为输入，get 为输出指针，可为空）
 * \param alignment_offset 对齐偏移（字节；set 为输入，get 为输出指针，可为空）
 * \param min_io_size 最小 I/O 大小（字节；set 为输入，get 为输出指针，可为空）
 * \param opt_io_size 最优 I/O 大小（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_set_topology(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t valid, uint8_t physical_block_exp, uint8_t alignment_offset,
        uint16_t min_io_size, uint32_t opt_io_size);
/** \brief 获取 blk 后端配置的拓扑配置
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param valid 有效标志（0/1；set 为输入，get 为输出指针，可为空）
 * \param physical_block_exp 物理块大小指数（set 为输入，get 为输出指针，可为空）
 * \param alignment_offset 对齐偏移（字节；set 为输入，get 为输出指针，可为空）
 * \param min_io_size 最小 I/O 大小（字节；set 为输入，get 为输出指针，可为空）
 * \param opt_io_size 最优 I/O 大小（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_get_topology(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *valid, uint8_t *physical_block_exp, uint8_t *alignment_offset,
        uint16_t *min_io_size, uint32_t *opt_io_size);
/** \brief 设置 blk 后端配置的DISCARD 能力配置
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param supports_discard 是否支持 DISCARD 特性（0/1；set 为输入，get 为输出指针，可为空）
 * \param max_discard_sectors 单次 DISCARD 最大扇区数（set 为输入，get 为输出指针，可为空）
 * \param max_discard_seg 单次 DISCARD 最大段数（set 为输入，get 为输出指针，可为空）
 * \param discard_sector_alignment DISCARD 扇区对齐值（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_set_discard(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t supports_discard, uint32_t max_discard_sectors,
        uint32_t max_discard_seg, uint32_t discard_sector_alignment);
/** \brief 获取 blk 后端配置的DISCARD 能力配置
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param supports_discard 是否支持 DISCARD 特性（0/1；set 为输入，get 为输出指针，可为空）
 * \param max_discard_sectors 单次 DISCARD 最大扇区数（set 为输入，get 为输出指针，可为空）
 * \param max_discard_seg 单次 DISCARD 最大段数（set 为输入，get 为输出指针，可为空）
 * \param discard_sector_alignment DISCARD 扇区对齐值（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_get_discard(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *supports_discard, uint32_t *max_discard_sectors,
        uint32_t *max_discard_seg, uint32_t *discard_sector_alignment);
/** \brief 设置 blk 后端配置的WRITE_ZEROES 能力配置
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param supports_write_zeroes 是否支持 WRITE_ZEROES 特性（0/1；set 为输入，get 为输出指针，可为空）
 * \param max_write_zeroes_sectors 单次 WRITE_ZEROES 最大扇区数（set 为输入，get 为输出指针，可为空）
 * \param max_write_zeroes_seg 单次 WRITE_ZEROES 最大段数（set 为输入，get 为输出指针，可为空）
 * \param write_zeroes_may_unmap WRITE_ZEROES 是否可能解除映射（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_set_write_zeroes(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t supports_write_zeroes, uint32_t max_write_zeroes_sectors,
        uint32_t max_write_zeroes_seg, uint8_t write_zeroes_may_unmap);
/** \brief 获取 blk 后端配置的WRITE_ZEROES 能力配置
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param supports_write_zeroes 是否支持 WRITE_ZEROES 特性（0/1；set 为输入，get 为输出指针，可为空）
 * \param max_write_zeroes_sectors 单次 WRITE_ZEROES 最大扇区数（set 为输入，get 为输出指针，可为空）
 * \param max_write_zeroes_seg 单次 WRITE_ZEROES 最大段数（set 为输入，get 为输出指针，可为空）
 * \param write_zeroes_may_unmap WRITE_ZEROES 是否可能解除映射（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_get_write_zeroes(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *supports_write_zeroes, uint32_t *max_write_zeroes_sectors,
        uint32_t *max_write_zeroes_seg, uint8_t *write_zeroes_may_unmap);
/** \brief 设置 blk 后端配置的LIFETIME 能力配置
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param supports_lifetime 是否支持 LIFETIME 特性（0/1）
 */
void hs_common_virtio_blk_backend_config_set_lifetime(
        hs_common_virtio_blk_backend_config_t *config, uint8_t supports_lifetime);
/** \brief 获取 blk 后端配置的LIFETIME 能力配置
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \return 返回当前配置字段值；config 为空时返回 0
 */
uint8_t hs_common_virtio_blk_backend_config_get_lifetime(
        const hs_common_virtio_blk_backend_config_t *config);
/** \brief 设置 blk 后端配置的SECURE_ERASE 能力配置
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param supports_secure_erase 是否支持 SECURE_ERASE 特性（0/1；set 为输入，get 为输出指针，可为空）
 * \param max_secure_erase_sectors 单次 SECURE_ERASE 最大扇区数（set 为输入，get 为输出指针，可为空）
 * \param max_secure_erase_seg 单次 SECURE_ERASE 最大段数（set 为输入，get 为输出指针，可为空）
 * \param secure_erase_sector_alignment SECURE_ERASE 扇区对齐值（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_set_secure_erase(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t supports_secure_erase, uint32_t max_secure_erase_sectors,
        uint32_t max_secure_erase_seg, uint32_t secure_erase_sector_alignment);
/** \brief 获取 blk 后端配置的SECURE_ERASE 能力配置
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param supports_secure_erase 是否支持 SECURE_ERASE 特性（0/1；set 为输入，get 为输出指针，可为空）
 * \param max_secure_erase_sectors 单次 SECURE_ERASE 最大扇区数（set 为输入，get 为输出指针，可为空）
 * \param max_secure_erase_seg 单次 SECURE_ERASE 最大段数（set 为输入，get 为输出指针，可为空）
 * \param secure_erase_sector_alignment SECURE_ERASE 扇区对齐值（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_get_secure_erase(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *supports_secure_erase, uint32_t *max_secure_erase_sectors,
        uint32_t *max_secure_erase_seg, uint32_t *secure_erase_sector_alignment);
/** \brief 设置 blk 后端配置的ZONED 能力配置
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param zoned_model 区域设备模型（HS_COMMON_VIRTIO_BLK_Z_*；set 为输入，get 为输出指针，可为空）
 * \param zone_sectors 单个区域大小（扇区数；set 为输入，get 为输出指针，可为空）
 * \param max_open_zones 最大打开区域数（set 为输入，get 为输出指针，可为空）
 * \param max_active_zones 最大活跃区域数（set 为输入，get 为输出指针，可为空）
 * \param max_append_sectors 最大追加写扇区数（set 为输入，get 为输出指针，可为空）
 * \param write_granularity 写入粒度（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_set_zoned(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t zoned_model, uint32_t zone_sectors, uint32_t max_open_zones,
        uint32_t max_active_zones, uint32_t max_append_sectors,
        uint32_t write_granularity);
/** \brief 获取 blk 后端配置的ZONED 能力配置
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param zoned_model 区域设备模型（HS_COMMON_VIRTIO_BLK_Z_*；set 为输入，get 为输出指针，可为空）
 * \param zone_sectors 单个区域大小（扇区数；set 为输入，get 为输出指针，可为空）
 * \param max_open_zones 最大打开区域数（set 为输入，get 为输出指针，可为空）
 * \param max_active_zones 最大活跃区域数（set 为输入，get 为输出指针，可为空）
 * \param max_append_sectors 最大追加写扇区数（set 为输入，get 为输出指针，可为空）
 * \param write_granularity 写入粒度（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_get_zoned(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *zoned_model, uint32_t *zone_sectors, uint32_t *max_open_zones,
        uint32_t *max_active_zones, uint32_t *max_append_sectors,
        uint32_t *write_granularity);
/** \brief 设置 blk 后端配置的请求标志(FUA)能力配置
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param supports_req_flags 是否支持请求标志特性（0/1；set 为输入，get 为输出指针，可为空）
 * \param supports_req_flags_fua 是否支持请求 FUA 输出特性（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_set_req_flags(
        hs_common_virtio_blk_backend_config_t *config,
        uint8_t supports_req_flags, uint8_t supports_req_flags_fua);
/** \brief 获取 blk 后端配置的请求标志(FUA)能力配置
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param supports_req_flags 是否支持请求标志特性（0/1；set 为输入，get 为输出指针，可为空）
 * \param supports_req_flags_fua 是否支持请求 FUA 输出特性（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_get_req_flags(
        const hs_common_virtio_blk_backend_config_t *config,
        uint8_t *supports_req_flags, uint8_t *supports_req_flags_fua);
/** \brief 设置 blk 后端配置的设备 ID 配置
 *
 * \param config 后端配置结构体指针；为空时无操作
 * \param id 设备 ID 字节数组（20 字节；set 为输入，可为空表示清零；get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_set_id(
        hs_common_virtio_blk_backend_config_t *config, const uint8_t id[20]);
/** \brief 获取 blk 后端配置的设备 ID 配置
 *
 * \param config 后端配置结构体指针（可为空；为空时输出零值）
 * \param id 设备 ID 字节数组（20 字节；set 为输入，可为空表示清零；get 为输出指针，可为空）
 */
void hs_common_virtio_blk_backend_config_get_id(
        const hs_common_virtio_blk_backend_config_t *config, uint8_t id[20]);

typedef enum
{
    HS_COMMON_VIRTIO_BLK_BACKEND_OK = 0,
    HS_COMMON_VIRTIO_BLK_BACKEND_IOERR = 1,
    HS_COMMON_VIRTIO_BLK_BACKEND_UNSUPP = 2,
    HS_COMMON_VIRTIO_BLK_BACKEND_ZONE_INVALID_CMD = 3,
    HS_COMMON_VIRTIO_BLK_BACKEND_ZONE_UNALIGNED_WP = 4,
    HS_COMMON_VIRTIO_BLK_BACKEND_ZONE_OPEN_RESOURCE = 5,
    HS_COMMON_VIRTIO_BLK_BACKEND_ZONE_ACTIVE_RESOURCE = 6,
    HS_COMMON_VIRTIO_BLK_BACKEND_PENDING = 0x100
} hs_common_virtio_blk_backend_result_t;

typedef struct hs_common_virtio_blk_discard_write_zeroes
{
    uint64_t sector;
    uint32_t num_sectors;
    struct
    {
        uint32_t unmap : 1;
        uint32_t reserved : 31;
    } flags;
} hs_common_virtio_blk_discard_write_zeroes_t;

/** \brief 初始化 blk discard/write-zeroes 段结构体
 *
 * \param seg discard/write-zeroes 段结构体指针；为空时无操作或输出零值
 */
void hs_common_virtio_blk_discard_write_zeroes_init(
        hs_common_virtio_blk_discard_write_zeroes_t *seg);
/** \brief 设置 blk discard/write-zeroes 段字段
 *
 * \param seg discard/write-zeroes 段结构体指针；为空时无操作或输出零值
 * \param sector 起始扇区号（set 为输入，get 为输出指针，可为空）
 * \param num_sectors 扇区数量（set 为输入，get 为输出指针，可为空）
 * \param unmap 是否解除映射（true 表示 unmap）
 */
void hs_common_virtio_blk_discard_write_zeroes_set(
        hs_common_virtio_blk_discard_write_zeroes_t *seg,
        uint64_t sector, uint32_t num_sectors, bool unmap);
/** \brief 获取 blk discard/write-zeroes 段字段
 *
 * \param seg discard/write-zeroes 段结构体指针；为空时无操作或输出零值
 * \param sector 起始扇区号（set 为输入，get 为输出指针，可为空）
 * \param num_sectors 扇区数量（set 为输入，get 为输出指针，可为空）
 * \param unmap 是否解除映射（true 表示 unmap）
 */
void hs_common_virtio_blk_discard_write_zeroes_get(
        const hs_common_virtio_blk_discard_write_zeroes_t *seg,
        uint64_t *sector, uint32_t *num_sectors, bool *unmap);

typedef struct hs_common_virtio_blk_req_view
{
    uint32_t type;
    uint32_t flags;
    uint64_t sector;
    uint64_t data_len;
    uint32_t data_offset;
    uint32_t segment_count;
    uint32_t data_offset_rd;
    uint32_t stable;
    uint32_t writeback_snapshot;
    uint32_t read_plan_index;
    uint32_t read_plan_count;
    uint64_t read_range_sector;
    uint32_t read_range_len;
    uint32_t read_range_offset;
    uint32_t zone_index;
    uint32_t legacy;
    uint32_t fua;
    uint32_t unmap;
} hs_common_virtio_blk_req_view_t;

/** \brief 初始化 blk 请求视图结构体
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 */
void hs_common_virtio_blk_req_view_init(hs_common_virtio_blk_req_view_t *view);
/** \brief 设置 blk 请求视图的请求字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param type 请求类型（HS_COMMON_VIRTIO_BLK_T_*）（set 为输入，get 为输出指针，可为空）
 * \param flags 请求标志（set 为输入，get 为输出指针，可为空）
 * \param sector 起始扇区号（set 为输入，get 为输出指针，可为空）
 * \param data_len 数据长度（字节；set 为输入，get 为输出指针，可为空）
 * \param fua 强制单元访问(FUA)标志（set 为输入，get 为输出指针，可为空）
 * \param unmap 解除映射标志（set 为输入，get 为输出指针，可为空）
 * \param legacy 是否为 legacy 布局（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_req_view_set_request(hs_common_virtio_blk_req_view_t *view,
        uint32_t type, uint32_t flags, uint64_t sector, uint64_t data_len,
        uint32_t fua, uint32_t unmap, uint32_t legacy);
/** \brief 获取 blk 请求视图的请求字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param type 请求类型（HS_COMMON_VIRTIO_BLK_T_*）（set 为输入，get 为输出指针，可为空）
 * \param flags 请求标志（set 为输入，get 为输出指针，可为空）
 * \param sector 起始扇区号（set 为输入，get 为输出指针，可为空）
 * \param data_len 数据长度（字节；set 为输入，get 为输出指针，可为空）
 * \param fua 强制单元访问(FUA)标志（set 为输入，get 为输出指针，可为空）
 * \param unmap 解除映射标志（set 为输入，get 为输出指针，可为空）
 * \param legacy 是否为 legacy 布局（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_req_view_get_request(const hs_common_virtio_blk_req_view_t *view,
        uint32_t *type, uint32_t *flags, uint64_t *sector, uint64_t *data_len,
        uint32_t *fua, uint32_t *unmap, uint32_t *legacy);
/** \brief 设置 blk 请求视图的数据布局字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param data_offset 数据区偏移（字节；set 为输入，get 为输出指针，可为空）
 * \param segment_count 数据段数量（set 为输入，get 为输出指针，可为空）
 * \param data_offset_rd 读方向数据区偏移（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_req_view_set_layout(hs_common_virtio_blk_req_view_t *view,
        uint32_t data_offset, uint32_t segment_count, uint32_t data_offset_rd);
/** \brief 获取 blk 请求视图的数据布局字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param data_offset 数据区偏移（字节；set 为输入，get 为输出指针，可为空）
 * \param segment_count 数据段数量（set 为输入，get 为输出指针，可为空）
 * \param data_offset_rd 读方向数据区偏移（字节；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_req_view_get_layout(const hs_common_virtio_blk_req_view_t *view,
        uint32_t *data_offset, uint32_t *segment_count, uint32_t *data_offset_rd);
/** \brief 设置 blk 请求视图的稳定性字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param stable 请求稳定标志（0/1；set 为输入，get 为输出指针，可为空）
 * \param writeback_snapshot 写回缓存快照（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_req_view_set_stability(hs_common_virtio_blk_req_view_t *view,
        uint32_t stable, uint32_t writeback_snapshot);
/** \brief 获取 blk 请求视图的稳定性字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param stable 请求稳定标志（0/1；set 为输入，get 为输出指针，可为空）
 * \param writeback_snapshot 写回缓存快照（0/1；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_req_view_get_stability(const hs_common_virtio_blk_req_view_t *view,
        uint32_t *stable, uint32_t *writeback_snapshot);
/** \brief 设置 blk 请求视图的读计划字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param read_plan_index 读计划索引（set 为输入，get 为输出指针，可为空）
 * \param read_plan_count 读计划总数（set 为输入，get 为输出指针，可为空）
 * \param read_range_sector 读范围起始扇区号（set 为输入，get 为输出指针，可为空）
 * \param read_range_len 读范围长度（字节；set 为输入，get 为输出指针，可为空）
 * \param read_range_offset 读范围偏移（字节；set 为输入，get 为输出指针，可为空）
 * \param zone_index 区域索引（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_req_view_set_read_plan(hs_common_virtio_blk_req_view_t *view,
        uint32_t read_plan_index, uint32_t read_plan_count,
        uint64_t read_range_sector, uint32_t read_range_len,
        uint32_t read_range_offset, uint32_t zone_index);
/** \brief 获取 blk 请求视图的读计划字段
 *
 * \param view 请求/控制视图结构体指针；为空时无操作或输出零值
 * \param read_plan_index 读计划索引（set 为输入，get 为输出指针，可为空）
 * \param read_plan_count 读计划总数（set 为输入，get 为输出指针，可为空）
 * \param read_range_sector 读范围起始扇区号（set 为输入，get 为输出指针，可为空）
 * \param read_range_len 读范围长度（字节；set 为输入，get 为输出指针，可为空）
 * \param read_range_offset 读范围偏移（字节；set 为输入，get 为输出指针，可为空）
 * \param zone_index 区域索引（set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_req_view_get_read_plan(const hs_common_virtio_blk_req_view_t *view,
        uint32_t *read_plan_index, uint32_t *read_plan_count,
        uint64_t *read_range_sector, uint32_t *read_range_len,
        uint32_t *read_range_offset, uint32_t *zone_index);

typedef struct hs_common_virtio_blk_t hs_common_virtio_blk_t;
typedef struct hs_common_virtio_blk_zone
{
    uint64_t z_cap;
    uint64_t z_start;
    uint64_t z_wp;
    uint8_t z_type;
    uint8_t z_state;
    uint16_t reserved;
} hs_common_virtio_blk_zone_t;

/** \brief 初始化 blk 区域信息结构体
 *
 * \param zone blk 区域信息结构体指针；为空时无操作或输出零值
 */
void hs_common_virtio_blk_zone_init(hs_common_virtio_blk_zone_t *zone);
/** \brief 设置 blk 区域信息字段
 *
 * \param zone blk 区域信息结构体指针；为空时无操作或输出零值
 * \param z_cap 区域容量（扇区数；set 为输入，get 为输出指针，可为空）
 * \param z_start 区域起始扇区号（set 为输入，get 为输出指针，可为空）
 * \param z_wp 区域写指针扇区号（set 为输入，get 为输出指针，可为空）
 * \param z_type 区域类型（HS_COMMON_VIRTIO_BLK_ZT_*；set 为输入，get 为输出指针，可为空）
 * \param z_state 区域状态（HS_COMMON_VIRTIO_BLK_ZS_*；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_zone_set(hs_common_virtio_blk_zone_t *zone,
        uint64_t z_cap, uint64_t z_start, uint64_t z_wp,
        uint8_t z_type, uint8_t z_state);
/** \brief 获取 blk 区域信息字段
 *
 * \param zone blk 区域信息结构体指针；为空时无操作或输出零值
 * \param z_cap 区域容量（扇区数；set 为输入，get 为输出指针，可为空）
 * \param z_start 区域起始扇区号（set 为输入，get 为输出指针，可为空）
 * \param z_wp 区域写指针扇区号（set 为输入，get 为输出指针，可为空）
 * \param z_type 区域类型（HS_COMMON_VIRTIO_BLK_ZT_*；set 为输入，get 为输出指针，可为空）
 * \param z_state 区域状态（HS_COMMON_VIRTIO_BLK_ZS_*；set 为输入，get 为输出指针，可为空）
 */
void hs_common_virtio_blk_zone_get(const hs_common_virtio_blk_zone_t *zone,
        uint64_t *z_cap, uint64_t *z_start, uint64_t *z_wp,
        uint8_t *z_type, uint8_t *z_state);

typedef hs_common_virtio_blk_backend_result_t (*hs_common_virtio_blk_submit_callback_t)(
        hs_common_virtio_blk_t *dev,
        const hs_common_virtio_blk_req_view_t *req_view,
        uint64_t token, void *ctx);
typedef void (*hs_common_virtio_blk_get_lifetime_callback_t)(
        hs_common_virtio_blk_t *dev, uint16_t *pre_eol_info,
        uint16_t *typ_a, uint16_t *typ_b);
typedef bool (*hs_common_virtio_blk_set_cache_mode_callback_t)(
        hs_common_virtio_blk_t *dev, bool writeback);
typedef uint8_t (*hs_common_virtio_blk_zone_type_callback_t)(
        hs_common_virtio_blk_t *dev, uint32_t zone_index);
typedef void (*hs_common_virtio_blk_cancel_callback_t)(
        hs_common_virtio_blk_t *dev, uint64_t token, void *ctx);
typedef void (*hs_common_virtio_blk_poll_callback_t)(hs_common_virtio_blk_t *dev);
typedef void (*hs_common_virtio_blk_reset_callback_t)(hs_common_virtio_blk_t *dev);
typedef void (*hs_common_virtio_blk_deinit_callback_t)(hs_common_virtio_blk_t *dev);

typedef struct hs_common_virtio_blk_backend
{
    void *usr;
    const hs_common_virtio_blk_backend_config_t *config;
    hs_common_virtio_blk_submit_callback_t submit;
    hs_common_virtio_blk_get_lifetime_callback_t get_lifetime;
    hs_common_virtio_blk_set_cache_mode_callback_t set_cache_mode;
    hs_common_virtio_blk_zone_type_callback_t zone_type;
    hs_common_virtio_blk_cancel_callback_t cancel;
    hs_common_virtio_blk_poll_callback_t poll;
    hs_common_virtio_blk_reset_callback_t reset;
    hs_common_virtio_blk_deinit_callback_t deinit;
} hs_common_virtio_blk_backend_t;

/** \brief 初始化 blk 后端结构体
 *
 * \param backend 后端结构体指针；为空时安全返回
 */
void hs_common_virtio_blk_backend_init(hs_common_virtio_blk_backend_t *backend);
/** \brief 设置 blk 后端用户参数
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param usr 后端用户参数指针（可为空）
 */
void hs_common_virtio_blk_backend_set_usr(hs_common_virtio_blk_backend_t *backend, void *usr);
/** \brief 获取 blk 后端用户参数
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \return 返回后端用户参数；backend 为空时返回 NULL
 */
void *hs_common_virtio_blk_backend_get_usr(const hs_common_virtio_blk_backend_t *backend);
/** \brief 设置 blk 后端配置指针
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param config 后端配置结构体指针（可为空，表示不关联配置）
 */
void hs_common_virtio_blk_backend_set_config(hs_common_virtio_blk_backend_t *backend,
        const hs_common_virtio_blk_backend_config_t *config);
/** \brief 获取 blk 后端配置指针
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \return 返回后端配置指针；backend 为空时返回 NULL
 */
const hs_common_virtio_blk_backend_config_t *hs_common_virtio_blk_backend_get_config(
        const hs_common_virtio_blk_backend_t *backend);
/** \brief 设置 blk 后端的请求提交与寿命查询回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param submit 请求提交回调函数，可为空表示不提供
 * \param get_lifetime 寿命信息获取回调函数，可为空表示不提供
 */
void hs_common_virtio_blk_backend_set_request_callbacks(
        hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_submit_callback_t submit,
        hs_common_virtio_blk_get_lifetime_callback_t get_lifetime);
/** \brief 获取 blk 后端的请求提交与寿命查询回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param submit 请求提交回调函数输出指针，可为空
 * \param get_lifetime 寿命信息获取回调函数输出指针，可为空
 */
void hs_common_virtio_blk_backend_get_request_callbacks(
        const hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_submit_callback_t *submit,
        hs_common_virtio_blk_get_lifetime_callback_t *get_lifetime);
/** \brief 设置 blk 后端的缓存模式设置回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param set_cache_mode 缓存模式设置回调函数，可为空表示不提供
 */
void hs_common_virtio_blk_backend_set_cache_callbacks(
        hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_set_cache_mode_callback_t set_cache_mode);
/** \brief 获取 blk 后端的缓存模式设置回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param set_cache_mode 缓存模式设置回调函数输出指针，可为空
 */
void hs_common_virtio_blk_backend_get_cache_callbacks(
        const hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_set_cache_mode_callback_t *set_cache_mode);
/** \brief 设置 blk 后端的区域类型查询回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param zone_type 区域类型获取回调函数，可为空表示不提供
 */
void hs_common_virtio_blk_backend_set_zoned_callbacks(
        hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_zone_type_callback_t zone_type);
/** \brief 获取 blk 后端的区域类型查询回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param zone_type 区域类型获取回调函数输出指针，可为空
 */
void hs_common_virtio_blk_backend_get_zoned_callbacks(
        const hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_zone_type_callback_t *zone_type);
/** \brief 设置 blk 后端的异步取消与轮询回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param cancel 异步请求取消回调函数，可为空表示不提供
 * \param poll 异步完成轮询回调函数，可为空表示不提供
 */
void hs_common_virtio_blk_backend_set_async_callbacks(
        hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_cancel_callback_t cancel,
        hs_common_virtio_blk_poll_callback_t poll);
/** \brief 获取 blk 后端的异步取消与轮询回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param cancel 异步请求取消回调函数输出指针，可为空
 * \param poll 异步完成轮询回调函数输出指针，可为空
 */
void hs_common_virtio_blk_backend_get_async_callbacks(
        const hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_cancel_callback_t *cancel,
        hs_common_virtio_blk_poll_callback_t *poll);
/** \brief 设置 blk 后端的复位与反初始化回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param reset 设备复位回调函数，可为空表示不提供
 * \param deinit 设备反初始化回调函数，可为空表示不提供
 */
void hs_common_virtio_blk_backend_set_lifecycle_callbacks(
        hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_reset_callback_t reset,
        hs_common_virtio_blk_deinit_callback_t deinit);
/** \brief 获取 blk 后端的复位与反初始化回调
 *
 * \param backend 后端结构体指针；为空时安全返回
 * \param reset 设备复位回调函数输出指针，可为空
 * \param deinit 设备反初始化回调函数输出指针，可为空
 */
void hs_common_virtio_blk_backend_get_lifecycle_callbacks(
        const hs_common_virtio_blk_backend_t *backend,
        hs_common_virtio_blk_reset_callback_t *reset,
        hs_common_virtio_blk_deinit_callback_t *deinit);


#define VIRTIO_BLK_SLOT_IDLE 0u
#define VIRTIO_BLK_SLOT_ACTIVE 1u

#define VIRTIO_BLK_ZONE_ACTION_NONE 0u
#define VIRTIO_BLK_ZONE_ACTION_WRITE 1u
#define VIRTIO_BLK_ZONE_ACTION_APPEND 2u
#define VIRTIO_BLK_ZONE_ACTION_OPEN 3u
#define VIRTIO_BLK_ZONE_ACTION_CLOSE 4u
#define VIRTIO_BLK_ZONE_ACTION_FINISH 5u
#define VIRTIO_BLK_ZONE_ACTION_RESET 6u
#define VIRTIO_BLK_ZONE_ACTION_RESET_ALL 7u
#define VIRTIO_BLK_ZONE_ACTION_SECURE_ERASE 8u

typedef struct hs_common_virtio_blk_slot
{
    hs_common_virtio_chain_t chain;
    uint64_t token;
    uint32_t state;
    uint32_t queue_index;
    uint32_t pool_index;
    uint32_t order;
    uint32_t legacy;
    uint32_t cmd_type;
    uint32_t req_flags;
    uint64_t sector;
    uint64_t data_len;
    uint32_t data_offset;
    uint32_t segment_count;
    uint32_t stable;
    uint32_t writeback_snapshot;
    uint32_t done;
    uint32_t has_result;
    uint32_t result_status;
    uint64_t result_append;
    uint64_t append_sector;
    uint32_t append_override;
    uint32_t zone_action;
    uint32_t zone_idx;
    uint32_t zone_new_state;
    uint64_t zone_new_wp;
    int32_t open_delta;
    int32_t active_delta;
    uint32_t plan_count;
    uint32_t plan_index;
    uint64_t range_sector;
    uint32_t range_len;
    uint32_t range_offset;
    uint32_t used_len;
    uint32_t has_write;
    uint32_t zone_op_start; /* 0 无,1 zoned reset/se */
} hs_common_virtio_blk_slot_t;

struct hs_common_virtio_blk_t
{
    hs_common_virtio_device_t base;
    hs_common_virtio_mmio_t mmio;
    hs_common_virtio_device_ops_t ops;
    const hs_common_virtio_blk_backend_t *backend;
    hs_common_virtio_blk_backend_t backend_copy;
    hs_common_virtio_blk_backend_config_t config;
    hs_common_virtio_blk_slot_t req_slots[HS_COMMON_VIRTIO_BLK_MAX_QUEUES]
            [HS_COMMON_VIRTIO_BLK_REQ_SLOTS];
    uint64_t next_token;
    uint32_t next_order;
    uint64_t capacity_sectors;
    uint8_t writeback;
    uint8_t initial_writeback;
    uint64_t pending_capacity;
    uint32_t pending_capacity_valid : 1;
    uint32_t pending_wz_unmap : 1;
    uint32_t pending_wz_valid : 1;
    uint32_t pending_wz_value : 1;
    uint32_t zoned_hidden : 1;
    uint32_t zoned_offered : 1;
    uint32_t reserved_flags : 26;
    uint8_t write_zeroes_may_unmap;
    uint32_t zone_count;
    uint32_t open_zones;
    uint32_t active_zones;
    hs_common_virtio_blk_zone_t zones[HS_COMMON_VIRTIO_BLK_MAX_ZONES];
};

typedef struct hs_common_virtio_blk_runtime
{
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_irq_callback_t irq;
    void *irq_usr;
    uint32_t transport_version;
} hs_common_virtio_blk_runtime_t;

/** \brief 初始化 blk 运行时参数结构体并设置默认传输版本
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 */
void hs_common_virtio_blk_runtime_init(hs_common_virtio_blk_runtime_t *runtime);
/** \brief 设置 blk 运行时 I/O 回调、锁与中断
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \param mem guest 内存回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param lock 锁回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param irq 中断回调函数指针（set 时可为空；get 时输出指针可为空）
 * \param irq_usr 中断回调用户参数（set 时原样保存；get 时输出指针可为空）
 */
void hs_common_virtio_blk_runtime_set_io(hs_common_virtio_blk_runtime_t *runtime,
        const hs_common_virtio_guest_mem_t *mem,
        const hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t irq, void *irq_usr);
/** \brief 获取 blk 运行时 I/O 回调、锁与中断
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \param mem guest 内存回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param lock 锁回调结构体指针（set 时为空表示恢复默认；get 时输出指针可为空）
 * \param irq 中断回调函数指针（set 时可为空；get 时输出指针可为空）
 * \param irq_usr 中断回调用户参数（set 时原样保存；get 时输出指针可为空）
 */
void hs_common_virtio_blk_runtime_get_io(const hs_common_virtio_blk_runtime_t *runtime,
        hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_lock_t *lock,
        hs_common_virtio_irq_callback_t *irq, void **irq_usr);
/** \brief 设置 blk 运行时 MMIO 传输版本
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \param transport_version MMIO 传输版本（如 HS_COMMON_VIRTIO_MMIO_VERSION_3）
 */
void hs_common_virtio_blk_runtime_set_transport_version(
        hs_common_virtio_blk_runtime_t *runtime, uint32_t transport_version);
/** \brief 获取 blk 运行时 MMIO 传输版本
 *
 * \param runtime 运行时结构体指针；为空时安全返回
 * \return 返回当前 MMIO 传输版本；runtime 为空时返回 0
 */
uint32_t hs_common_virtio_blk_runtime_get_transport_version(
        const hs_common_virtio_blk_runtime_t *runtime);

/** \brief 获取 blk 设备结构体所需字节数
 *
 * \return 返回 blk 设备结构体所需的字节数
 */
size_t hs_common_virtio_blk_get_size(void);
/** \brief 初始化 blk 设备
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param backend 后端结构体指针，不可为空（提供配置与回调）
 * \param runtime 运行时结构体指针，不可为空（提供 I/O、锁与中断配置）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数非法或初始化失败返回相应错误码
 */
hs_common_virtio_error_t hs_common_virtio_blk_init(hs_common_virtio_blk_t *dev,
        const hs_common_virtio_blk_backend_t *backend,
        const hs_common_virtio_blk_runtime_t *runtime);
/** \brief 反初始化 blk 设备并释放资源
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 */
void hs_common_virtio_blk_deinit(hs_common_virtio_blk_t *dev);
/** \brief 执行一次 blk 设备轮询循环
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；dev 为空返回 HS_COMMON_VIRTIO_ERR_INVALID_ARG
 */
hs_common_virtio_error_t hs_common_virtio_blk_loop(hs_common_virtio_blk_t *dev);
/** \brief 更新 blk 设备容量
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param capacity_sectors 新的容量扇区数（单位：512 字节扇区）
 */
void hs_common_virtio_blk_set_capacity(hs_common_virtio_blk_t *dev,
        uint64_t capacity_sectors);
/** \brief 设置 blk 设备 WRITE_ZEROES 是否可解除映射
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param may_unmap 是否允许 WRITE_ZEROES 解除映射（bool）
 */
void hs_common_virtio_blk_set_write_zeroes_may_unmap(hs_common_virtio_blk_t *dev,
        bool may_unmap);
/** \brief 在持锁状态下从 blk 请求可读区读取数据
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param offset 请求数据偏移（字节）
 * \param buf 输出数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_blk_req_read_locked(hs_common_virtio_blk_t *dev,
        uint64_t token, uint32_t offset, void *buf, uint32_t len);
/** \brief 在持锁状态下向 blk 请求可写区写入数据
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param offset 请求数据偏移（字节）
 * \param buf 输入数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_blk_req_write_locked(hs_common_virtio_blk_t *dev,
        uint64_t token, uint32_t offset, const void *buf, uint32_t len);
/** \brief 在持锁状态下读取 blk discard/write-zeroes 段信息
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param idx discard/write-zeroes 段索引（从 0 开始）
 * \param seg discard/write-zeroes 段输出结构体指针（不可为空；为空时返回 false）
 * \return 读取成功返回 true；请求不存在、参数非法、索引越界或底层读取失败返回 false
 */
bool hs_common_virtio_blk_req_segment_locked(hs_common_virtio_blk_t *dev,
        uint64_t token, uint32_t idx,
        hs_common_virtio_blk_discard_write_zeroes_t *seg);
/** \brief 在持锁状态下完成后端 blk 请求
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param ctx 后端请求上下文指针（可为空；非空时需与设备内部上下文一致）
 * \param status 后端完成状态（hs_common_virtio_blk_backend_result_t）
 * \param append_sector 后端返回的追加扇区号（仅区域追加写有效，其余为 0）
 */
void hs_common_virtio_blk_req_complete_locked(hs_common_virtio_blk_t *dev,
        uint64_t token, void *ctx, hs_common_virtio_blk_backend_result_t status,
        uint64_t append_sector);
/** \brief 从 blk 请求可读区读取数据（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param offset 请求数据偏移（字节）
 * \param buf 输出数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_blk_req_read(hs_common_virtio_blk_t *dev, uint64_t token,
        uint32_t offset, void *buf, uint32_t len);
/** \brief 向 blk 请求可写区写入数据（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param offset 请求数据偏移（字节）
 * \param buf 输入数据缓冲区指针（len 非零时不可为空，len 为 0 时可为空）
 * \param len 数据长度（字节）
 * \return 读取/写入成功返回 true；请求不存在、参数非法、越界或底层 I/O 失败返回 false
 */
bool hs_common_virtio_blk_req_write(hs_common_virtio_blk_t *dev, uint64_t token,
        uint32_t offset, const void *buf, uint32_t len);
/** \brief 读取 blk discard/write-zeroes 段信息（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param idx discard/write-zeroes 段索引（从 0 开始）
 * \param seg discard/write-zeroes 段输出结构体指针（不可为空；为空时返回 false）
 * \return 读取成功返回 true；请求不存在、参数非法、索引越界或底层读取失败返回 false
 */
bool hs_common_virtio_blk_req_segment(hs_common_virtio_blk_t *dev, uint64_t token,
        uint32_t idx, hs_common_virtio_blk_discard_write_zeroes_t *seg);
/** \brief 完成后端 blk 请求（内部加锁）
 *
 * \param dev 设备结构体指针；不可为空（空指针时按接口约定返回错误、false 或无操作）
 * \param token 请求 token（由设备分配，用于匹配异步请求）
 * \param ctx 后端请求上下文指针（可为空；非空时需与设备内部上下文一致）
 * \param status 后端完成状态（hs_common_virtio_blk_backend_result_t）
 * \param append_sector 后端返回的追加扇区号（仅区域追加写有效，其余为 0）
 */
void hs_common_virtio_blk_req_complete(hs_common_virtio_blk_t *dev,
        uint64_t token, void *ctx, hs_common_virtio_blk_backend_result_t status,
        uint64_t append_sector);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_DEVICE_BLK_H__
