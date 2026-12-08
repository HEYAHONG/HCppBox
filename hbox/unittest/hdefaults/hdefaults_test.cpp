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

#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "hbox.h"


int c_defaults_test(int argc,const char *argv[])
{
(void)argc;
(void)argv;
#if defined(HAVE_ATOMIC)
    {
        hatomic(int) a;
        a=0;
        a++;
        a&=0;
        a|=1;
        printf("hdefaults(c):hatomic addr=%p,value=%d\r\n",&a,(int)a);
    }
#endif
    return 0;
}

int hdefaults_test(int argc,const char *argv[])
{

    c_defaults_test(argc,argv);
    bool ok=true;

    {
#ifdef HDEFAULTS_BITS_16_OR_8
        printf("hdefaults:16/8 bits environment!\r\n");
#endif // HDEFAULTS_BITS_16_OR_8
#ifdef HDEFAULTS_BITS_32
        printf("hdefaults:32 bits environment!\r\n");
#endif // HDEFAULTS_BITS_32
#ifdef HDEFAULTS_BITS_64
        printf("hdefaults:64 bits environment!\r\n");
#endif // HDEFAULTS_BITS_64
#ifdef HDEFAULTS_BITS_ABOVE_64
        printf("hdefaults: above 64 bits environment!\r\n");
#endif // HDEFAULTS_BITS_ABOVE_64
    }

    {
        hdefaults_tick_t start=hdefaults_tick_get();
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        hdefaults_tick_t end=hdefaults_tick_get();
        printf("hdefaults_test:tick start=%" PRIu64 ",tick end=%" PRIu64 ",tick interval=20ms\r\n",(uint64_t)start,(uint64_t)end);
    }

    hdefaults_mutex_lock(NULL);
    hdefaults_mutex_unlock(NULL);
    void *ptr=hdefaults_malloc(1024,NULL);
    if(ptr==NULL)
    {
        printf("hdefaults_test:1st error\r\n");
        return -1;
    }
    printf("hdefaults_test:1st pointer addr=0x%" PRIX64 "\r\n",(uint64_t)(intptr_t)ptr);
    hdefaults_free(ptr,NULL);
    ptr=hdefaults_malloc(1024,NULL);
    if(ptr==NULL)
    {
        printf("hdefaults_test:2nd error\r\n");
        return -1;
    }
    printf("hdefaults_test:2nd pointer addr=0x%" PRIX64 "\r\n",(uint64_t)(intptr_t)ptr);
    hdefaults_free(ptr,NULL);

    {
        //usercall测试
        {
            hdefaults_tick_t tick=0;
            hdefaults_usercall(HDEFAULTS_USERCALL_NUMBER_TICK,&tick);
            printf("hdefaults usercall tick:number=%d,tick=%d\r\n",(int)HDEFAULTS_USERCALL_NUMBER_TICK,(int)tick);
        }
        {
            void *mem=NULL;
            hdefaults_usercall(HDEFAULTS_USERCALL_NUMBER_MALLOC,&mem,1024,NULL);
            printf("hdefaults usercall malloc:addr=0x%" PRIX64 "\r\n",(uint64_t)(intptr_t)ptr);
            int ret_value=0;
            hdefaults_usercall(HDEFAULTS_USERCALL_NUMBER_FREE,&ret_value,mem,NULL);
        }

        {
            int ret_value=0;
            hdefaults_usercall(HDEFAULTS_USERCALL_NUMBER_GLOCK,&ret_value,NULL);
            hdefaults_usercall(HDEFAULTS_USERCALL_NUMBER_GUNLOCK,&ret_value,NULL);
        }
    }

    {
        hgettimeofday_timeval_t tv= {0};
        hgettimeofday_timezone_t tz= {0};
        if(hgettimeofday(&tv,&tz)==0)
        {
            printf("hdefaults hgettimeofday: tv_sec=%" PRIu64 "\ttv_usec=%" PRIu64 "\ttz_minuteswest=%d\ttz_dsttime=%d\r\n",tv.tv_sec,tv.tv_usec,tz.tz_minuteswest,tz.tz_dsttime);
        }
    }

    {
        htime_t current_time=htime(NULL);
        htm_t   current_tm= *gmtime(&current_time);
        char    current_time_buffer[32]= {0};
        hlibc_ctime_r(&current_time,current_time_buffer);
        current_time_buffer[24]='\0';
        printf("hdefaults asctime_r:%s\r\n",current_time_buffer);
        htm_t   current_tm2= {0};
        memcpy(&current_tm2,&current_tm,sizeof(htm_t));
        hlibc_gmtime_r(&current_time,&current_tm2);
        bool gmtime_same=(0==memcmp(&current_tm2,&current_tm,sizeof(htm_t)));
        printf("hdefaults hgmtime_r:%s,time=%lu\r\n",gmtime_same?"ok":"failed",(unsigned long)current_time);
        if(!gmtime_same)
        {
            ok=false;
        }
        htm_t   current_tm3= {0};
        hlibc_localtime_r(&current_time,&current_tm3);
        bool mktime_same=(current_time==hlibc_mktime(&current_tm3));
        printf("hdefaults hlocaltime_r,hmktime:%s\r\n",mktime_same?"ok":"failed");
        if(!mktime_same)
        {
            ok=false;
        }
    }

    {
        uint8_t random_buffer[32]= {0};
        if(hgetrandom(random_buffer,sizeof(random_buffer),0) > 0)
        {
            printf("hdefaults hgetrandom:");
            for(size_t i=0; i<sizeof(random_buffer); i++)
            {
                printf("%02X",(int)random_buffer[i]);
            }
            printf("\r\n");
        }
    }

    {
        //Windows下的操作
#if defined(HDEFAULTS_OS_WINDOWS) || defined(HDEFAULTS_OS_CYGWIN)
        const char *crt_name="msvcrt.dll";
#elif   defined(HDEFAULTS_OS_LINUX) && defined(HDEFAULTS_BITS_64)
        const char *crt_name="/lib/x86_64-linux-gnu/libc.so.6";
#elif   defined(HDEFAULTS_OS_FREEBSD)
        const char *crt_name="/lib/libc.so.7";
#else
        const char *crt_name="dummy";
#endif
        void * handle=hdlopen(crt_name,HRTLD_LAZY);
        if(handle!=NULL)
        {
            printf("hdefaults libdl:open crt(%s) success!\r\n",crt_name);
            printf("hdefaults libdl:printf addr=%p\r\n",hdlsym(handle,"printf"));
            hdlclose(handle);
        }
        else
        {
            printf("hdefaults libdl:open crt(%s) failed!\r\n",crt_name);
        }

    }

    {
        printf("hdefaults libdl:symbol_table printf=%p\r\n",hdlsym(NULL,"printf"));
        printf("hdefaults libdl:symbol_table register!\r\n");
        static const hruntime_symbol_t symbol_table[]=
        {
            {
                "printf",(uintptr_t)&hprintf
            }
        };
        hruntime_symbol_dynamic_table_register(symbol_table,sizeof(symbol_table)/sizeof(symbol_table[0]));
        printf("hdefaults libdl:symbol_table printf=%p\r\n",hdlsym(NULL,"printf"));
        printf("hdefaults libdl:symbol_table unregister!\r\n");
        hruntime_symbol_dynamic_table_unregister(symbol_table,sizeof(symbol_table)/sizeof(symbol_table[0]));
        printf("hdefaults libdl:symbol_table printf=%p\r\n",hdlsym(NULL,"printf"));
    }

#if defined(HAVE_ATOMIC)
    {
        hatomic(int) a;
        a=0;
        a++;
        a&=0;
        a|=1;
        printf("hdefaults:hatomic addr=%p,value=%d\r\n",&a,(int)a);
    }
#endif

    {
        hthrd_t th1= {0};
        auto func=[](void *arg)->int
        {
            (void)arg;
            printf("hdefaults thread(sub):start\r\n");
            htimespec_t dur={1,0};
            hthrd_sleep(&dur,NULL);
            printf("hdefaults thread(sub):end\r\n");
            return 0;
        };
        printf("hdefaults thread:start\r\n");
#if defined(HAVE_THREAD_LOCAL)
        {
            static hthread_local int a=0;
            printf("hdefaults thread:hthread_local %p\r\n",&a);
        }
#endif
        if(hthrd_success==hthrd_create(&th1,func,NULL))
        {
            printf("hdefaults thread:wait thread(sub)\r\n");
            hthrd_join(th1,NULL);
            printf("hdefaults thread:end\r\n");
        }
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hdefaults_test(argc,argv);
}
