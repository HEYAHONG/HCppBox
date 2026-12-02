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

int common_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    hs_common_serial_8250_t dev;
    hs_common_serial_8250_init(&dev,[](hs_common_serial_8250_t *dev,hs_common_serial_8250_io_operate_t op,uint8_t *data)->bool
    {
        (void)dev;
        (void)op;
        (void)data;
        return true;
    },NULL,HS_COMMON_SERIAL_8250_CLK_FREQ);
    hs_common_serial_8250_config_baud_set(&dev,115200);
    printf("hsimulator common 8250:baud=%d,databits=%d,stopbits=%d\r\n",
           (int)hs_common_serial_8250_config_baud_get(&dev),
           (int)hs_common_serial_8250_config_databits_get(&dev),
           (int)hs_common_serial_8250_config_stopbits_get(&dev));
    return 0;
}

int main(int argc,const char *argv[])
{
    return common_test(argc,argv);
}
