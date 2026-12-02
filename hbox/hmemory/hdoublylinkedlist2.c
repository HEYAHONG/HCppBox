/***************************************************************
 * Name:      hdoublylinkedlist2.c
 * Purpose:   实现hdoublylinkedlist2接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Generated: 由 DeepSeek V4.1 Flash 1017 生成
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hdoublylinkedlist2.h"

void hdoublylinkedlist2_init(hdoublylinkedlist2_t *list)
{
    if(list!=NULL)
    {
        list->head.next=&list->head;
        list->head.prev=&list->head;
        list->node_count=0;
    }
}

void hdoublylinkedlist2_node_init(hdoublylinkedlist2_node_t *node)
{
    if(node!=NULL)
    {
        node->next=node;
        node->prev=node;
    }
}

bool hdoublylinkedlist2_is_empty(const hdoublylinkedlist2_t *list)
{
    return (list==NULL || list->node_count==0);
}

size_t hdoublylinkedlist2_node_count(const hdoublylinkedlist2_t *list)
{
    return (list==NULL)?0:list->node_count;
}

bool hdoublylinkedlist2_add_front(hdoublylinkedlist2_t *list,hdoublylinkedlist2_node_t *item,hdoublylinkedlist2_node_t *new_node)
{
    if(list==NULL || new_node==NULL)
    {
        return false;
    }
    if(item==NULL)
    {
        item=&list->head;
    }
    new_node->next=item;
    new_node->prev=item->prev;
    item->prev->next=new_node;
    item->prev=new_node;
    list->node_count++;
    return true;
}

bool hdoublylinkedlist2_add_back(hdoublylinkedlist2_t *list,hdoublylinkedlist2_node_t *item,hdoublylinkedlist2_node_t *new_node)
{
    if(list==NULL || new_node==NULL)
    {
        return false;
    }
    if(item==NULL)
    {
        item=&list->head;
    }
    new_node->next=item->next;
    new_node->prev=item;
    item->next->prev=new_node;
    item->next=new_node;
    list->node_count++;
    return true;
}

bool hdoublylinkedlist2_remove(hdoublylinkedlist2_t *list,hdoublylinkedlist2_node_t *item)
{
    if(list==NULL || item==NULL || item==&list->head || list->node_count==0)
    {
        return false;
    }
    item->prev->next=item->next;
    item->next->prev=item->prev;
    item->next=item;
    item->prev=item;
    list->node_count--;
    return true;
}

void hdoublylinkedlist2_enum(hdoublylinkedlist2_t *list,hdoublylinkedlist2_on_enum_callback_t cb,void *usr)
{
    if(list==NULL || cb==NULL)
    {
        return;
    }
    HDOUBLYLINKEDLIST2_FOREACH(list,item)
    {
        cb(list,item,usr);
    }
}
