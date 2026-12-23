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

HSTACKLESSCOROUTINE_DECLARE_COROUTINE(co1_c)
HSTACKLESSCOROUTINE_DECLARE_COROUTINE(co1_cpp)
HSTACKLESSCOROUTINE_DECLARE_COROUTINE_GROUP(main)
HSTACKLESSCOROUTINE_GROUP_BLOCK_START(main)
HSTACKLESSCOROUTINE_GROUP_BLOCK_ITEM(co1_c)
HSTACKLESSCOROUTINE_GROUP_BLOCK_ITEM(co1_cpp)
HSTACKLESSCOROUTINE_GROUP_BLOCK_END(main)
static void hstacklesscoroutine2_co1(hstacklesscoroutine2_scheduler_t *scheduler,hstacklesscoroutine2_ccb_t *ccb,void *usr)
{
    (void)usr;
    static size_t i=0;
    while(i++<3)
    {
        printf("hstacklesscoroutine2 co1:%d!\r\n",(int)i);
        hstacklesscoroutine2_delay(scheduler,ccb,1);
    }
}
static void hstacklesscoroutine2_co2(hstacklesscoroutine2_scheduler_t *scheduler,hstacklesscoroutine2_ccb_t *ccb,void *usr)
{
    (void)usr;
    static size_t i=0;
    static bool is_await=false;
    if(!is_await)
    {
        is_await=true;
        hstacklesscoroutine2_await(scheduler,ccb,hstacklesscoroutine_awaiter2_init([](hstacklesscoroutine2_scheduler_t * sch,hstacklesscoroutine2_ccb_t *ccb,hstacklesscoroutine2_awaiter_t *awaiter) -> bool
        {
            (void)ccb;
            (void)sch;
            if(awaiter==NULL)
            {
                return true;
            }
            uintptr_t usr=0;
            memcpy(&usr,&awaiter->usr,sizeof(usr));
            if(usr > 1000)
            {
                return true;
            }
            usr++;
            memcpy(&awaiter->usr,&usr,sizeof(usr));
            return false;
        },(void *)(uintptr_t)0));
    }
    while(i++<4)
    {
        printf("hstacklesscoroutine2 co2:%d!\r\n",(int)i);
        hstacklesscoroutine2_delay(scheduler,ccb,1);
    }
}
static void hstacklesscoroutine2_co3(hstacklesscoroutine2_scheduler_t *scheduler,hstacklesscoroutine2_ccb_t *ccb,void *usr)
{
    (void)usr;
    static size_t i=0;
    while(i++<5)
    {
        printf("hstacklesscoroutine2 co3:%d!\r\n",(int)i);
        hstacklesscoroutine2_delay(scheduler,ccb,1);
    }
}

static void hstacklesscoroutine2_co4(hstacklesscoroutine2_scheduler_t *scheduler,hstacklesscoroutine2_ccb_t *ccb,void *usr)
{
    (void)usr;
    static size_t i=0;
    HSTACKLESSCOROUTINE2_BLOCK_START(ccb)
    HSTACKLESSCOROUTINE2_BLOCK_LABEL(ccb,1)
    printf("hstacklesscoroutine2 co4:step 1!\r\n");
    HSTACKLESSCOROUTINE2_BLOCK_POINT(ccb)
    printf("hstacklesscoroutine2 co4:step 2!\r\n");
    HSTACKLESSCOROUTINE2_BLOCK_POINT(ccb)
    printf("hstacklesscoroutine2 co4:step 3!\r\n");
    if(i++ < 2)
    {
        hstacklesscoroutine2_delay(scheduler,ccb,1);
    }
    HSTACKLESSCOROUTINE2_BLOCK_END(ccb)

    HSTACKLESSCOROUTINE2_BLOCK_START(ccb)
    printf("hstacklesscoroutine2 co4:step 4!\r\n");
    HSTACKLESSCOROUTINE2_BLOCK_POINT(ccb)
    printf("hstacklesscoroutine2 co4:step 5!\r\n");
    HSTACKLESSCOROUTINE2_BLOCK_POINT(ccb)
    printf("hstacklesscoroutine2 co4:step 6!\r\n");
    if(i++ < 4)
    {
        hstacklesscoroutine2_delay(scheduler,ccb,1);
    }
    if(i++ <= 5)
    {
        HSTACKLESSCOROUTINE2_BLOCK_GOTO(scheduler,ccb,1)
    }
    HSTACKLESSCOROUTINE2_BLOCK_END(ccb)
}


int hstacklesscoroutine_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    {
        //无栈协程测试
        {
            //版本1
            printf("hstacklesscoroutine:display coroutine!\r\n");
            {
                auto enum_cb=[](hstacklesscoroutine_entry_t entry)
                {
                    printf("hstacklesscoroutine:%08X\r\n",(int)(intptr_t)entry);
                };
                HSTACKLESSCOROUTINE_GROUP_FOREACH(main,enum_cb)
            }
            printf("hstacklesscoroutine_test1:start!\r\n");
            do
            {
                HSTACKLESSCOROUTINE_GROUP_ENTRY(main,NULL);
            }
            while(!hstacklesscoroutine_is_finished(HSTACKLESSCOROUTINE_GET_GLOBAL_CCB(co1_c)) || !hstacklesscoroutine_is_finished(HSTACKLESSCOROUTINE_GET_GLOBAL_CCB(co1_cpp)));
            printf("hstacklesscoroutine_test1:end!\r\n");
            printf("hstacklesscoroutine_test2:start!\r\n");
            hstacklesscoroutine_coroutine_restart(HSTACKLESSCOROUTINE_GET_GLOBAL_CCB(co1_c));
            hstacklesscoroutine_coroutine_restart(HSTACKLESSCOROUTINE_GET_GLOBAL_CCB(co1_cpp));
            do
            {
                HSTACKLESSCOROUTINE_ENTRY(co1_c);
                HSTACKLESSCOROUTINE_ENTRY(co1_cpp);
                if(hstacklesscoroutine_is_suspend(HSTACKLESSCOROUTINE_GET_GLOBAL_CCB(co1_c)))
                {
                    if(!hstacklesscoroutine_is_await(HSTACKLESSCOROUTINE_GET_GLOBAL_CCB(co1_c)))
                    {
                        hstacklesscoroutine_coroutine_resume(HSTACKLESSCOROUTINE_GET_GLOBAL_CCB(co1_c));
                    }
                }
                else
                {
                    hstacklesscoroutine_coroutine_suspend(HSTACKLESSCOROUTINE_GET_GLOBAL_CCB(co1_c));
                }
            }
            while(!hstacklesscoroutine_is_finished(HSTACKLESSCOROUTINE_GET_GLOBAL_CCB(co1_c)) || !hstacklesscoroutine_is_finished(HSTACKLESSCOROUTINE_GET_GLOBAL_CCB(co1_cpp)));
            printf("hstacklesscoroutine_test2:end!\r\n");
        }
        {
            //版本2
            uint32_t ccb_buffer1[1024]= {0};
            {
                hstacklesscoroutine2_ccb_t *ccb=hstacklesscoroutine2_ccb_init((void *)ccb_buffer1,sizeof(ccb_buffer1));
                hstacklesscoroutine2_ccb_set(ccb,hstacklesscoroutine2_task_init(hstacklesscoroutine2_co1,NULL));
                hstacklesscoroutine2_scheduler_ccb_register(NULL,ccb);
            }
            uint32_t ccb_buffer2[1024]= {0};
            {
                hstacklesscoroutine2_ccb_t *ccb=hstacklesscoroutine2_ccb_init((void *)ccb_buffer2,sizeof(ccb_buffer2));
                hstacklesscoroutine2_ccb_set(ccb,hstacklesscoroutine2_task_init(hstacklesscoroutine2_co2,NULL));
                hstacklesscoroutine2_scheduler_ccb_register(NULL,ccb);
            }
            uint32_t ccb_buffer3[1024]= {0};
            {
                hstacklesscoroutine2_ccb_t *ccb=hstacklesscoroutine2_ccb_init((void *)ccb_buffer3,sizeof(ccb_buffer3));
                hstacklesscoroutine2_ccb_set(ccb,hstacklesscoroutine2_task_init(hstacklesscoroutine2_co3,NULL));
                hstacklesscoroutine2_scheduler_ccb_register(NULL,ccb);
            }

            uint32_t ccb_buffer4[1024]= {0};
            {
                hstacklesscoroutine2_ccb_t *ccb=hstacklesscoroutine2_ccb_init((void *)ccb_buffer4,sizeof(ccb_buffer4));
                hstacklesscoroutine2_ccb_set(ccb,hstacklesscoroutine2_task_init(hstacklesscoroutine2_co4,NULL));
                hstacklesscoroutine2_scheduler_ccb_register(NULL,ccb);
            }

#ifdef HSTACKLESSCOROUTINE2_BARE_MACHINE
            printf("hstacklesscoroutine2:bare machine!\r\n");
#endif // HSTACKLESSCOROUTINE2_BARE_MACHINE

            //启动调度器
            hstacklesscoroutine2_scheduler_start(NULL);
        }
    }

    return 0;
}

int main(int argc,const char *argv[])
{
    return hstacklesscoroutine_test(argc,argv);
}
