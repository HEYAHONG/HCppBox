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

int lz4_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    h3rdparty_init();
    const char * data="12346678901203349454558656767676976767677000000000000000000000000000000000000000000000000000000000sdefdefrfrgr";
    char data_compress[256]= {0};
    char data_uncompress[256]= {0};
    int data_compress_length=sizeof(data_compress);
    int data_uncompress_length=sizeof(data_uncompress);
    bool is_compress_success=false;
    if(0!=(data_compress_length=hlz4_compress(data,data_compress,strlen(data),data_compress_length)))
    {
        printf("h3rdparty_test:lz4 compress success!data_compress_length=%d\r\n",(int)data_compress_length);
        is_compress_success=true;
    }
    if(is_compress_success)
    {
        if(0!=(data_uncompress_length=hlz4_decompress(data_compress,data_uncompress,data_compress_length,data_uncompress_length)))
        {
            printf("h3rdparty_test:lz4 uncompress success!data_compress_length=%d\r\n",(int)data_uncompress_length);
        }
    }
    bool ok=(data_uncompress_length==(int)strlen(data) && memcmp(data,data_uncompress,data_uncompress_length)==0);
    printf("h3rdparty_test:lz4 compress test %s!\r\n",ok?"OK":"Failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return lz4_test(argc,argv);
}
