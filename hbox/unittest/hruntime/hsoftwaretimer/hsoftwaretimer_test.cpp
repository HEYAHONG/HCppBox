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

int hsoftwaretimer_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    hsoftwaretimer_timer_t *timer=hsoftwaretimer_timer_new();
    if(timer==NULL)
    {
        printf("hsoftwaretimer_test:create timer failed\r\n");
        return 1;
    }
    static bool timeout=false;
    hsoftwaretimer_timer_set_timeout_callback(timer,[](hsoftwaretimer_timer_t *timer)
    {
        (void)timer;
        timeout=true;
        printf("hsoftwaretimer_test:timeout\r\n");
    },NULL);
    hsoftwaretimer_timer_start(timer,1);
    for(size_t i=0;i<100 && !timeout;i++)
    {
        hsoftwaretimer_mainloop();
        hdefaults_tick_t start=hdefaults_tick_get();
        while((hdefaults_tick_get()-start)<1)
        {
        }
    }
    hsoftwaretimer_timer_delete(timer);
    printf("hsoftwaretimer_test:%s\r\n",timeout?"ok":"timeout not fired");
    return timeout?0:1;
}

int main(int argc,const char *argv[])
{
    return hsoftwaretimer_test(argc,argv);
}
