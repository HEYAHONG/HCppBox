/***************************************************************
 * Name:      htls_net.h
 * Purpose:   声明htls网络抽象
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-06
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTLS_NET_H__
#define __HTLS_NET_H__
#include "../../hdefaults.h"
#include "stdint.h"
#include "stdbool.h"
#include "stdlib.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#ifndef HTLS_NET_ADDRESS_MAX
#define HTLS_NET_ADDRESS_MAX    128
#endif // HTLS_NET_ADDRESS_MAX

typedef struct htls_net htls_net_t;

/** \brief 网络读回调
 *
 * \param net 网络对象
 * \param buffer 缓冲区
 * \param length 缓冲区长度
 * \return int >0字节数,0无数据,<0错误
 *
 * 流式网络允许返回部分数据；数据报网络必须返回整包。
 */
typedef int (*htls_net_read_callback_t)(htls_net_t *net,uint8_t *buffer,size_t length);

/** \brief 网络写回调
 *
 * \param net 网络对象
 * \param buffer 缓冲区
 * \param length 缓冲区长度
 * \return int >0字节数,0不可写,<0错误
 *
 * 流式网络允许部分写入；数据报网络必须一次写入整包。
 */
typedef int (*htls_net_write_callback_t)(htls_net_t *net,const uint8_t *buffer,size_t length);

/** \brief 网络关闭回调
 *
 * 由htls主动关闭连接时调用。
 *
 * \param net 网络对象
 */
typedef void (*htls_net_close_callback_t)(htls_net_t *net);

struct htls_net
{
    uint8_t peer_address[HTLS_NET_ADDRESS_MAX]; /**< 对端socket地址（sockaddr_in/sockaddr_in6原始字节） */
    size_t peer_address_length;                 /**< 对端地址长度 */
    htls_net_read_callback_t read_callback;     /**< 读回调 */
    htls_net_write_callback_t write_callback;   /**< 写回调 */
    htls_net_close_callback_t close_callback;   /**< 关闭回调 */
    struct
    {
        unsigned stream:1;                      /**< 1:流式网络; 0:数据报网络(整包收发) */
        unsigned closed:1;                      /**< 是否已关闭 */
    } flags;
    union
    {
        void *htls_net_user;                    /**< 用户参数 */
        void *user;                             /**< 兼容旧名称 */
    };
};

/** \brief 初始化网络对象
 *
 * 默认按流式网络初始化。
 */
void htls_net_init(htls_net_t *net);

/** \brief 设置对端socket地址
 *
 * address为struct sockaddr_in或struct sockaddr_in6的原始字节。
 * length超过HTLS_NET_ADDRESS_MAX时截断。
 */
void htls_net_set_peer(htls_net_t *net,const uint8_t *address,size_t length);

/** \brief 获取对端socket地址
 *
 * \return 地址指针，长度写入length；无地址时返回NULL。
 */
const uint8_t *htls_net_get_peer(const htls_net_t *net,size_t *length);

/** \brief 设置网络回调
 */
void htls_net_set_callbacks(htls_net_t *net,htls_net_read_callback_t read_callback,htls_net_write_callback_t write_callback,htls_net_close_callback_t close_callback,void *user);

/** \brief 设置是否为流式网络
 *
 * false表示数据报网络，每次收发必须为整包。
 */
void htls_net_set_stream(htls_net_t *net,bool stream);

/** \brief 是否为流式网络
 */
bool htls_net_is_stream(const htls_net_t *net);

/** \brief 读取数据
 *
 * 数据报网络返回0表示没有完整数据包，返回-1表示数据包超出缓冲区或错误，
 * 不允许部分读取。流式网络直接返回回调结果。
 */
int htls_net_read(htls_net_t *net,uint8_t *buffer,size_t length);

/** \brief 写入数据
 *
 * 数据报网络必须一次写入整包；回调返回0表示暂不可写，返回其他非完整长度
 * 视为错误。流式网络直接返回回调结果。
 */
int htls_net_write(htls_net_t *net,const uint8_t *buffer,size_t length);

/** \brief 关闭网络
 *
 * 仅在首次调用时触发关闭回调。
 */
void htls_net_close(htls_net_t *net);

/** \brief 获取用户参数
 */
void *htls_net_get_user(const htls_net_t *net);

#ifdef __cplusplus
}
#endif // __cplusplus

#endif // __HTLS_NET_H__
