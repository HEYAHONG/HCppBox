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

int huuid_short_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    huuid_t uuid= {0};
    huuid_uuid_short32_set(uuid,0x12345678,huuid_ble_base128_uuid);
    bool short32_ok=(huuid_uuid_short32_get(uuid)==0x12345678) && huuid_is_uuid_short32(uuid,huuid_ble_base128_uuid);
    printf("huuid_short32:0x%08X,is_short32=%d\r\n",(unsigned)huuid_uuid_short32_get(uuid),(int)huuid_is_uuid_short32(uuid,huuid_ble_base128_uuid));
    if(!short32_ok)
    {
        ok=false;
    }
    huuid_uuid_short16_set(uuid,0xABCD,huuid_ble_base128_uuid);
    bool short16_ok=(huuid_uuid_short16_get(uuid)==0xABCD) && huuid_is_uuid_short16(uuid,huuid_ble_base128_uuid) && huuid_is_uuid_ble(uuid);
    printf("huuid_short16:0x%04X,is_short16=%d,is_ble=%d\r\n",(unsigned)huuid_uuid_short16_get(uuid),(int)huuid_is_uuid_short16(uuid,huuid_ble_base128_uuid),(int)huuid_is_uuid_ble(uuid));
    if(!short16_ok)
    {
        ok=false;
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return huuid_short_test(argc,argv);
}
