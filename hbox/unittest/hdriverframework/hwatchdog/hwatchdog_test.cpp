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

int hwatchdog_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    return 0;
}

int main(int argc,const char *argv[])
{
    return hwatchdog_test(argc,argv);
}
