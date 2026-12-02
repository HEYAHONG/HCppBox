/*
 * hcppbox 单元测试
 * 本文件参考 test/HCPPObjectTest/Thread.cpp 中的测试内容。
 */
#include <stdio.h>
#include <stdint.h>
#include <atomic>
#include <thread>
#include <chrono>
#include "HCPPBox.h"

static std::atomic<int> g_thread_init_count(0);
static std::atomic<int> g_thread_update_count(0);

class HCPPThreadTestRunable:public HCPPObject
{
    O_HCPPOBJECT
public:
    HCPPThreadTestRunable(HCPPObject *parent):HCPPObject(parent)
    {
        printf("hcppthread:ctor %p\r\n",GetVoidPtr());
    }
    ~HCPPThreadTestRunable()
    {
        printf("hcppthread:dtor %p\r\n",GetVoidPtr());
    }
    void InvokeInit() override
    {
        g_thread_init_count++;
        printf("hcppthread:init %p\r\n",GetVoidPtr());
    }
    void InvokeUpdate() override
    {
        if(g_thread_update_count++ == 0)
        {
            printf("hcppthread:update %p\r\n",GetVoidPtr());
        }
    }
};

int hcppthread_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;

    HCPPThread *thread_handle=HCPPThread::New();
    if(thread_handle==NULL)
    {
        printf("hcppthread_test:create thread failed\r\n");
        return 1;
    }
    thread_handle->SetIdleSleepTime(std::chrono::milliseconds(10));

    (new HCPPThreadTestRunable(thread_handle))->SetRunable();
    (new HCPPThreadTestRunable(thread_handle))->SetRunable();

    std::this_thread::sleep_for(std::chrono::milliseconds(300));

    printf("hcppthread:init_count=%d,update_count=%d\r\n",
           (int)g_thread_init_count.load(),
           (int)g_thread_update_count.load());

    bool ok=(g_thread_init_count.load()==2 && g_thread_update_count.load()>0);

    thread_handle->DeleteThread();
    thread_handle=NULL;

    std::this_thread::sleep_for(std::chrono::milliseconds(300));

    printf("hcppthread_test:%s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcppthread_test(argc,argv);
}
