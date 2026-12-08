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
//libfdt测试使用的64MB设备树
#include H3RDPARTY_MINI_RV32IMA_64MB_DTB_HEADER

static size_t libfdt_node_count=0;

int libfdt_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    h3rdparty_init();
    libfdt_node_count=0;
    {
        printf("h3rdparty_test:libfdt start!\r\n");
        hlibfdt_traverse_node(default64mbdtb,[](const void *fdt,int offset,const char *name,int depth,void *usr)
        {
            (void)usr;
            if(name==NULL||name[0]=='\0')
            {
                name="/";
            }
            libfdt_node_count++;
            printf("node=%s,depth=%d,property start\r\n",name,depth);
            hlibfdt_traverse_node_property(fdt,offset,[](const void *fdt,int offset,const char *name,const uint8_t *value,size_t value_length,void *usr)
            {
                (void)fdt;
                (void)offset;
                (void)usr;
                if(value==NULL || value_length==0)
                {
                    printf("\t%s\r\n",name);
                }
                else
                {
                    char buffer[4096]= {0};
                    hbase16_encode(buffer,sizeof(buffer)-1,value,value_length);
                    printf("\t%s:%s\r\n",name,buffer);
                }
            },NULL);
            printf("node=%s,depth=%d,property end\r\n",name,depth);
        },NULL);
        printf("h3rdparty_test:libfdt end!\r\n");
        if(libfdt_node_count==0)
        {
            ok=false;
        }
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return libfdt_test(argc,argv);
}
