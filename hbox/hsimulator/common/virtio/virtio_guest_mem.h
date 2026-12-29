/***************************************************************
 * Name:      virtio_guest_mem.h
 * Purpose:   声明virtio guest内存访问接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HS_COMMON_VIRTIO_CORE_VIRTIO_GUEST_MEM_H__
#define __HS_COMMON_VIRTIO_CORE_VIRTIO_GUEST_MEM_H__
#include "virtio_types.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

typedef struct hs_common_virtio_guest_mem hs_common_virtio_guest_mem_t;

typedef bool (*hs_common_virtio_guest_mem_read_callback_t)(hs_common_virtio_guest_mem_t *mem,
        uint64_t addr, uint8_t *buf, size_t len);
typedef bool (*hs_common_virtio_guest_mem_write_callback_t)(hs_common_virtio_guest_mem_t *mem,
        uint64_t addr, const uint8_t *buf, size_t len);

struct hs_common_virtio_guest_mem
{
    hs_common_virtio_guest_mem_read_callback_t read;
    hs_common_virtio_guest_mem_write_callback_t write;
    void *usr;
};

/**
 * \brief 初始化 guest 内存访问结构（清零回调与上下文）
 * \param mem guest 内存结构指针，可为空
 */
void hs_common_virtio_guest_mem_init(hs_common_virtio_guest_mem_t *mem);
/**
 * \brief 设置 guest 内存读/写回调与用户上下文
 * \param mem guest 内存结构指针，可为空
 * \param read 读内存回调，可为 NULL
 * \param write 写内存回调，可为 NULL
 * \param usr 回调用户上下文，可为 NULL
 */
void hs_common_virtio_guest_mem_set_callbacks(hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_guest_mem_read_callback_t read,
        hs_common_virtio_guest_mem_write_callback_t write, void *usr);
/**
 * \brief 读取 guest 内存读/写回调
 * \param mem guest 内存结构指针，可为空（为空时输出 NULL）
 * \param read 输出读回调指针，可为空
 * \param write 输出写回调指针，可为空
 */
void hs_common_virtio_guest_mem_get_callbacks(const hs_common_virtio_guest_mem_t *mem,
        hs_common_virtio_guest_mem_read_callback_t *read,
        hs_common_virtio_guest_mem_write_callback_t *write);
/**
 * \brief 读取 guest 内存访问结构的用户上下文
 * \param mem guest 内存结构指针，可为空（为空时返回 NULL）
 * \return 返回保存的用户上下文指针；结构为空或未设置时返回 NULL
 */
void *hs_common_virtio_guest_mem_get_usr(const hs_common_virtio_guest_mem_t *mem);

/**
 * \brief 通过回调读取 guest 内存字节数据
 * \param m guest 内存访问结构指针，不可为空
 * \param addr guest 物理地址（字节单位，不要求对齐）
 * \param buf 输出缓冲，len>0 时不可为空
 * \param len 读取长度（字节）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数非法返回 ERR_INVALID_ARG，范围溢出返回 ERR_RANGE，回调失败返回 ERR_IO
 */
hs_common_virtio_error_t hs_common_virtio_guest_mem_read(const hs_common_virtio_guest_mem_t *m,
        uint64_t addr, void *buf, size_t len);
/**
 * \brief 通过回调写入 guest 内存字节数据
 * \param m guest 内存访问结构指针，不可为空
 * \param addr guest 物理地址（字节单位，不要求对齐）
 * \param buf 输入缓冲，len>0 时不可为空
 * \param len 写入长度（字节）
 * \return 成功返回 HS_COMMON_VIRTIO_OK；参数非法返回 ERR_INVALID_ARG，范围溢出返回 ERR_RANGE，回调失败返回 ERR_IO
 */
hs_common_virtio_error_t hs_common_virtio_guest_mem_write(const hs_common_virtio_guest_mem_t *m,
        uint64_t addr, const void *buf, size_t len);
/**
 * \brief 通过回调读取 guest 内存并按指定端序解码16位值
 * \param m guest 内存访问结构指针，不可为空
 * \param addr 地址（字节单位）
 * \param legacy_native true 使用 legacy guest native 端序，false 使用小端端序
 * \param val 输出读取的16位值，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；输出指针为空返回 ERR_INVALID_ARG，读取失败返回 ERR_RANGE/ERR_IO
 */
hs_common_virtio_error_t hs_common_virtio_guest_mem_read_u16(const hs_common_virtio_guest_mem_t *m,
        uint64_t addr, bool legacy_native, uint16_t *val);
/**
 * \brief 通过回调读取 guest 内存并按指定端序解码32位值
 * \param m guest 内存访问结构指针，不可为空
 * \param addr 地址（字节单位）
 * \param legacy_native true 使用 legacy guest native 端序，false 使用小端端序
 * \param val 输出读取的32位值，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；输出指针为空返回 ERR_INVALID_ARG，读取失败返回 ERR_RANGE/ERR_IO
 */
hs_common_virtio_error_t hs_common_virtio_guest_mem_read_u32(const hs_common_virtio_guest_mem_t *m,
        uint64_t addr, bool legacy_native, uint32_t *val);
/**
 * \brief 通过回调读取 guest 内存并按指定端序解码64位值
 * \param m guest 内存访问结构指针，不可为空
 * \param addr 地址（字节单位）
 * \param legacy_native true 使用 legacy guest native 端序，false 使用小端端序
 * \param val 输出读取的64位值，不可为空
 * \return 成功返回 HS_COMMON_VIRTIO_OK；输出指针为空返回 ERR_INVALID_ARG，读取失败返回 ERR_RANGE/ERR_IO
 */
hs_common_virtio_error_t hs_common_virtio_guest_mem_read_u64(const hs_common_virtio_guest_mem_t *m,
        uint64_t addr, bool legacy_native, uint64_t *val);
/**
 * \brief 将16位值按指定端序编码后通过回调写入 guest 内存
 * \param m guest 内存访问结构指针，不可为空
 * \param addr 地址（字节单位）
 * \param legacy_native true 使用 legacy guest native 端序，false 使用小端端序
 * \param val 待写入的16位值
 * \return 成功返回 HS_COMMON_VIRTIO_OK；写入失败返回 ERR_INVALID_ARG/ERR_RANGE/ERR_IO
 */
hs_common_virtio_error_t hs_common_virtio_guest_mem_write_u16(const hs_common_virtio_guest_mem_t *m,
        uint64_t addr, bool legacy_native, uint16_t val);
/**
 * \brief 将32位值按指定端序编码后通过回调写入 guest 内存
 * \param m guest 内存访问结构指针，不可为空
 * \param addr 地址（字节单位）
 * \param legacy_native true 使用 legacy guest native 端序，false 使用小端端序
 * \param val 待写入的32位值
 * \return 成功返回 HS_COMMON_VIRTIO_OK；写入失败返回 ERR_INVALID_ARG/ERR_RANGE/ERR_IO
 */
hs_common_virtio_error_t hs_common_virtio_guest_mem_write_u32(const hs_common_virtio_guest_mem_t *m,
        uint64_t addr, bool legacy_native, uint32_t val);
/**
 * \brief 将64位值按指定端序编码后通过回调写入 guest 内存
 * \param m guest 内存访问结构指针，不可为空
 * \param addr 地址（字节单位）
 * \param legacy_native true 使用 legacy guest native 端序，false 使用小端端序
 * \param val 待写入的64位值
 * \return 成功返回 HS_COMMON_VIRTIO_OK；写入失败返回 ERR_INVALID_ARG/ERR_RANGE/ERR_IO
 */
hs_common_virtio_error_t hs_common_virtio_guest_mem_write_u64(const hs_common_virtio_guest_mem_t *m,
        uint64_t addr, bool legacy_native, uint64_t val);

#ifdef __cplusplus
}
#endif // __cplusplus
#endif // __HS_COMMON_VIRTIO_CORE_VIRTIO_GUEST_MEM_H__
