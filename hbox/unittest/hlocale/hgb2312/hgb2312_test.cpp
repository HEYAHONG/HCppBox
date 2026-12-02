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

int hgb2312_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    const char *const utf8_test_string="test测试";
    hunicode_char_t unicode_string[32]= {0};
    hunicode_char_from_utf8_string(unicode_string,sizeof(unicode_string)/sizeof(unicode_string[0]),utf8_test_string);
    char gb2312_string[sizeof(unicode_string)*2]= {0};
    hgb2312_string_from_unicode(gb2312_string,sizeof(gb2312_string)/sizeof(gb2312_string[0]),unicode_string,sizeof(unicode_string)/sizeof(unicode_string[0]));
    hunicode_char_t unicode_string2[sizeof(unicode_string)]= {0};
    hgb2312_string_to_unicode(unicode_string2,sizeof(unicode_string2)/sizeof(unicode_string2[0]),gb2312_string,sizeof(gb2312_string)/sizeof(gb2312_string[0]));
    printf("hgb2312_test:%s\r\n",gb2312_string);
    bool same=(memcmp(unicode_string,unicode_string2,sizeof(unicode_string))==0);
    printf("hgb2312_test:gb2312 string convert %s\r\n",same?"ok":"failed");
    if(!same)
    {
        ok=false;
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hgb2312_test(argc,argv);
}
