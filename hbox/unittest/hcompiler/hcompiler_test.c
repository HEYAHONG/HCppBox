/*
 * hbox 单元测试
 * 本文件参考 test/HBoxTest 中的测试内容，按组件/子组件拆分。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hbox.h"

#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "hbox.h"
#ifdef HAVE_STDATOMIC_H
#include "stdatomic.h"
#endif // HAVE_STDATOMIC_H

void c_compiler_test()
{
#ifdef __HAS_C11
    printf("hcompiler:C11\r\n");
#endif // __HAS_C11

#ifdef HAVE_STDATOMIC_H
    printf("hcompiler:have stdatomic.h\r\n");
#endif // HAVE_STDATOMIC_H

#ifdef __HAS_C17
    printf("hcompiler:C17\r\n");
#endif // __HAS_C17

#ifdef __HAS_C23
    printf("hcompiler:C23\r\n");
#endif // __HAS_C23

#ifdef __STDC_VERSION__
    printf("hcompiler:CVer=%d\r\n",(int)__C_VERSION);
#endif // __STDC_VERSION__

}

int hcompiler_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    c_compiler_test();

    printf("hcompiler: " __DATE__ " " __TIME__ "\r\n");

    printf("hcompiler:C Compiler __SDTC_VERSION__=%d\r\n",(int)hcompiler_get_stdc_version());

    printf("hcompiler:build time %04d/%02d/%02d %02d:%02d:%02d\r\n",hcompiler_get_date_year(),hcompiler_get_date_month(),hcompiler_get_date_day(),hcompiler_get_time_hour(),hcompiler_get_time_minute(),hcompiler_get_time_second());

#ifdef __HAS_CPP11
    printf("hcompiler:C++11\r\n");
#endif // __HAS_CPP11

#ifdef __HAS_CPP14
    printf("hcompiler:C++14\r\n");
#endif // __HAS_CPP14

#ifdef __HAS_CPP17
    printf("hcompiler:C++17\r\n");
#endif // __HAS_CPP17

#ifdef __HAS_CPP20
    printf("hcompiler:C++20\r\n");
#endif // __HAS_CPP20

#ifdef __HAS_CPP23
    printf("hcompiler:C++23\r\n");
#endif // __HAS_CPP23

#ifdef __cplusplus_date
    printf("hcompiler:C++Ver=%d\r\n",(int)__CPP_VERSION);
#endif // __cplusplus_date
    return 0;
}

int main(int argc,const char *argv[])
{
    return hcompiler_test(argc,argv);
}
