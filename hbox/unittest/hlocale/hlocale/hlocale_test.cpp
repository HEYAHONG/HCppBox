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

int hlocale_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    printf("hlocale:%s\r\n",hlocale_locale_get());
    printf("hlocale:UTF-8 = %s\r\n",hlocale_charset_is_utf8()?"true":"false");
    printf("hlocale:GB2312 = %s\r\n",hlocale_charset_is_gb2312()?"true":"false");
    return 0;
}

int main(int argc,const char *argv[])
{
    return hlocale_test(argc,argv);
}
