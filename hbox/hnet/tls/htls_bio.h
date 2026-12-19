/***************************************************************
 * Name:      htls_bio.h
 * Purpose:   声明轻量BIO传输包装
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-07
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTLS_BIO_H__
#define __HTLS_BIO_H__

#include "htls_net.h"
#include "htls_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

/*
 * 轻量BIO：在现有htls_net_t读写回调之上提供可选读缓冲、计数与单次读写限速。
 * 不改变htls现有API；对象可栈分配。
 */
typedef struct
{
    htls_net_t *net;            /**< 底层网络对象 */
    uint8_t *buffer;            /**< 可选读缓冲 */
    size_t buffer_capacity;     /**< 读缓冲容量 */
    size_t buffer_length;       /**< 当前已缓冲字节 */
    size_t buffer_offset;       /**< 当前读偏移 */
    size_t bytes_read;          /**< 累计读取字节 */
    size_t bytes_written;       /**< 累计写入字节 */
    size_t read_limit;          /**< 单次read上限，0为不限制 */
    size_t write_limit;         /**< 单次write上限，0为不限制 */
    htls_lock_callback_t lock_callback;     /**< 对象锁定回调，仅与unlock_callback同时非空时生效 */
    htls_unlock_callback_t unlock_callback; /**< 对象解锁回调，仅与lock_callback同时非空时生效 */
    void *lock_usr;                         /**< 锁回调用户参数 */
}   htls_bio_t;

/** \brief 初始化BIO
 *
 * buffer可为NULL，表示不使用读缓冲。
 */
void htls_bio_init(htls_bio_t *bio,htls_net_t *net,uint8_t *buffer,size_t buffer_capacity);

/** \brief 设置单次读写上限，0为不限制 */
void htls_bio_set_limits(htls_bio_t *bio,size_t read_limit,size_t write_limit);

/** \brief 设置BIO锁回调
 *
 * 仅当两个回调均非空时启用，否则视为不加锁。htls_bio_init()会清空该配置。
 * htls不实现递归加锁，回调需自行提供递归锁语义（如递归互斥锁）。
 */
void htls_bio_set_lock(htls_bio_t *bio,htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr);

/** \brief 清空计数（不清空读缓冲） */
void htls_bio_reset_counters(htls_bio_t *bio);

/** \brief 读取
 *
 * \return >0实际字节数,0无数据/短路,<0错误
 */
int htls_bio_read(htls_bio_t *bio,uint8_t *data,size_t length);

/** \brief 写入
 *
 * 允许部分写；返回值可能小于length。
 * \return >0实际字节数,0不可写/短路,<0错误
 */
int htls_bio_write(htls_bio_t *bio,const uint8_t *data,size_t length);

#ifdef __cplusplus
}
#endif
#endif // __HTLS_BIO_H__
