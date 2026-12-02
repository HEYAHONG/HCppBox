/*
 * hbox 单元测试
 * 本文件参考 test/HBoxTest 中的测试内容，按组件/子组件拆分。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <thread>
#include <chrono>
#include <functional>
#include <string>
#include <random>
#include <vector>
#include "hbox.h"

struct hdoublylinkedlist2_test_item
{
    int value;
    hdoublylinkedlist2_node_t node;
};

static void hdoublylinkedlist2_test_on_enum(hdoublylinkedlist2_t *list,hdoublylinkedlist2_node_t *node,void *usr)
{
    size_t *count=(size_t *)usr;
    (void)list;
    (void)node;
    (*count)++;
}

int hdoublylinkedlist2_test(int argc,const char *argv[])
{
    hdoublylinkedlist2_t list;
    struct hdoublylinkedlist2_test_item items[6];
    const int expected[]= {5,1,4,3,6,2};
    const int expected_reverse[]= {2,6,3,4,1,5};
    const int expected_after_remove[]= {5,1,3,6,2};
    bool ok=true;

    (void)argc;
    (void)argv;

    hdoublylinkedlist2_init(&list);
    for(size_t i=0; i<sizeof(items)/sizeof(items[0]); i++)
    {
        items[i].value=(int)(i+1);
        hdoublylinkedlist2_node_init(&items[i].node);
    }

    /* 在头节点前后及任意节点前后插入 */
    hdoublylinkedlist2_add_back(&list,&list.head,&items[0].node);
    hdoublylinkedlist2_add_front(&list,&list.head,&items[1].node);
    hdoublylinkedlist2_add_front(&list,&items[1].node,&items[2].node);
    hdoublylinkedlist2_add_back(&list,&items[0].node,&items[3].node);
    hdoublylinkedlist2_add_front(&list,&items[0].node,&items[4].node);
    hdoublylinkedlist2_add_back(&list,&items[2].node,&items[5].node);

    {
        size_t index=0;
        printf("hdoublylinkedlist2_test:forward=");
        HDOUBLYLINKEDLIST2_FOREACH(&list,item)
        {
            const struct hdoublylinkedlist2_test_item *test_item=GET_STRUCT_PTR_BY_MEMBER_PTR(item,struct hdoublylinkedlist2_test_item,node);
            if(index!=0)
            {
                printf(",");
            }
            printf("%d",test_item->value);
            if(index>=sizeof(expected)/sizeof(expected[0]) || test_item->value!=expected[index])
            {
                ok=false;
            }
            index++;
        }
        printf("\r\n");
        if(index!=sizeof(expected)/sizeof(expected[0]))
        {
            ok=false;
        }
    }

    {
        size_t index=0;
        printf("hdoublylinkedlist2_test:reverse=");
        for(hdoublylinkedlist2_node_t *item=list.head.prev; item!=&list.head; item=item->prev)
        {
            const struct hdoublylinkedlist2_test_item *test_item=GET_STRUCT_PTR_BY_MEMBER_PTR(item,struct hdoublylinkedlist2_test_item,node);
            if(index!=0)
            {
                printf(",");
            }
            printf("%d",test_item->value);
            if(index>=sizeof(expected_reverse)/sizeof(expected_reverse[0]) || test_item->value!=expected_reverse[index])
            {
                ok=false;
            }
            index++;
        }
        printf("\r\n");
        if(index!=sizeof(expected_reverse)/sizeof(expected_reverse[0]))
        {
            ok=false;
        }
    }

    {
        size_t enum_count=0;
        hdoublylinkedlist2_enum(&list,hdoublylinkedlist2_test_on_enum,&enum_count);
        printf("hdoublylinkedlist2_test:count=%d,enum_count=%d,empty=%d\r\n",
               (int)hdoublylinkedlist2_node_count(&list),(int)enum_count,(int)hdoublylinkedlist2_is_empty(&list));
        if(hdoublylinkedlist2_node_count(&list)!=6 || enum_count!=6 || hdoublylinkedlist2_is_empty(&list))
        {
            ok=false;
        }
    }

    /* 移除任意节点 */
    if(!hdoublylinkedlist2_remove(&list,&items[3].node))
    {
        ok=false;
    }
    {
        size_t index=0;
        printf("hdoublylinkedlist2_test:after_remove=");
        HDOUBLYLINKEDLIST2_FOREACH(&list,item)
        {
            const struct hdoublylinkedlist2_test_item *test_item=GET_STRUCT_PTR_BY_MEMBER_PTR(item,struct hdoublylinkedlist2_test_item,node);
            if(index!=0)
            {
                printf(",");
            }
            printf("%d",test_item->value);
            if(index>=sizeof(expected_after_remove)/sizeof(expected_after_remove[0]) || test_item->value!=expected_after_remove[index])
            {
                ok=false;
            }
            index++;
        }
        printf("\r\n");
        if(index!=sizeof(expected_after_remove)/sizeof(expected_after_remove[0]) || hdoublylinkedlist2_node_count(&list)!=5)
        {
            ok=false;
        }
    }

    /* 移除全部节点 */
    while(!hdoublylinkedlist2_is_empty(&list))
    {
        if(!hdoublylinkedlist2_remove(&list,list.head.next))
        {
            ok=false;
            break;
        }
    }
    printf("hdoublylinkedlist2_test:empty=%d,count=%d\r\n",
           (int)hdoublylinkedlist2_is_empty(&list),(int)hdoublylinkedlist2_node_count(&list));
    if(!hdoublylinkedlist2_is_empty(&list) || hdoublylinkedlist2_node_count(&list)!=0)
    {
        ok=false;
    }

    /* 清空后重新使用 */
    if(!hdoublylinkedlist2_add_back(&list,NULL,&items[0].node) ||
            hdoublylinkedlist2_node_count(&list)!=1 ||
            !hdoublylinkedlist2_remove(&list,&items[0].node) ||
            !hdoublylinkedlist2_is_empty(&list))
    {
        ok=false;
    }

    printf("hdoublylinkedlist2_test:check=%d\r\n",(int)ok);
    printf("hdoublylinkedlist2_test:end\r\n");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hdoublylinkedlist2_test(argc,argv);
}
