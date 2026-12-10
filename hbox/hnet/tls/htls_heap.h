/***************************************************************
 * Name:      htls_heap.h
 * Purpose:   声明htls单连接无锁堆
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-06
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTLS_HEAP_H__
#define __HTLS_HEAP_H__
#include "stdint.h"
#include "stdlib.h"
#include "string.h"
#include "stdbool.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/*
 * htls_heap 是连接专用的固定region无锁堆。
 * 设计目标：
 *  - 默认连接路径不额外调用hmalloc；
 *  - bump/首次适配free-list，支持合并与拆分；
 *  - 所有块位于调用方提供的region内，越界/双重释放可检测；
 *  - 不加锁（每个连接独立使用）。
 */

#define HTLS_HEAP_ALIGNMENT         8U
#define HTLS_HEAP_BLOCK_MAGIC       0x48544C53U /* "HTLS" */
#define HTLS_HEAP_NO_BLOCK          0xFFFFFFFFU

typedef struct htls_heap_block
{
    uint32_t size;              /**< 负载大小（不含头部，已对齐） */
    uint32_t prev_offset;       /**< 前一块相对region的偏移，NO_BLOCK表示无 */
    uint32_t next_offset;       /**< 后一块相对region的偏移，NO_BLOCK表示无 */
    uint32_t flags;             /**< bit0: 1=free */
    uint32_t magic;             /**< 块魔数 */
    uint32_t reserved;          /**< 保留/对齐 */
}   htls_heap_block_t;

typedef struct htls_heap
{
    uint8_t *region;            /**< 固定region */
    size_t capacity;            /**< region总大小 */
    size_t free_size;           /**< 空闲负载字节数 */
    size_t used_size;           /**< 已分配负载字节数 */
    size_t peak_size;           /**< 峰值已分配负载字节数 */
    uint32_t first_offset;      /**< 首块偏移 */
    bool initialized;
}   htls_heap_t;

/** \brief 初始化堆
 *
 * region无需预对齐：初始化时向前对齐并扣减容量；容量至少容纳一个块头+一个对齐单元。
 * 失败时heap被清零，initialized为false。
 */
bool htls_heap_init(htls_heap_t *heap,void *region,size_t capacity);

/** \brief 从堆分配内存
 *
 * size为0时按一个对齐单元处理。失败返回NULL。
 */
void *htls_heap_alloc(htls_heap_t *heap,size_t size);

/** \brief 分配并清零 */
void *htls_heap_calloc(htls_heap_t *heap,size_t count,size_t size);

/** \brief 重新分配
 *
 * ptr为NULL等价于alloc；size为0等价于free并返回NULL。
 */
void *htls_heap_realloc(htls_heap_t *heap,void *ptr,size_t size);

/** \brief 释放内存
 *
 * 指针不在堆内/未分配时静默忽略；需要检测请使用htls_heap_free_checked。
 */
void htls_heap_free(htls_heap_t *heap,void *ptr);

/** \brief 释放内存并报告结果 */
bool htls_heap_free_checked(htls_heap_t *heap,void *ptr);

/** \brief 指针是否位于堆region内 */
bool htls_heap_contains(const htls_heap_t *heap,const void *ptr);

/** \brief 指针是否为当前已分配块的负载起点 */
bool htls_heap_is_allocated(const htls_heap_t *heap,const void *ptr);

/** \brief 空闲负载字节数 */
size_t htls_heap_free_size(const htls_heap_t *heap);

/** \brief 已分配负载字节数 */
size_t htls_heap_used_size(const htls_heap_t *heap);

/** \brief 峰值已分配负载字节数 */
size_t htls_heap_peak_size(const htls_heap_t *heap);

/** \brief 重置堆（不改变region） */
void htls_heap_reset(htls_heap_t *heap);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HTLS_HEAP_H__
