/*
 * hcppbox 单元测试
 * 本文件参考 test/HCPPObjectTest 中的测试内容。
 */
#include <stdio.h>
#include <stdint.h>
#include <atomic>
#include <thread>
#include <chrono>
#include "HCPPBox.h"

class HCPPObjectTestA
{
private:
    int m_A[100]= {0};
};

class HCPPObjectTestB
{
private:
    int m_B[100]= {0};
};

class HCPPObjectTestC:public HCPPObjectTestA,public HCPPObjectTestB,public HCPPObject
{
    O_HCPPOBJECT
public:
    HCPPObjectTestC(HCPPObject *parent=NULL):HCPPObject(parent)
    {
    }
};

static HCPPObjectTestC g_global;
static HCPPObjectTestC *g_global_heap=NULL;
static std::atomic<bool> g_thread_check_ok(false);

static void *hcppobject_test_getthis(HCPPObjectTestC *obj)
{
    return obj->GetVoidPtr();
}

int hcppobject_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    g_global_heap=new HCPPObjectTestC;
    {
        bool global_in_heap=g_global.IsInHeap();
        bool global_in_thread=g_global.IsInThread();
        bool heap_in_heap=g_global_heap->IsInHeap();
        bool heap_in_thread=g_global_heap->IsInThread();
        printf("hcppobject:g_global(%p) heap:%s thread:%s\r\n",
               hcppobject_test_getthis(&g_global),
               global_in_heap?"true":"false",
               global_in_thread?"true":"false");
        printf("hcppobject:g_global_heap(%p) heap:%s thread:%s\r\n",
               hcppobject_test_getthis(g_global_heap),
               heap_in_heap?"true":"false",
               heap_in_thread?"true":"false");
        if(global_in_heap)
        {
            ok=false;
        }
        if(!heap_in_heap || !heap_in_thread)
        {
            ok=false;
        }
    }

    g_thread_check_ok=false;
    std::thread([]()
    {
        bool heap_in_thread=g_global_heap->IsInThread();
        printf("hcppobject thread:g_global_heap(%p) heap:%s thread:%s\r\n",
               hcppobject_test_getthis(g_global_heap),
               g_global_heap->IsInHeap()?"true":"false",
               heap_in_thread?"true":"false");
        g_thread_check_ok=!heap_in_thread;
    }).join();

    delete g_global_heap;
    g_global_heap=NULL;

    if(!g_thread_check_ok)
    {
        ok=false;
    }

    {
        HCPPObjectTestC local;
        HCPPObjectTestC *local_heap=new HCPPObjectTestC;
        printf("hcppobject:local(%p) heap:%s thread:%s\r\n",
               hcppobject_test_getthis(&local),
               local.IsInHeap()?"true":"false",
               local.IsInThread()?"true":"false");
        printf("hcppobject:local_heap(%p) heap:%s thread:%s\r\n",
               hcppobject_test_getthis(local_heap),
               local_heap->IsInHeap()?"true":"false",
               local_heap->IsInThread()?"true":"false");
        if(local.IsInHeap() || !local_heap->IsInHeap() || !local_heap->IsInThread())
        {
            ok=false;
        }
        delete local_heap;
    }

    printf("hcppobject_test:%s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcppobject_test(argc,argv);
}
