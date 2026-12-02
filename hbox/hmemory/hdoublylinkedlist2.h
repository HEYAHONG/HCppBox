/***************************************************************
 * Name:      hdoublylinkedlist2.h
 * Purpose:   声明hdoublylinkedlist2接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Generated: 由 DeepSeek V4.1 Flash 1017 生成
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HDOUBLYLINKEDLIST2_H__
#define __HDOUBLYLINKEDLIST2_H__
#include "hobject.h"
#include "stdbool.h"
#include "stdlib.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

struct hdoublylinkedlist2_node;
typedef struct hdoublylinkedlist2_node hdoublylinkedlist2_node_t;
struct hdoublylinkedlist2_node
{
    hdoublylinkedlist2_node_t *next;                        /**< 下一个节点 */
    hdoublylinkedlist2_node_t *prev;                        /**< 上一个节点 */
};

struct hdoublylinkedlist2;
typedef struct hdoublylinkedlist2 hdoublylinkedlist2_t;
struct hdoublylinkedlist2
{
    hdoublylinkedlist2_node_t head;                         /**< 头节点(守卫节点) */
    size_t node_count;                                      /**< 节点数 */
};

/** \brief 初始化链表
 *
 * \param list hdoublylinkedlist2_t* 链表
 *
 */
void hdoublylinkedlist2_init(hdoublylinkedlist2_t *list);

/** \brief 初始化节点
 *
 * \param node hdoublylinkedlist2_node_t* 节点
 *
 */
void hdoublylinkedlist2_node_init(hdoublylinkedlist2_node_t *node);

/** \brief 链表是否为空
 *
 * \param list const hdoublylinkedlist2_t* 链表
 * \return bool 是否为空
 *
 */
bool hdoublylinkedlist2_is_empty(const hdoublylinkedlist2_t *list);

/** \brief 获取节点数
 *
 * \param list const hdoublylinkedlist2_t* 链表
 * \return size_t 节点数
 *
 */
size_t hdoublylinkedlist2_node_count(const hdoublylinkedlist2_t *list);

/** \brief 在节点前插入
 * item为NULL时使用链表头节点。
 *
 * \param list hdoublylinkedlist2_t* 链表
 * \param item hdoublylinkedlist2_node_t* 参考节点
 * \param new_node hdoublylinkedlist2_node_t* 新节点
 * \return bool 是否成功
 *
 */
bool hdoublylinkedlist2_add_front(hdoublylinkedlist2_t *list,hdoublylinkedlist2_node_t *item,hdoublylinkedlist2_node_t *new_node);

/** \brief 在节点后插入
 * item为NULL时使用链表头节点。
 *
 * \param list hdoublylinkedlist2_t* 链表
 * \param item hdoublylinkedlist2_node_t* 参考节点
 * \param new_node hdoublylinkedlist2_node_t* 新节点
 * \return bool 是否成功
 *
 */
bool hdoublylinkedlist2_add_back(hdoublylinkedlist2_t *list,hdoublylinkedlist2_node_t *item,hdoublylinkedlist2_node_t *new_node);

/** \brief 移除节点
 *
 * \param list hdoublylinkedlist2_t* 链表
 * \param item hdoublylinkedlist2_node_t* 待移除节点
 * \return bool 是否成功
 *
 */
bool hdoublylinkedlist2_remove(hdoublylinkedlist2_t *list,hdoublylinkedlist2_node_t *item);

/** \brief 枚举回调
 *
 * \param list hdoublylinkedlist2_t* 链表
 * \param node hdoublylinkedlist2_node_t* 节点
 * \param usr void* 用户参数
 *
 */
typedef void (*hdoublylinkedlist2_on_enum_callback_t)(hdoublylinkedlist2_t *list,hdoublylinkedlist2_node_t *node,void *usr);

/** \brief 枚举链表
 *
 * \param list hdoublylinkedlist2_t* 链表
 * \param cb hdoublylinkedlist2_on_enum_callback_t 回调
 * \param usr void* 用户参数
 *
 */
void hdoublylinkedlist2_enum(hdoublylinkedlist2_t *list,hdoublylinkedlist2_on_enum_callback_t cb,void *usr);

/** \brief 循环遍历链表(过程中不可移除节点)
 *
 * \param list 链表
 * \param item 遍历变量名
 *
 */
#define HDOUBLYLINKEDLIST2_FOREACH(list,item)      \
    for(hdoublylinkedlist2_node_t * item=(list)->head.next;item!=(&((list)->head));item=item->next)

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HDOUBLYLINKEDLIST2_H__
