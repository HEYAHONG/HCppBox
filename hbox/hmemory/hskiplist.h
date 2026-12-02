/***************************************************************
 * Name:      hskiplist.h
 * Purpose:   声明hskiplist接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-02
 * Generated: 由 DeepSeek V4.1 Flash 1017 生成
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HSKIPLIST_H__
#define __HSKIPLIST_H__
#include "stdint.h"
#include "stdlib.h"
#include "stdbool.h"
#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

/*
 * 本组件按最大节点高度分别提供hskiplist8/hskiplist16/hskiplist32/hskiplist64,
 * 以及由HSKIPLIST_MAX_HEIGHT宏配置(默认64)的hskiplist。HSKIPLIST_MAX_HEIGHT
 * 为编译期配置,使用时应保证所有编译单元及组件源码使用相同的宏值。
 *
 * 所有回调的第一个参数为跳表指针list,第二个参数为节点指针,最后为用户参数。
 * 节点高度回调返回1到最大高度之间的层数,超出范围时自动截断。
 * 节点高度回调为NULL时使用hgetrandom生成节点高度。
 */
#ifndef HSKIPLIST_MAX_HEIGHT
#define HSKIPLIST_MAX_HEIGHT                    64
#endif
#if (HSKIPLIST_MAX_HEIGHT < 1) || (HSKIPLIST_MAX_HEIGHT > 65535)
#error "HSKIPLIST_MAX_HEIGHT must be in 1..65535"
#endif

/* ============================== hskiplist8 ============================== */

struct hskiplist8_node;
typedef struct hskiplist8_node hskiplist8_node_t;
struct hskiplist8;
typedef struct hskiplist8 hskiplist8_t;

/** \brief hskiplist8节点高度回调
 *
 * \param list hskiplist8_t* 跳表
 * \param node hskiplist8_node_t* 节点
 * \param usr void* 用户参数
 * \return size_t 节点高度(层数),将被限制在1到8之间
 *
 */
typedef size_t (*hskiplist8_height_callback_t)(hskiplist8_t *list,hskiplist8_node_t *node,void *usr);

/** \brief hskiplist8节点(最大高度8)
 *
 */
struct hskiplist8_node
{
    uintptr_t value;                                            /**< 节点值,用于比较节点大小,由用户在初始化时写入 */
    uint16_t height;                                            /**< 节点实际高度(层数),由附加时的高度回调确定 */
    hskiplist8_node_t *prev;                                    /**< 第0层前一个节点,首节点为NULL */
    hskiplist8_node_t *forward[8];                              /**< 各层下一个节点 */
};

/** \brief hskiplist8跳表(最大高度8)
 *
 */
struct hskiplist8
{
    hskiplist8_node_t head;                                     /**< 头节点(守卫节点) */
    hskiplist8_node_t *tail;                                    /**< 第0层尾节点 */
    size_t node_count;                                          /**< 当前节点总数 */
    size_t level;                                               /**< 当前跳表实际使用的高度 */
    hskiplist8_height_callback_t height_cb;                     /**< 节点高度回调,为NULL时使用hgetrandom生成 */
    void *usr;                                                  /**< 高度回调用户参数 */
};

/** \brief 跳表初始化
 *
 * \param list hskiplist8_t* 跳表
 * \param height_cb hskiplist8_height_callback_t 节点高度回调,可为NULL
 * \param usr void* 节点高度回调用户参数
 *
 */
void hskiplist8_init(hskiplist8_t *list,hskiplist8_height_callback_t height_cb,void *usr);

/** \brief 获取节点大小(字节)
 *
 * \return size_t 节点大小,用户据此提供节点缓冲
 *
 */
size_t hskiplist8_node_size(void);

/** \brief 获取最大节点高度
 *
 * \return size_t 最大节点高度
 *
 */
size_t hskiplist8_max_height(void);

/** \brief 跳表节点初始化
 *
 * \param node hskiplist8_node_t* 跳表节点
 * \param value uintptr_t 节点值,用于比较节点大小
 *
 */
void hskiplist8_node_init(hskiplist8_node_t *node,uintptr_t value);

/** \brief 跳表是否为空
 *
 * \param list const hskiplist8_t* 跳表
 * \return bool 是否为空
 *
 */
bool hskiplist8_is_empty(const hskiplist8_t *list);

/** \brief 获取跳表中的节点总数
 *
 * \param list const hskiplist8_t* 跳表
 * \return size_t 当前节点总数,失败返回0
 *
 */
size_t hskiplist8_node_count(const hskiplist8_t *list);

/** \brief 将节点附加(插入)到跳表
 * 注意：节点由用户提供,本组件不进行任何内存分配。相同值的节点插入到已有相同值节点之前。
 *
 * \param list hskiplist8_t* 跳表
 * \param node hskiplist8_node_t* 待附加的节点
 * \return bool 是否成功附加
 *
 */
bool hskiplist8_attach(hskiplist8_t *list,hskiplist8_node_t *node);

/** \brief 将节点从跳表分离(移除)
 * 注意：本组件不进行任何内存释放。
 *
 * \param list hskiplist8_t* 跳表
 * \param node hskiplist8_node_t* 待分离的节点
 * \return bool 是否成功分离
 *
 */
bool hskiplist8_detach(hskiplist8_t *list,hskiplist8_node_t *node);

/** \brief 跳表查找回调
 *
 * \param list hskiplist8_t* 跳表
 * \param node hskiplist8_node_t* 查找到的节点
 * \param usr void* 用户参数
 *
 */
typedef void (*hskiplist8_on_find_callback_t)(hskiplist8_t *list,hskiplist8_node_t *node,void *usr);

/** \brief 查找指定值的所有节点(相同值的节点按升序依次回调)
 * 注意：回调过程中不可分离节点。
 *
 * \param list const hskiplist8_t* 跳表
 * \param value uintptr_t 节点值
 * \param cb hskiplist8_on_find_callback_t 查找回调,可为NULL,为NULL时仅计数
 * \param usr void* 用户参数
 * \return size_t 查找到的节点个数
 *
 */
size_t hskiplist8_find(const hskiplist8_t *list,uintptr_t value,hskiplist8_on_find_callback_t cb,void *usr);

/** \brief 获取跳表中的最小节点
 *
 * \param list const hskiplist8_t* 跳表
 * \return hskiplist8_node_t* 最小节点,空表返回NULL
 *
 */
hskiplist8_node_t *hskiplist8_first(const hskiplist8_t *list);

/** \brief 获取跳表中的最大节点
 *
 * \param list const hskiplist8_t* 跳表
 * \return hskiplist8_node_t* 最大节点,空表返回NULL
 *
 */
hskiplist8_node_t *hskiplist8_last(const hskiplist8_t *list);

/** \brief 获取跳表中指定节点的下一个节点(按节点值升序)
 *
 * \param node const hskiplist8_node_t* 当前节点
 * \return hskiplist8_node_t* 下一个节点,不存在返回NULL
 *
 */
hskiplist8_node_t *hskiplist8_next(const hskiplist8_node_t *node);

/** \brief 获取跳表中指定节点的上一个节点(按节点值升序)
 *
 * \param node const hskiplist8_node_t* 当前节点
 * \return hskiplist8_node_t* 上一个节点,不存在返回NULL
 *
 */
hskiplist8_node_t *hskiplist8_prev(const hskiplist8_node_t *node);

/** \brief 循环遍历跳表(按节点值升序,过程中不可分离链表中的项)
 *
 * \param list              跳表
 * \param item              遍历所用的变量名称
 *
 */
#define HSKIPLIST8_FOREACH(list,item)      \
    for(hskiplist8_node_t * item=hskiplist8_first(list);item!=NULL;item=hskiplist8_next(item))

/** \brief 跳表枚举回调
 *
 * \param list hskiplist8_t* 跳表
 * \param node hskiplist8_node_t* 跳表节点
 * \param usr void* 用户参数
 *
 */
typedef void (*hskiplist8_on_enum_callback_t)(hskiplist8_t *list,hskiplist8_node_t *node,void *usr);

/** \brief 跳表枚举(按节点值升序)
 *
 * \param list const hskiplist8_t* 跳表
 * \param cb hskiplist8_on_enum_callback_t 跳表枚举回调
 * \param usr void* 用户参数
 *
 */
void hskiplist8_enum(const hskiplist8_t *list,hskiplist8_on_enum_callback_t cb,void *usr);

/* ============================== hskiplist16 ============================== */

struct hskiplist16_node;
typedef struct hskiplist16_node hskiplist16_node_t;
struct hskiplist16;
typedef struct hskiplist16 hskiplist16_t;

/** \brief hskiplist16节点高度回调
 *
 * \param list hskiplist16_t* 跳表
 * \param node hskiplist16_node_t* 节点
 * \param usr void* 用户参数
 * \return size_t 节点高度(层数),将被限制在1到16之间
 *
 */
typedef size_t (*hskiplist16_height_callback_t)(hskiplist16_t *list,hskiplist16_node_t *node,void *usr);

/** \brief hskiplist16节点(最大高度16)
 *
 */
struct hskiplist16_node
{
    uintptr_t value;                                            /**< 节点值,用于比较节点大小,由用户在初始化时写入 */
    uint16_t height;                                            /**< 节点实际高度(层数),由附加时的高度回调确定 */
    hskiplist16_node_t *prev;                                   /**< 第0层前一个节点,首节点为NULL */
    hskiplist16_node_t *forward[16];                            /**< 各层下一个节点 */
};

/** \brief hskiplist16跳表(最大高度16)
 *
 */
struct hskiplist16
{
    hskiplist16_node_t head;                                    /**< 头节点(守卫节点) */
    hskiplist16_node_t *tail;                                   /**< 第0层尾节点 */
    size_t node_count;                                          /**< 当前节点总数 */
    size_t level;                                               /**< 当前跳表实际使用的高度 */
    hskiplist16_height_callback_t height_cb;                    /**< 节点高度回调,为NULL时使用hgetrandom生成 */
    void *usr;                                                  /**< 高度回调用户参数 */
};

/** \brief 跳表初始化
 *
 * \param list hskiplist16_t* 跳表
 * \param height_cb hskiplist16_height_callback_t 节点高度回调,可为NULL
 * \param usr void* 节点高度回调用户参数
 *
 */
void hskiplist16_init(hskiplist16_t *list,hskiplist16_height_callback_t height_cb,void *usr);

/** \brief 获取节点大小(字节)
 *
 * \return size_t 节点大小,用户据此提供节点缓冲
 *
 */
size_t hskiplist16_node_size(void);

/** \brief 获取最大节点高度
 *
 * \return size_t 最大节点高度
 *
 */
size_t hskiplist16_max_height(void);

/** \brief 跳表节点初始化
 *
 * \param node hskiplist16_node_t* 跳表节点
 * \param value uintptr_t 节点值,用于比较节点大小
 *
 */
void hskiplist16_node_init(hskiplist16_node_t *node,uintptr_t value);

/** \brief 跳表是否为空
 *
 * \param list const hskiplist16_t* 跳表
 * \return bool 是否为空
 *
 */
bool hskiplist16_is_empty(const hskiplist16_t *list);

/** \brief 获取跳表中的节点总数
 *
 * \param list const hskiplist16_t* 跳表
 * \return size_t 当前节点总数,失败返回0
 *
 */
size_t hskiplist16_node_count(const hskiplist16_t *list);

/** \brief 将节点附加(插入)到跳表
 * 注意：节点由用户提供,本组件不进行任何内存分配。相同值的节点插入到已有相同值节点之前。
 *
 * \param list hskiplist16_t* 跳表
 * \param node hskiplist16_node_t* 待附加的节点
 * \return bool 是否成功附加
 *
 */
bool hskiplist16_attach(hskiplist16_t *list,hskiplist16_node_t *node);

/** \brief 将节点从跳表分离(移除)
 * 注意：本组件不进行任何内存释放。
 *
 * \param list hskiplist16_t* 跳表
 * \param node hskiplist16_node_t* 待分离的节点
 * \return bool 是否成功分离
 *
 */
bool hskiplist16_detach(hskiplist16_t *list,hskiplist16_node_t *node);

/** \brief 跳表查找回调
 *
 * \param list hskiplist16_t* 跳表
 * \param node hskiplist16_node_t* 查找到的节点
 * \param usr void* 用户参数
 *
 */
typedef void (*hskiplist16_on_find_callback_t)(hskiplist16_t *list,hskiplist16_node_t *node,void *usr);

/** \brief 查找指定值的所有节点(相同值的节点按升序依次回调)
 * 注意：回调过程中不可分离节点。
 *
 * \param list const hskiplist16_t* 跳表
 * \param value uintptr_t 节点值
 * \param cb hskiplist16_on_find_callback_t 查找回调,可为NULL,为NULL时仅计数
 * \param usr void* 用户参数
 * \return size_t 查找到的节点个数
 *
 */
size_t hskiplist16_find(const hskiplist16_t *list,uintptr_t value,hskiplist16_on_find_callback_t cb,void *usr);

/** \brief 获取跳表中的最小节点
 *
 * \param list const hskiplist16_t* 跳表
 * \return hskiplist16_node_t* 最小节点,空表返回NULL
 *
 */
hskiplist16_node_t *hskiplist16_first(const hskiplist16_t *list);

/** \brief 获取跳表中的最大节点
 *
 * \param list const hskiplist16_t* 跳表
 * \return hskiplist16_node_t* 最大节点,空表返回NULL
 *
 */
hskiplist16_node_t *hskiplist16_last(const hskiplist16_t *list);

/** \brief 获取跳表中指定节点的下一个节点(按节点值升序)
 *
 * \param node const hskiplist16_node_t* 当前节点
 * \return hskiplist16_node_t* 下一个节点,不存在返回NULL
 *
 */
hskiplist16_node_t *hskiplist16_next(const hskiplist16_node_t *node);

/** \brief 获取跳表中指定节点的上一个节点(按节点值升序)
 *
 * \param node const hskiplist16_node_t* 当前节点
 * \return hskiplist16_node_t* 上一个节点,不存在返回NULL
 *
 */
hskiplist16_node_t *hskiplist16_prev(const hskiplist16_node_t *node);

/** \brief 循环遍历跳表(按节点值升序,过程中不可分离链表中的项)
 *
 * \param list              跳表
 * \param item              遍历所用的变量名称
 *
 */
#define HSKIPLIST16_FOREACH(list,item)      \
    for(hskiplist16_node_t * item=hskiplist16_first(list);item!=NULL;item=hskiplist16_next(item))

/** \brief 跳表枚举回调
 *
 * \param list hskiplist16_t* 跳表
 * \param node hskiplist16_node_t* 跳表节点
 * \param usr void* 用户参数
 *
 */
typedef void (*hskiplist16_on_enum_callback_t)(hskiplist16_t *list,hskiplist16_node_t *node,void *usr);

/** \brief 跳表枚举(按节点值升序)
 *
 * \param list const hskiplist16_t* 跳表
 * \param cb hskiplist16_on_enum_callback_t 跳表枚举回调
 * \param usr void* 用户参数
 *
 */
void hskiplist16_enum(const hskiplist16_t *list,hskiplist16_on_enum_callback_t cb,void *usr);

/* ============================== hskiplist32 ============================== */

struct hskiplist32_node;
typedef struct hskiplist32_node hskiplist32_node_t;
struct hskiplist32;
typedef struct hskiplist32 hskiplist32_t;

/** \brief hskiplist32节点高度回调
 *
 * \param list hskiplist32_t* 跳表
 * \param node hskiplist32_node_t* 节点
 * \param usr void* 用户参数
 * \return size_t 节点高度(层数),将被限制在1到32之间
 *
 */
typedef size_t (*hskiplist32_height_callback_t)(hskiplist32_t *list,hskiplist32_node_t *node,void *usr);

/** \brief hskiplist32节点(最大高度32)
 *
 */
struct hskiplist32_node
{
    uintptr_t value;                                            /**< 节点值,用于比较节点大小,由用户在初始化时写入 */
    uint16_t height;                                            /**< 节点实际高度(层数),由附加时的高度回调确定 */
    hskiplist32_node_t *prev;                                   /**< 第0层前一个节点,首节点为NULL */
    hskiplist32_node_t *forward[32];                            /**< 各层下一个节点 */
};

/** \brief hskiplist32跳表(最大高度32)
 *
 */
struct hskiplist32
{
    hskiplist32_node_t head;                                    /**< 头节点(守卫节点) */
    hskiplist32_node_t *tail;                                   /**< 第0层尾节点 */
    size_t node_count;                                          /**< 当前节点总数 */
    size_t level;                                               /**< 当前跳表实际使用的高度 */
    hskiplist32_height_callback_t height_cb;                    /**< 节点高度回调,为NULL时使用hgetrandom生成 */
    void *usr;                                                  /**< 高度回调用户参数 */
};

/** \brief 跳表初始化
 *
 * \param list hskiplist32_t* 跳表
 * \param height_cb hskiplist32_height_callback_t 节点高度回调,可为NULL
 * \param usr void* 节点高度回调用户参数
 *
 */
void hskiplist32_init(hskiplist32_t *list,hskiplist32_height_callback_t height_cb,void *usr);

/** \brief 获取节点大小(字节)
 *
 * \return size_t 节点大小,用户据此提供节点缓冲
 *
 */
size_t hskiplist32_node_size(void);

/** \brief 获取最大节点高度
 *
 * \return size_t 最大节点高度
 *
 */
size_t hskiplist32_max_height(void);

/** \brief 跳表节点初始化
 *
 * \param node hskiplist32_node_t* 跳表节点
 * \param value uintptr_t 节点值,用于比较节点大小
 *
 */
void hskiplist32_node_init(hskiplist32_node_t *node,uintptr_t value);

/** \brief 跳表是否为空
 *
 * \param list const hskiplist32_t* 跳表
 * \return bool 是否为空
 *
 */
bool hskiplist32_is_empty(const hskiplist32_t *list);

/** \brief 获取跳表中的节点总数
 *
 * \param list const hskiplist32_t* 跳表
 * \return size_t 当前节点总数,失败返回0
 *
 */
size_t hskiplist32_node_count(const hskiplist32_t *list);

/** \brief 将节点附加(插入)到跳表
 * 注意：节点由用户提供,本组件不进行任何内存分配。相同值的节点插入到已有相同值节点之前。
 *
 * \param list hskiplist32_t* 跳表
 * \param node hskiplist32_node_t* 待附加的节点
 * \return bool 是否成功附加
 *
 */
bool hskiplist32_attach(hskiplist32_t *list,hskiplist32_node_t *node);

/** \brief 将节点从跳表分离(移除)
 * 注意：本组件不进行任何内存释放。
 *
 * \param list hskiplist32_t* 跳表
 * \param node hskiplist32_node_t* 待分离的节点
 * \return bool 是否成功分离
 *
 */
bool hskiplist32_detach(hskiplist32_t *list,hskiplist32_node_t *node);

/** \brief 跳表查找回调
 *
 * \param list hskiplist32_t* 跳表
 * \param node hskiplist32_node_t* 查找到的节点
 * \param usr void* 用户参数
 *
 */
typedef void (*hskiplist32_on_find_callback_t)(hskiplist32_t *list,hskiplist32_node_t *node,void *usr);

/** \brief 查找指定值的所有节点(相同值的节点按升序依次回调)
 * 注意：回调过程中不可分离节点。
 *
 * \param list const hskiplist32_t* 跳表
 * \param value uintptr_t 节点值
 * \param cb hskiplist32_on_find_callback_t 查找回调,可为NULL,为NULL时仅计数
 * \param usr void* 用户参数
 * \return size_t 查找到的节点个数
 *
 */
size_t hskiplist32_find(const hskiplist32_t *list,uintptr_t value,hskiplist32_on_find_callback_t cb,void *usr);

/** \brief 获取跳表中的最小节点
 *
 * \param list const hskiplist32_t* 跳表
 * \return hskiplist32_node_t* 最小节点,空表返回NULL
 *
 */
hskiplist32_node_t *hskiplist32_first(const hskiplist32_t *list);

/** \brief 获取跳表中的最大节点
 *
 * \param list const hskiplist32_t* 跳表
 * \return hskiplist32_node_t* 最大节点,空表返回NULL
 *
 */
hskiplist32_node_t *hskiplist32_last(const hskiplist32_t *list);

/** \brief 获取跳表中指定节点的下一个节点(按节点值升序)
 *
 * \param node const hskiplist32_node_t* 当前节点
 * \return hskiplist32_node_t* 下一个节点,不存在返回NULL
 *
 */
hskiplist32_node_t *hskiplist32_next(const hskiplist32_node_t *node);

/** \brief 获取跳表中指定节点的上一个节点(按节点值升序)
 *
 * \param node const hskiplist32_node_t* 当前节点
 * \return hskiplist32_node_t* 上一个节点,不存在返回NULL
 *
 */
hskiplist32_node_t *hskiplist32_prev(const hskiplist32_node_t *node);

/** \brief 循环遍历跳表(按节点值升序,过程中不可分离链表中的项)
 *
 * \param list              跳表
 * \param item              遍历所用的变量名称
 *
 */
#define HSKIPLIST32_FOREACH(list,item)      \
    for(hskiplist32_node_t * item=hskiplist32_first(list);item!=NULL;item=hskiplist32_next(item))

/** \brief 跳表枚举回调
 *
 * \param list hskiplist32_t* 跳表
 * \param node hskiplist32_node_t* 跳表节点
 * \param usr void* 用户参数
 *
 */
typedef void (*hskiplist32_on_enum_callback_t)(hskiplist32_t *list,hskiplist32_node_t *node,void *usr);

/** \brief 跳表枚举(按节点值升序)
 *
 * \param list const hskiplist32_t* 跳表
 * \param cb hskiplist32_on_enum_callback_t 跳表枚举回调
 * \param usr void* 用户参数
 *
 */
void hskiplist32_enum(const hskiplist32_t *list,hskiplist32_on_enum_callback_t cb,void *usr);

/* ============================== hskiplist64 ============================== */

struct hskiplist64_node;
typedef struct hskiplist64_node hskiplist64_node_t;
struct hskiplist64;
typedef struct hskiplist64 hskiplist64_t;

/** \brief hskiplist64节点高度回调
 *
 * \param list hskiplist64_t* 跳表
 * \param node hskiplist64_node_t* 节点
 * \param usr void* 用户参数
 * \return size_t 节点高度(层数),将被限制在1到64之间
 *
 */
typedef size_t (*hskiplist64_height_callback_t)(hskiplist64_t *list,hskiplist64_node_t *node,void *usr);

/** \brief hskiplist64节点(最大高度64)
 *
 */
struct hskiplist64_node
{
    uintptr_t value;                                            /**< 节点值,用于比较节点大小,由用户在初始化时写入 */
    uint16_t height;                                            /**< 节点实际高度(层数),由附加时的高度回调确定 */
    hskiplist64_node_t *prev;                                   /**< 第0层前一个节点,首节点为NULL */
    hskiplist64_node_t *forward[64];                            /**< 各层下一个节点 */
};

/** \brief hskiplist64跳表(最大高度64)
 *
 */
struct hskiplist64
{
    hskiplist64_node_t head;                                    /**< 头节点(守卫节点) */
    hskiplist64_node_t *tail;                                   /**< 第0层尾节点 */
    size_t node_count;                                          /**< 当前节点总数 */
    size_t level;                                               /**< 当前跳表实际使用的高度 */
    hskiplist64_height_callback_t height_cb;                    /**< 节点高度回调,为NULL时使用hgetrandom生成 */
    void *usr;                                                  /**< 高度回调用户参数 */
};

/** \brief 跳表初始化
 *
 * \param list hskiplist64_t* 跳表
 * \param height_cb hskiplist64_height_callback_t 节点高度回调,可为NULL
 * \param usr void* 节点高度回调用户参数
 *
 */
void hskiplist64_init(hskiplist64_t *list,hskiplist64_height_callback_t height_cb,void *usr);

/** \brief 获取节点大小(字节)
 *
 * \return size_t 节点大小,用户据此提供节点缓冲
 *
 */
size_t hskiplist64_node_size(void);

/** \brief 获取最大节点高度
 *
 * \return size_t 最大节点高度
 *
 */
size_t hskiplist64_max_height(void);

/** \brief 跳表节点初始化
 *
 * \param node hskiplist64_node_t* 跳表节点
 * \param value uintptr_t 节点值,用于比较节点大小
 *
 */
void hskiplist64_node_init(hskiplist64_node_t *node,uintptr_t value);

/** \brief 跳表是否为空
 *
 * \param list const hskiplist64_t* 跳表
 * \return bool 是否为空
 *
 */
bool hskiplist64_is_empty(const hskiplist64_t *list);

/** \brief 获取跳表中的节点总数
 *
 * \param list const hskiplist64_t* 跳表
 * \return size_t 当前节点总数,失败返回0
 *
 */
size_t hskiplist64_node_count(const hskiplist64_t *list);

/** \brief 将节点附加(插入)到跳表
 * 注意：节点由用户提供,本组件不进行任何内存分配。相同值的节点插入到已有相同值节点之前。
 *
 * \param list hskiplist64_t* 跳表
 * \param node hskiplist64_node_t* 待附加的节点
 * \return bool 是否成功附加
 *
 */
bool hskiplist64_attach(hskiplist64_t *list,hskiplist64_node_t *node);

/** \brief 将节点从跳表分离(移除)
 * 注意：本组件不进行任何内存释放。
 *
 * \param list hskiplist64_t* 跳表
 * \param node hskiplist64_node_t* 待分离的节点
 * \return bool 是否成功分离
 *
 */
bool hskiplist64_detach(hskiplist64_t *list,hskiplist64_node_t *node);

/** \brief 跳表查找回调
 *
 * \param list hskiplist64_t* 跳表
 * \param node hskiplist64_node_t* 查找到的节点
 * \param usr void* 用户参数
 *
 */
typedef void (*hskiplist64_on_find_callback_t)(hskiplist64_t *list,hskiplist64_node_t *node,void *usr);

/** \brief 查找指定值的所有节点(相同值的节点按升序依次回调)
 * 注意：回调过程中不可分离节点。
 *
 * \param list const hskiplist64_t* 跳表
 * \param value uintptr_t 节点值
 * \param cb hskiplist64_on_find_callback_t 查找回调,可为NULL,为NULL时仅计数
 * \param usr void* 用户参数
 * \return size_t 查找到的节点个数
 *
 */
size_t hskiplist64_find(const hskiplist64_t *list,uintptr_t value,hskiplist64_on_find_callback_t cb,void *usr);

/** \brief 获取跳表中的最小节点
 *
 * \param list const hskiplist64_t* 跳表
 * \return hskiplist64_node_t* 最小节点,空表返回NULL
 *
 */
hskiplist64_node_t *hskiplist64_first(const hskiplist64_t *list);

/** \brief 获取跳表中的最大节点
 *
 * \param list const hskiplist64_t* 跳表
 * \return hskiplist64_node_t* 最大节点,空表返回NULL
 *
 */
hskiplist64_node_t *hskiplist64_last(const hskiplist64_t *list);

/** \brief 获取跳表中指定节点的下一个节点(按节点值升序)
 *
 * \param node const hskiplist64_node_t* 当前节点
 * \return hskiplist64_node_t* 下一个节点,不存在返回NULL
 *
 */
hskiplist64_node_t *hskiplist64_next(const hskiplist64_node_t *node);

/** \brief 获取跳表中指定节点的上一个节点(按节点值升序)
 *
 * \param node const hskiplist64_node_t* 当前节点
 * \return hskiplist64_node_t* 上一个节点,不存在返回NULL
 *
 */
hskiplist64_node_t *hskiplist64_prev(const hskiplist64_node_t *node);

/** \brief 循环遍历跳表(按节点值升序,过程中不可分离链表中的项)
 *
 * \param list              跳表
 * \param item              遍历所用的变量名称
 *
 */
#define HSKIPLIST64_FOREACH(list,item)      \
    for(hskiplist64_node_t * item=hskiplist64_first(list);item!=NULL;item=hskiplist64_next(item))

/** \brief 跳表枚举回调
 *
 * \param list hskiplist64_t* 跳表
 * \param node hskiplist64_node_t* 跳表节点
 * \param usr void* 用户参数
 *
 */
typedef void (*hskiplist64_on_enum_callback_t)(hskiplist64_t *list,hskiplist64_node_t *node,void *usr);

/** \brief 跳表枚举(按节点值升序)
 *
 * \param list const hskiplist64_t* 跳表
 * \param cb hskiplist64_on_enum_callback_t 跳表枚举回调
 * \param usr void* 用户参数
 *
 */
void hskiplist64_enum(const hskiplist64_t *list,hskiplist64_on_enum_callback_t cb,void *usr);

/* ============================== hskiplist ============================== */

struct hskiplist_node;
typedef struct hskiplist_node hskiplist_node_t;
struct hskiplist;
typedef struct hskiplist hskiplist_t;

/** \brief hskiplist节点高度回调
 *
 * \param list hskiplist_t* 跳表
 * \param node hskiplist_node_t* 节点
 * \param usr void* 用户参数
 * \return size_t 节点高度(层数),将被限制在1到HSKIPLIST_MAX_HEIGHT之间
 *
 */
typedef size_t (*hskiplist_height_callback_t)(hskiplist_t *list,hskiplist_node_t *node,void *usr);

/** \brief hskiplist节点(最大高度HSKIPLIST_MAX_HEIGHT)
 *
 */
struct hskiplist_node
{
    uintptr_t value;                                            /**< 节点值,用于比较节点大小,由用户在初始化时写入 */
    uint16_t height;                                            /**< 节点实际高度(层数),由附加时的高度回调确定 */
    hskiplist_node_t *prev;                                     /**< 第0层前一个节点,首节点为NULL */
    hskiplist_node_t *forward[HSKIPLIST_MAX_HEIGHT];            /**< 各层下一个节点 */
};

/** \brief hskiplist跳表(最大高度HSKIPLIST_MAX_HEIGHT)
 *
 */
struct hskiplist
{
    hskiplist_node_t head;                                      /**< 头节点(守卫节点) */
    hskiplist_node_t *tail;                                     /**< 第0层尾节点 */
    size_t node_count;                                          /**< 当前节点总数 */
    size_t level;                                               /**< 当前跳表实际使用的高度 */
    hskiplist_height_callback_t height_cb;                      /**< 节点高度回调,为NULL时使用hgetrandom生成 */
    void *usr;                                                  /**< 高度回调用户参数 */
};

/** \brief 跳表初始化
 *
 * \param list hskiplist_t* 跳表
 * \param height_cb hskiplist_height_callback_t 节点高度回调,可为NULL
 * \param usr void* 节点高度回调用户参数
 *
 */
void hskiplist_init(hskiplist_t *list,hskiplist_height_callback_t height_cb,void *usr);

/** \brief 获取节点大小(字节)
 *
 * \return size_t 节点大小,用户据此提供节点缓冲
 *
 */
size_t hskiplist_node_size(void);

/** \brief 获取最大节点高度
 *
 * \return size_t 最大节点高度
 *
 */
size_t hskiplist_max_height(void);

/** \brief 跳表节点初始化
 *
 * \param node hskiplist_node_t* 跳表节点
 * \param value uintptr_t 节点值,用于比较节点大小
 *
 */
void hskiplist_node_init(hskiplist_node_t *node,uintptr_t value);

/** \brief 跳表是否为空
 *
 * \param list const hskiplist_t* 跳表
 * \return bool 是否为空
 *
 */
bool hskiplist_is_empty(const hskiplist_t *list);

/** \brief 获取跳表中的节点总数
 *
 * \param list const hskiplist_t* 跳表
 * \return size_t 当前节点总数,失败返回0
 *
 */
size_t hskiplist_node_count(const hskiplist_t *list);

/** \brief 将节点附加(插入)到跳表
 * 注意：节点由用户提供,本组件不进行任何内存分配。相同值的节点插入到已有相同值节点之前。
 *
 * \param list hskiplist_t* 跳表
 * \param node hskiplist_node_t* 待附加的节点
 * \return bool 是否成功附加
 *
 */
bool hskiplist_attach(hskiplist_t *list,hskiplist_node_t *node);

/** \brief 将节点从跳表分离(移除)
 * 注意：本组件不进行任何内存释放。
 *
 * \param list hskiplist_t* 跳表
 * \param node hskiplist_node_t* 待分离的节点
 * \return bool 是否成功分离
 *
 */
bool hskiplist_detach(hskiplist_t *list,hskiplist_node_t *node);

/** \brief 跳表查找回调
 *
 * \param list hskiplist_t* 跳表
 * \param node hskiplist_node_t* 查找到的节点
 * \param usr void* 用户参数
 *
 */
typedef void (*hskiplist_on_find_callback_t)(hskiplist_t *list,hskiplist_node_t *node,void *usr);

/** \brief 查找指定值的所有节点(相同值的节点按升序依次回调)
 * 注意：回调过程中不可分离节点。
 *
 * \param list const hskiplist_t* 跳表
 * \param value uintptr_t 节点值
 * \param cb hskiplist_on_find_callback_t 查找回调,可为NULL,为NULL时仅计数
 * \param usr void* 用户参数
 * \return size_t 查找到的节点个数
 *
 */
size_t hskiplist_find(const hskiplist_t *list,uintptr_t value,hskiplist_on_find_callback_t cb,void *usr);

/** \brief 获取跳表中的最小节点
 *
 * \param list const hskiplist_t* 跳表
 * \return hskiplist_node_t* 最小节点,空表返回NULL
 *
 */
hskiplist_node_t *hskiplist_first(const hskiplist_t *list);

/** \brief 获取跳表中的最大节点
 *
 * \param list const hskiplist_t* 跳表
 * \return hskiplist_node_t* 最大节点,空表返回NULL
 *
 */
hskiplist_node_t *hskiplist_last(const hskiplist_t *list);

/** \brief 获取跳表中指定节点的下一个节点(按节点值升序)
 *
 * \param node const hskiplist_node_t* 当前节点
 * \return hskiplist_node_t* 下一个节点,不存在返回NULL
 *
 */
hskiplist_node_t *hskiplist_next(const hskiplist_node_t *node);

/** \brief 获取跳表中指定节点的上一个节点(按节点值升序)
 *
 * \param node const hskiplist_node_t* 当前节点
 * \return hskiplist_node_t* 上一个节点,不存在返回NULL
 *
 */
hskiplist_node_t *hskiplist_prev(const hskiplist_node_t *node);

/** \brief 循环遍历跳表(按节点值升序,过程中不可分离链表中的项)
 *
 * \param list              跳表
 * \param item              遍历所用的变量名称
 *
 */
#define HSKIPLIST_FOREACH(list,item)      \
    for(hskiplist_node_t * item=hskiplist_first(list);item!=NULL;item=hskiplist_next(item))

/** \brief 跳表枚举回调
 *
 * \param list hskiplist_t* 跳表
 * \param node hskiplist_node_t* 跳表节点
 * \param usr void* 用户参数
 *
 */
typedef void (*hskiplist_on_enum_callback_t)(hskiplist_t *list,hskiplist_node_t *node,void *usr);

/** \brief 跳表枚举(按节点值升序)
 *
 * \param list const hskiplist_t* 跳表
 * \param cb hskiplist_on_enum_callback_t 跳表枚举回调
 * \param usr void* 用户参数
 *
 */
void hskiplist_enum(const hskiplist_t *list,hskiplist_on_enum_callback_t cb,void *usr);

#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HSKIPLIST_H__
