/*
 * hbox 单元测试
 * MT19937 种子与输出序列测试。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hbox.h"

static bool hrng_mt_test_seed1(void)
{
    static const uint32_t expected[]=
    {
        1791095845U,
        4282876139U,
        3093770124U,
        4005303368U,
        491263U
    };
    hrng_mt_context_t ctx=HRNG_MT_CONTEXT_INIT;
    hrng_mt_srand(&ctx,1);
    bool ok=true;
    for(size_t i=0; i<(sizeof(expected)/sizeof(expected[0])); i++)
    {
        uint32_t value=hrng_mt_rand(&ctx);
        if(value!=expected[i])
        {
            printf("hcrypto mt19937 seed=1 output %d=%" PRIu32 ",expected %" PRIu32 "\r\n",(int)i,value,expected[i]);
            ok=false;
        }
    }
    return ok;
}

static bool hrng_mt_test_reproducible(void)
{
    static const uint32_t seeds[]={0,1,12345,0xFFFFFFFFU};
    bool ok=true;
    for(size_t i=0; i<(sizeof(seeds)/sizeof(seeds[0])); i++)
    {
        hrng_mt_context_t a=HRNG_MT_CONTEXT_INIT;
        hrng_mt_context_t b=HRNG_MT_CONTEXT_INIT;
        hrng_mt_srand(&a,seeds[i]);
        hrng_mt_srand(&b,seeds[i]);
        bool same=true;
        for(size_t j=0; j<700; j++)
        {
            if(hrng_mt_rand(&a)!=hrng_mt_rand(&b))
            {
                same=false;
                break;
            }
        }
        if(!same)
        {
            printf("hcrypto mt19937 seed=%" PRIu32 " not reproducible\r\n",seeds[i]);
            ok=false;
        }
    }
    return ok;
}

static bool hrng_mt_test_zero_context(void)
{
    /*
     * 零初始化上下文（未使用HRNG_MT_CONTEXT_INIT）也必须使用调用者种子。
     */
    hrng_mt_context_t ctx;
    memset(&ctx,0,sizeof(ctx));
    hrng_mt_srand(&ctx,1);
    bool ok=(hrng_mt_rand(&ctx)==1791095845U);
    printf("hcrypto mt19937 zero-init context: %s\r\n",ok?"ok":"failed");
    return ok;
}

int hrng_mt_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    bool seed1=hrng_mt_test_seed1();
    bool reproducible=hrng_mt_test_reproducible();
    bool zero_context=hrng_mt_test_zero_context();
    printf("hcrypto mt19937 seed=1 first output: %s\r\n",seed1?"ok":"failed");
    printf("hcrypto mt19937 reproducible: %s\r\n",reproducible?"ok":"failed");
    ok=(ok && seed1 && reproducible && zero_context);
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hrng_mt_test(argc,argv);
}
