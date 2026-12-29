/***************************************************************
 * Name:      virtio_util.h
 * Purpose:   声明virtio工具函数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_UTIL_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_UTIL_H__
#include "virtio_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/**
 * \brief 将16位小端字节序值转换为主机字节序
 * \param v 待转换的16位小端值
 * \return 返回主机字节序16位值
 */
uint16_t hs_common_virtio_le16_to_cpu(uint16_t v);
/**
 * \brief 将32位小端字节序值转换为主机字节序
 * \param v 待转换的32位小端值
 * \return 返回主机字节序32位值
 */
uint32_t hs_common_virtio_le32_to_cpu(uint32_t v);
/**
 * \brief 将64位小端字节序值转换为主机字节序
 * \param v 待转换的64位小端值
 * \return 返回主机字节序64位值
 */
uint64_t hs_common_virtio_le64_to_cpu(uint64_t v);
/**
 * \brief 将主机字节序16位值转换为小端字节序值
 * \param v 待转换的主机字节序16位值
 * \return 返回小端字节序16位值
 */
uint16_t hs_common_virtio_cpu_to_le16(uint16_t v);
/**
 * \brief 将主机字节序32位值转换为小端字节序值
 * \param v 待转换的主机字节序32位值
 * \return 返回小端字节序32位值
 */
uint32_t hs_common_virtio_cpu_to_le32(uint32_t v);
/**
 * \brief 将主机字节序64位值转换为小端字节序值
 * \param v 待转换的主机字节序64位值
 * \return 返回小端字节序64位值
 */
uint64_t hs_common_virtio_cpu_to_le64(uint64_t v);
/**
 * \brief 将16位值编码为指定端序的2字节缓冲
 * \param buf 输出缓冲，至少2字节，不可为空
 * \param v 待编码的16位值
 * \param legacy_native true 使用 legacy guest native 端序，false 使用小端端序
 */
void hs_common_virtio_encode_u16(uint8_t *buf, uint16_t v, bool legacy_native);
/**
 * \brief 将32位值编码为指定端序的4字节缓冲
 * \param buf 输出缓冲，至少4字节，不可为空
 * \param v 待编码的32位值
 * \param legacy_native true 使用 legacy guest native 端序，false 使用小端端序
 */
void hs_common_virtio_encode_u32(uint8_t *buf, uint32_t v, bool legacy_native);
/**
 * \brief 将64位值编码为指定端序的8字节缓冲
 * \param buf 输出缓冲，至少8字节，不可为空
 * \param v 待编码的64位值
 * \param legacy_native true 使用 legacy guest native 端序，false 使用小端端序
 */
void hs_common_virtio_encode_u64(uint8_t *buf, uint64_t v, bool legacy_native);
/**
 * \brief 从指定端序的2字节缓冲解码16位值
 * \param buf 待解码的2字节缓冲，不可为空
 * \param legacy_native true 使用 legacy guest native 端序，false 使用小端端序
 * \return 返回解码后的16位值
 */
uint16_t hs_common_virtio_decode_u16(const uint8_t *buf, bool legacy_native);
/**
 * \brief 从指定端序的4字节缓冲解码32位值
 * \param buf 待解码的4字节缓冲，不可为空
 * \param legacy_native true 使用 legacy guest native 端序，false 使用小端端序
 * \return 返回解码后的32位值
 */
uint32_t hs_common_virtio_decode_u32(const uint8_t *buf, bool legacy_native);
/**
 * \brief 从指定端序的8字节缓冲解码64位值
 * \param buf 待解码的8字节缓冲，不可为空
 * \param legacy_native true 使用 legacy guest native 端序，false 使用小端端序
 * \return 返回解码后的64位值
 */
uint64_t hs_common_virtio_decode_u64(const uint8_t *buf, bool legacy_native);

/**
 * \brief 判断无符号整数是否为2的幂（0 不是2的幂）
 * \param x 待对齐/判断的数值
 * \return 是2的幂返回 true，否则返回 false
 */
bool hs_common_virtio_is_power_of_two(uint32_t x);
/**
 * \brief 将32位值按指定对齐向上取整
 * \param x 待对齐/判断的数值
 * \param align 对齐值（须为2的幂）
 * \return 返回按对齐向上取整后的32位值
 */
uint32_t hs_common_virtio_align_up_u32(uint32_t x, uint32_t align);
/**
 * \brief 将64位值按指定对齐向上取整
 * \param x 待对齐/判断的数值
 * \param align 对齐值（须为2的幂）
 * \return 返回按对齐向上取整后的64位值
 */
uint64_t hs_common_virtio_align_up_u64(uint64_t x, uint64_t align);
/**
 * \brief 检查地址与长度范围是否合法且不发生64位溢出
 * \param addr 起始地址（字节单位）
 * \param len 长度（字节单位，0表示仅检查地址）
 * \return 范围合法且未溢出返回 true，否则返回 false
 */
bool hs_common_virtio_range_valid(uint64_t addr, uint64_t len);
/**
 * \brief 按 virtio event idx 规则判断 idx 变化是否需要触发通知
 * \param event_idx 驱动设置的 event idx 阈值
 * \param new_idx 新的环索引
 * \param old_idx 旧的环索引
 * \return 需要通知返回 true，否则返回 false
 */
bool hs_common_virtio_need_event(uint16_t event_idx, uint16_t new_idx, uint16_t old_idx);
/**
 * \brief 执行全内存屏障
 */
void hs_common_virtio_barrier(void);
/**
 * \brief 执行读内存屏障
 */
void hs_common_virtio_read_barrier(void);
/**
 * \brief 执行写内存屏障
 */
void hs_common_virtio_write_barrier(void);

/**
 * \brief 将通知数据结构编码为32位原始值
 * \param d 待编码的通知数据结构，不可为空
 * \return 返回编码后的32位通知原始值
 */
uint32_t hs_common_virtio_notify_data_encode(const hs_common_virtio_notify_data_t *d);
/**
 * \brief 将32位原始值解码为通知数据结构
 * \param raw 32位原始通知数据
 * \param d 输出通知数据结构，不可为空
 */
void hs_common_virtio_notify_data_decode(uint32_t raw, hs_common_virtio_notify_data_t *d);
/**
 * \brief 初始化通知数据结构（清零所有字段）
 * \param d 通知数据结构指针，可为空
 */
void hs_common_virtio_notify_data_init(hs_common_virtio_notify_data_t *d);
/**
 * \brief 设置通知数据的队列号、下一偏移与回绕标志
 * \param d 通知数据结构指针，可为空
 * \param vq_index 队列索引（vq_index）
 * \param next_off 提示的下一偏移（0..0x7fff）
 * \param next_wrap 提示的回绕标志
 */
void hs_common_virtio_notify_data_set(hs_common_virtio_notify_data_t *d,
        uint16_t vq_index, uint16_t next_off, bool next_wrap);
/**
 * \brief 读取通知数据的队列号、下一偏移与回绕标志
 * \param d 通知数据结构指针，可为空（为空时输出0/false）
 * \param vq_index 输出队列索引，可为空
 * \param next_off 输出下一偏移，可为空
 * \param next_wrap 输出回绕标志，可为空
 */
void hs_common_virtio_notify_data_get(const hs_common_virtio_notify_data_t *d,
        uint16_t *vq_index, uint16_t *next_off, bool *next_wrap);

/**
 * \brief 初始化链路段结构（清零所有字段）
 * \param seg 链路段结构指针，可为空
 */
void hs_common_virtio_seg_init(hs_common_virtio_seg_t *seg);
/**
 * \brief 设置链路段的地址、长度与读写方向
 * \param seg 链路段结构指针，可为空
 * \param addr 段起始地址（guest 物理地址）
 * \param len 段长度（字节）
 * \param write true 表示可写段，false 表示可读段
 */
void hs_common_virtio_seg_set(hs_common_virtio_seg_t *seg, uint64_t addr,
        uint32_t len, bool write);
/**
 * \brief 读取链路段的地址、长度与读写方向
 * \param seg 链路段结构指针，可为空（为空时输出0/false）
 * \param addr 输出段地址，可为空
 * \param len 输出段长度，可为空
 * \param write 输出读写方向，可为空
 */
void hs_common_virtio_seg_get(const hs_common_virtio_seg_t *seg,
        uint64_t *addr, uint32_t *len, bool *write);

/**
 * \brief 初始化描述符链结构（清零所有字段与段数组）
 * \param chain 描述符链结构指针，可为空
 */
void hs_common_virtio_chain_init(hs_common_virtio_chain_t *chain);

/**
 * \brief 初始化完成结构（清零所有字段）
 * \param completion 完成结构指针，可为空
 */
void hs_common_virtio_completion_init(hs_common_virtio_completion_t *completion);
/**
 * \brief 设置完成结构的缓冲编号、长度、描述符数、序号与写标志
 * \param completion 完成结构指针，可为空
 * \param id 缓冲编号（split head 或 packed buffer id）
 * \param len 写入可写缓冲的字节数
 * \param ndescs 消耗的描述符数量（packed 必填）
 * \param seq 顺序号（IN_ORDER 校验用）
 * \param has_write 是否实际写入过可写缓冲
 */
void hs_common_virtio_completion_set(hs_common_virtio_completion_t *completion,
        uint32_t id, uint32_t len, uint32_t ndescs, uint32_t seq, bool has_write);
/**
 * \brief 读取完成结构的缓冲编号、长度、描述符数、序号与写标志
 * \param completion 完成结构指针，可为空（为空时输出0/false）
 * \param id 输出缓冲编号，可为空
 * \param len 输出长度，可为空
 * \param ndescs 输出描述符数，可为空
 * \param seq 输出顺序号，可为空
 * \param has_write 输出写标志，可为空
 */
void hs_common_virtio_completion_get(const hs_common_virtio_completion_t *completion,
        uint32_t *id, uint32_t *len, uint32_t *ndescs, uint32_t *seq, bool *has_write);

/**
 * \brief 初始化特性集合（清零全部特性字）
 * \param f 特性集合指针，可为空
 */
void hs_common_virtio_features_init(hs_common_virtio_features_t *f);
/**
 * \brief 清零特性集合的全部特性字
 * \param f 特性集合指针，可为空
 */
void hs_common_virtio_features_zero(hs_common_virtio_features_t *f);
/**
 * \brief 测试特性集合中指定特性位是否置位
 * \param f 特性集合指针，不可为空
 * \param bit 特性位序号（0..127；越界返回 false）
 * \return 对应特性位已置位返回 true，否则返回 false
 */
bool hs_common_virtio_feature_test(const hs_common_virtio_features_t *f, uint32_t bit);
/**
 * \brief 置位特性集合中指定特性位
 * \param f 特性集合指针，可为空
 * \param bit 特性位序号（0..127；越界忽略）
 */
void hs_common_virtio_feature_set(hs_common_virtio_features_t *f, uint32_t bit);
/**
 * \brief 清除特性集合中指定特性位
 * \param f 特性集合指针，可为空
 * \param bit 特性位序号（0..127；越界忽略）
 */
void hs_common_virtio_feature_clear(hs_common_virtio_features_t *f, uint32_t bit);
/**
 * \brief 判断特性集合 a 是否为 b 的子集
 * \param a 待检查的子集指针，不可为空
 * \param b 父集合指针，不可为空
 * \return a 是 b 的子集返回 true，否则返回 false
 */
bool hs_common_virtio_features_subset(const hs_common_virtio_features_t *a,
                                      const hs_common_virtio_features_t *b);
/**
 * \brief 判断两个特性集合是否逐字相等
 * \param a 特性集合指针，不可为空
 * \param b 特性集合指针，不可为空
 * \return 两个特性集合逐字相等返回 true，否则返回 false
 */
bool hs_common_virtio_features_equal(const hs_common_virtio_features_t *a,
                                     const hs_common_virtio_features_t *b);
/**
 * \brief 计算两个特性集合的按位与并输出
 * \param out 输出特性集合指针，不可为空
 * \param a 特性集合 a，不可为空
 * \param b 特性集合 b，不可为空
 */
void hs_common_virtio_features_and(hs_common_virtio_features_t *out,
        const hs_common_virtio_features_t *a, const hs_common_virtio_features_t *b);
/**
 * \brief 计算两个特性集合的按位或并输出
 * \param out 输出特性集合指针，不可为空
 * \param a 特性集合 a，不可为空
 * \param b 特性集合 b，不可为空
 */
void hs_common_virtio_features_or(hs_common_virtio_features_t *out,
        const hs_common_virtio_features_t *a, const hs_common_virtio_features_t *b);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_UTIL_H__
