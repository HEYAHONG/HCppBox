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

static void hskiplist_test_on_find(hskiplist_t *list,hskiplist_node_t *node,void *usr)
{
    size_t *count=(size_t *)usr;
    (void)list;
    printf("hskiplist_test:find[%d]=%d\r\n",(int)(*count),(int)node->value);
    (*count)++;
}

static size_t hskiplist_test_height(hskiplist_t *list,hskiplist_node_t *node,void *usr)
{
    size_t max_height=*(const size_t *)usr;
    size_t height=1;
    uint32_t random_value=0;
    (void)list;
    (void)node;
    if(hgetrandom(&random_value,sizeof(random_value),0) <= 0)
    {
        random_value=(uint32_t)rand();
    }
    while(height < max_height && (random_value&1))
    {
        height++;
        random_value>>=1;
    }
    return height;
}

int hskiplist_test(int argc,const char *argv[])
{
    bool ok=true;
    hskiplist_t list;
    hskiplist_node_t nodes[10];
    const uintptr_t values[10]= {5,3,8,3,9,1,3,7,6,3};
    const size_t node_count=sizeof(nodes)/sizeof(nodes[0]);
    size_t max_height=hskiplist_max_height();

    (void)argc;
    (void)argv;

    hdefaults_init();
    srand(0x12345678);
    hskiplist_init(&list,hskiplist_test_height,&max_height);
    for(size_t i=0; i<node_count; i++)
    {
        hskiplist_node_init(&nodes[i],values[i]);
        if(!hskiplist_attach(&list,&nodes[i]))
        {
            printf("hskiplist_test:attach failed\r\n");
            return 1;
        }
    }

    {
        size_t count=0;
        printf("hskiplist_test:sort=");
        HSKIPLIST_FOREACH(&list,item)
        {
            if(count!=0)
            {
                printf(",");
            }
            printf("%d",(int)item->value);
            count++;
        }
        printf("\r\n");
        printf("hskiplist_test:count=%d\r\n",(int)count);
        printf("hskiplist_test:node_count=%d\r\n",(int)hskiplist_node_count(&list));
    }

    printf("hskiplist_test:first=%d,last=%d\r\n",(int)hskiplist_first(&list)->value,(int)hskiplist_last(&list)->value);

    {
        size_t count=0;
        size_t find_count=hskiplist_find(&list,3,hskiplist_test_on_find,&count);
        printf("hskiplist_test:find value=3,count=%d,callback_count=%d\r\n",(int)find_count,(int)count);
    }
    printf("hskiplist_test:find value=4,count=%d\r\n",(int)hskiplist_find(&list,4,NULL,NULL));

    {
        //C++随机数测试,值域与固定数字隔离,便于同时验证固定结果
        std::random_device random_device;
        std::mt19937 random_engine(random_device());
        std::uniform_int_distribution<int> count_distribution(8,32);
        std::uniform_int_distribution<int> value_distribution(10,19);
        size_t random_count=(size_t)count_distribution(random_engine);
        std::vector<hskiplist_node_t> random_nodes(random_count);
        std::vector<uintptr_t> random_values(random_count);
        for(size_t i=0; i<random_count; i++)
        {
            uintptr_t value=(uintptr_t)value_distribution(random_engine);
            random_values[i]=value;
            hskiplist_node_init(&random_nodes[i],value);
            if(!hskiplist_attach(&list,&random_nodes[i]))
            {
                printf("hskiplist_test:random attach failed\r\n");
                return 1;
            }
        }
        printf("hskiplist_test:random_count=%d\r\n",(int)random_count);

        {
            size_t count=0;
            HSKIPLIST_FOREACH(&list,item)
            {
                count++;
            }
            printf("hskiplist_test:random_total_count=%d,node_count=%d\r\n",(int)count,(int)hskiplist_node_count(&list));
        }

        {
            uintptr_t target=random_values[random_count/2];
            size_t expected_count=0;
            for(size_t i=0; i<random_count; i++)
            {
                if(random_values[i]==target)
                {
                    expected_count++;
                }
            }
            size_t callback_count=0;
            size_t find_count=hskiplist_find(&list,target,hskiplist_test_on_find,&callback_count);
            printf("hskiplist_test:random find value=%d,count=%d,expected=%d,callback_count=%d\r\n",(int)target,(int)find_count,(int)expected_count,(int)callback_count);
        }

        {
            bool find_ok=true;
            for(size_t i=0; i<random_count; i++)
            {
                bool value_checked=false;
                for(size_t j=0; j<i; j++)
                {
                    if(random_values[j]==random_values[i])
                    {
                        value_checked=true;
                        break;
                    }
                }
                if(value_checked)
                {
                    continue;
                }
                size_t expected_count=0;
                for(size_t j=0; j<random_count; j++)
                {
                    if(random_values[j]==random_values[i])
                    {
                        expected_count++;
                    }
                }
                size_t find_count=hskiplist_find(&list,random_values[i],NULL,NULL);
                if(find_count!=expected_count)
                {
                    find_ok=false;
                    printf("hskiplist_test:random find value=%d expected=%d count=%d\r\n",(int)random_values[i],(int)expected_count,(int)find_count);
                }
            }
            size_t fixed_count=hskiplist_find(&list,3,NULL,NULL);
            if(fixed_count!=4)
            {
                find_ok=false;
                printf("hskiplist_test:random find value=3 expected=4 count=%d\r\n",(int)fixed_count);
            }
            printf("hskiplist_test:random_find_check=%d\r\n",(int)find_ok);
            if(!find_ok)
            {
                ok=false;
            }
        }

        for(size_t i=0; i<random_count; i++)
        {
            hskiplist_detach(&list,&random_nodes[i]);
        }

        {
            size_t count=0;
            HSKIPLIST_FOREACH(&list,item)
            {
                count++;
            }
            printf("hskiplist_test:random_detach_count=%d,node_count=%d\r\n",(int)count,(int)hskiplist_node_count(&list));
        }
    }

    for(size_t i=0; i<node_count; i++)
    {
        if(values[i]==3)
        {
            hskiplist_detach(&list,&nodes[i]);
        }
    }

    {
        size_t count=0;
        printf("hskiplist_test:sort_after_detach=");
        HSKIPLIST_FOREACH(&list,item)
        {
            if(count!=0)
            {
                printf(",");
            }
            printf("%d",(int)item->value);
            count++;
        }
        printf("\r\n");
        printf("hskiplist_test:count_after_detach=%d\r\n",(int)count);
    }
    printf("hskiplist_test:find value=3 after detach,count=%d\r\n",(int)hskiplist_find(&list,3,NULL,NULL));

    for(size_t i=0; i<node_count; i++)
    {
        if(values[i]!=3)
        {
            hskiplist_detach(&list,&nodes[i]);
        }
    }
    printf("hskiplist_test:empty=%d\r\n",(int)hskiplist_is_empty(&list));
    printf("hskiplist_test:end\r\n");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hskiplist_test(argc,argv);
}
