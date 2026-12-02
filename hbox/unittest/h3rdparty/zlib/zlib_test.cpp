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

int zlib_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    h3rdparty_init();
    const char * data="12346678901203349454558656767676976767677000000000000000000000000000000000000000000000000000000000sdefdefrfrgr";
    uint8_t data_compress[256]= {0};
    uint8_t data_uncompress[256]= {0};
    unsigned long data_compress_length=sizeof(data_compress);
    unsigned long data_uncompress_length=sizeof(data_uncompress);
    bool is_compress_success=false;
    if(hzlib_compress2(data_compress,&data_compress_length,(const uint8_t *)data,strlen(data),9))
    {
        printf("h3rdparty_test:zlib compress success!data_compress_length=%d\r\n",(int)data_compress_length);
        is_compress_success=true;
    }
    if(is_compress_success)
    {
        if(hzlib_uncompress(data_uncompress,&data_uncompress_length,(const uint8_t *)data_compress,data_compress_length))
        {
            printf("h3rdparty_test:zlib uncompress success!data_uncompress_length=%d\r\n",(int)data_uncompress_length);
        }
    }
    printf("h3rdparty_test:zlib compress test %s!\r\n",(data_uncompress_length==strlen(data) && memcmp(data,data_uncompress,data_uncompress_length)==0)?"OK":"Failed");
    return (data_uncompress_length==strlen(data) && memcmp(data,data_uncompress,data_uncompress_length)==0)?0:1;
}

int main(int argc,const char *argv[])
{
    return zlib_test(argc,argv);
}
