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

static const char **main_envp=NULL;

int nanopb_test(int argc,const char *argv[])
{
    bool ok=true;
    h3rdparty_init();
    printf("h3rdparty nanopb start!\r\n");
    {
        uint8_t buffer[32*1024]= {0};
        size_t buffer_length=hnanopb_msg_main_entry_with_envp_encode(buffer,sizeof(buffer),argc,argv,main_envp);
        if(buffer_length==0)
        {
            ok=false;
        }
        for(size_t i=0; i<buffer_length; i++)
        {
            if(i!=0 && (i%16) == 0)
            {
                printf("\r\n");
            }
            printf("%02X ",(int)buffer[i]);
        }
        printf("\r\n");
        printf("h3rdparty nanopb decode!\r\n");
        hnanobp_msg_main_entry_with_envp_decode(buffer,buffer_length,[](int argc,void *usr) -> bool
        {
            (void)usr;
            printf("argc:%d\r\n",argc);
            return true;
        },[](void *ctx,hnanobp_msg_main_entry_argv_read_t readfunc,size_t length,void *usr)->bool
        {
            (void)usr;
            char buffer[4096]={0};
            if(readfunc==NULL)
            {
                return false;
            }
            if(!readfunc(ctx,buffer,sizeof(buffer)-1))
            {
                return false;
            }
            printf("argv(length=%d):%s\r\n",(int)length,buffer);
            return true;
        },[](void *ctx,hnanobp_msg_main_entry_argv_read_t readfunc,size_t length,void *usr)->bool
        {
            (void)usr;
            char buffer[4096]={0};
            if(readfunc==NULL)
            {
                return false;
            }
            if(!readfunc(ctx,buffer,sizeof(buffer)-1))
            {
                return false;
            }
            printf("envp(length=%d):%s\r\n",(int)length,buffer);
            return true;
        },NULL);
    }
    printf("h3rdparty nanopb end!\r\n");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return nanopb_test(argc,argv);
}
