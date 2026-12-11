/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"
#include "hcrypto/hconstanttime.h"
#include "hcrypto/hsecurezero.h"

static bool hconstanttime_test_is_zero(const uint8_t *data,size_t length)
{
    uint8_t value=0;
    for(size_t i=0; i<length; i++)
    {
        value|=data[i];
    }
    return value==0;
}

int hconstanttime_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    uint8_t left[16];
    uint8_t right[16];
    for(size_t i=0; i<sizeof(left); i++)
    {
        left[i]=(uint8_t)(i+1);
        right[i]=(uint8_t)(i+1);
    }
    ok = (hconstant_time_memcmp(left,right,sizeof(left))==0) && ok;
    ok = (hconstant_time_memcmp(left,right,0)==0) && ok;
    for(size_t i=0; i<sizeof(left); i++)
    {
        right[i]^=0x80;
        ok = (hconstant_time_memcmp(left,right,sizeof(left))!=0) && ok;
        right[i]^=0x80;
    }
    {
        uint8_t buffer[64];
        memset(buffer,0xFF,sizeof(buffer));
        hsecure_zero(buffer,sizeof(buffer));
        ok = hconstanttime_test_is_zero(buffer,sizeof(buffer)) && ok;
    }
    {
        hpss_context_t context;
        memset(&context,0xA5,sizeof(context));
        hpss_context_deinit(&context);
        ok = hconstanttime_test_is_zero((const uint8_t *)&context,sizeof(context)) && ok;
    }
    {
        hhpke_context_t context;
        memset(&context,0xA5,sizeof(context));
        hhpke_cleanup(&context);
        ok = hconstanttime_test_is_zero((const uint8_t *)&context,sizeof(context)) && ok;
    }
    printf("hcrypto constant time/zero: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hconstanttime_test(argc,argv);
}
