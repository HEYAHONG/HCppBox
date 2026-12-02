/*
 * hcppbox 单元测试
 * 本文件参考 test/HCPPObjectTest/Timer.cpp 中的测试内容。
 */
#include <stdio.h>
#include <stdint.h>
#include <atomic>
#include <thread>
#include <chrono>
#include "HCPPBox.h"

static std::atomic<int> g_timer_oneshot_count(0);
static std::atomic<int> g_timer_periodic_count(0);

int hcpptimer_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;

    printf("hcpptimer:one shot test\r\n");
    for(size_t i=0; i<3; i++)
    {
        new HCPPTimer(NULL,std::chrono::milliseconds(50),[](HCPPTimer *timer)
        {
            (void)timer;
            g_timer_oneshot_count++;
        },true);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(300));

    printf("hcpptimer:periodic test\r\n");
    HCPPThread *thread_handle=HCPPThread::New();
    if(thread_handle==NULL)
    {
        printf("hcpptimer_test:create thread failed\r\n");
        return 1;
    }
    thread_handle->SetIdleSleepTime(std::chrono::milliseconds(10));
    new HCPPTimer(thread_handle,std::chrono::milliseconds(50),[](HCPPTimer *timer)
    {
        int count=++g_timer_periodic_count;
        printf("hcpptimer:periodic count=%d\r\n",count);
        if(count>=3)
        {
            timer->DeleteTimer();
        }
    },false);
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    thread_handle->DeleteThread();
    thread_handle=NULL;
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    printf("hcpptimer:oneshot_count=%d,periodic_count=%d\r\n",
           (int)g_timer_oneshot_count.load(),
           (int)g_timer_periodic_count.load());

    bool ok=(g_timer_oneshot_count.load()==3 && g_timer_periodic_count.load()>=3);
    printf("hcpptimer_test:%s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcpptimer_test(argc,argv);
}
