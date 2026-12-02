/***************************************************************
 * Name:      hskiplist.c
 * Purpose:   实现hskiplist接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-02
 * Generated: 由 DeepSeek V4.1 Flash 1017 生成
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hskiplist.h"
#include "hdefaults.h"
#include "string.h"

/*
 * 每种最大高度均生成独立的节点类型与函数,LEVELS为该类型的最大高度。
 */
#define HSKIPLIST_IMPLEMENT(name,LEVELS) \
void name##_init(name##_t *list,name##_height_callback_t height_cb,void *usr) \
{ \
    if(list!=NULL) \
    { \
        memset(&list->head,0,sizeof(list->head)); \
        list->head.height=LEVELS; \
        list->tail=NULL; \
        list->node_count=0; \
        list->level=1; \
        list->height_cb=height_cb; \
        list->usr=usr; \
    } \
} \
size_t name##_node_size(void) \
{ \
    return sizeof(name##_node_t); \
} \
size_t name##_max_height(void) \
{ \
    return LEVELS; \
} \
void name##_node_init(name##_node_t *node,uintptr_t value) \
{ \
    if(node!=NULL) \
    { \
        /*未使用的forward项不初始化,附加时会覆盖实际使用的项*/ \
        node->value=value; \
        node->height=0; \
        node->prev=NULL; \
    } \
} \
bool name##_is_empty(const name##_t *list) \
{ \
    return (name##_node_count(list)==0); \
} \
size_t name##_node_count(const name##_t *list) \
{ \
    if(list==NULL) \
    { \
        return 0; \
    } \
    return list->node_count; \
} \
static inline size_t name##_get_height(const name##_t *list,name##_node_t *node) \
{ \
    size_t height=0; \
    if(list->height_cb!=NULL) \
    { \
        height=list->height_cb((name##_t *)list,node,list->usr); \
    } \
    else \
    { \
        /*缺省高度使用hgetrandom生成,失败时回退到value%最大高度*/ \
        uint32_t random_value=0; \
        if(hgetrandom(&random_value,sizeof(random_value),0) > 0) \
        { \
            height=1; \
            while(height < LEVELS && (random_value&1)) \
            { \
                height++; \
                random_value>>=1; \
            } \
        } \
        else \
        { \
            height=(size_t)(node->value%LEVELS); \
            if(height==0) \
            { \
                height=LEVELS; \
            } \
        } \
    } \
    if(height==0) \
    { \
        height=1; \
    } \
    if(height>LEVELS) \
    { \
        height=LEVELS; \
    } \
    return height; \
} \
bool name##_attach(name##_t *list,name##_node_t *node) \
{ \
    if(list==NULL || node==NULL) \
    { \
        return false; \
    } \
    size_t height=name##_get_height(list,node); \
    name##_node_t *update[LEVELS]; \
    name##_node_t *current=&list->head; \
    size_t i=list->level; \
    /*从高层到低层查找各层的前驱节点*/ \
    while(i > 0) \
    { \
        name##_node_t *next; \
        i--; \
        next=current->forward[i]; \
        while(next!=NULL && next->value < node->value) \
        { \
            current=next; \
            next=next->forward[i]; \
        } \
        update[i]=current; \
    } \
    /*新高度超过当前跳表高度时,新层的前驱为头节点*/ \
    while(list->level < height) \
    { \
        update[list->level]=&list->head; \
        list->level++; \
    } \
    node->height=(uint16_t)height; \
    for(i=0; i < height; i++) \
    { \
        node->forward[i]=update[i]->forward[i]; \
        update[i]->forward[i]=node; \
    } \
    node->prev=(update[0]==&list->head)?NULL:update[0]; \
    if(node->forward[0]!=NULL) \
    { \
        node->forward[0]->prev=node; \
    } \
    else \
    { \
        list->tail=node; \
    } \
    list->node_count++; \
    return true; \
} \
bool name##_detach(name##_t *list,name##_node_t *node) \
{ \
    if(list==NULL || node==NULL || node->height==0 || node->height > LEVELS || node->height > list->level) \
    { \
        return false; \
    } \
    size_t height=node->height; \
    name##_node_t *update[LEVELS]; \
    name##_node_t *current=&list->head; \
    size_t i=list->level; \
    /*先在高于节点高度的层中定位到最后一个小值节点*/ \
    while(i > height) \
    { \
        name##_node_t *next; \
        i--; \
        next=current->forward[i]; \
        while(next!=NULL && next->value < node->value) \
        { \
            current=next; \
            next=next->forward[i]; \
        } \
    } \
    /*由高到低定位节点在各层的前驱,相同值节点可正确区分*/ \
    while(i > 0) \
    { \
        name##_node_t *next; \
        i--; \
        next=current->forward[i]; \
        while(next!=NULL && next!=node && next->value <= node->value) \
        { \
            current=next; \
            next=next->forward[i]; \
        } \
        update[i]=current; \
    } \
    if(update[0]->forward[0]!=node) \
    { \
        return false; \
    } \
    for(i=0; i < height; i++) \
    { \
        update[i]->forward[i]=node->forward[i]; \
    } \
    if(node->forward[0]!=NULL) \
    { \
        node->forward[0]->prev=node->prev; \
    } \
    else \
    { \
        list->tail=node->prev; \
    } \
    node->height=0; \
    node->prev=NULL; \
    list->node_count--; \
    while(list->level > 1 && list->head.forward[list->level-1]==NULL) \
    { \
        list->level--; \
    } \
    return true; \
} \
size_t name##_find(const name##_t *list,uintptr_t value,name##_on_find_callback_t cb,void *usr) \
{ \
    if(list==NULL) \
    { \
        return 0; \
    } \
    const name##_node_t *current=&list->head; \
    size_t i=list->level; \
    while(i > 0) \
    { \
        const name##_node_t *next; \
        i--; \
        next=current->forward[i]; \
        while(next!=NULL && next->value < value) \
        { \
            current=next; \
            next=next->forward[i]; \
        } \
    } \
    size_t count=0; \
    name##_node_t *node=current->forward[0]; \
    while(node!=NULL && node->value==value) \
    { \
        if(cb!=NULL) \
        { \
            cb((name##_t *)list,node,usr); \
        } \
        count++; \
        node=node->forward[0]; \
    } \
    return count; \
} \
name##_node_t *name##_first(const name##_t *list) \
{ \
    if(list==NULL) \
    { \
        return NULL; \
    } \
    return list->head.forward[0]; \
} \
name##_node_t *name##_last(const name##_t *list) \
{ \
    if(list==NULL) \
    { \
        return NULL; \
    } \
    return list->tail; \
} \
name##_node_t *name##_next(const name##_node_t *node) \
{ \
    if(node==NULL) \
    { \
        return NULL; \
    } \
    return node->forward[0]; \
} \
name##_node_t *name##_prev(const name##_node_t *node) \
{ \
    if(node==NULL) \
    { \
        return NULL; \
    } \
    return node->prev; \
} \
void name##_enum(const name##_t *list,name##_on_enum_callback_t cb,void *usr) \
{ \
    if(list==NULL || cb==NULL) \
    { \
        return; \
    } \
    for(name##_node_t *item=name##_first(list);item!=NULL;item=name##_next(item)) \
    { \
        cb((name##_t *)list,item,usr); \
    } \
}

HSKIPLIST_IMPLEMENT(hskiplist8,8)
HSKIPLIST_IMPLEMENT(hskiplist16,16)
HSKIPLIST_IMPLEMENT(hskiplist32,32)
HSKIPLIST_IMPLEMENT(hskiplist64,64)
HSKIPLIST_IMPLEMENT(hskiplist,HSKIPLIST_MAX_HEIGHT)

#undef HSKIPLIST_IMPLEMENT
