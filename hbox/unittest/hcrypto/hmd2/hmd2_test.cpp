/*
 * hbox 单元测试
 * MD2（RFC 1319）标准向量、增量与参数测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool hmd2_test_hex(const char *hex,uint8_t *output,size_t length)
{
    if(strlen(hex)!=length*2)
    {
        return false;
    }
    for(size_t i=0; i<length; i++)
    {
        unsigned int value=0;
        if(sscanf(&hex[i*2],"%02x",&value)!=1)
        {
            return false;
        }
        output[i]=(uint8_t)value;
    }
    return true;
}

static bool hmd2_test_check(const char *name,const uint8_t *digest,const char *expected)
{
    uint8_t value[sizeof(hmd2_md2_t)]= {0};
    bool ok=hmd2_test_hex(expected,value,sizeof(value))
            && (memcmp(digest,value,sizeof(value))==0);
    printf("hcrypto md2 %s: %s\r\n",name,ok?"ok":"failed");
    return ok;
}

static bool hmd2_test_incremental(const uint8_t *input,size_t length,size_t chunk,const uint8_t *expected)
{
    hmd2_context_t ctx;
    hmd2_md2_t digest= {0};
    if(hmd2_starts(&ctx)!=0)
    {
        return false;
    }
    size_t offset=0;
    while(offset<length)
    {
        size_t step=(length-offset<chunk)?(length-offset):chunk;
        if(hmd2_update(&ctx,input+offset,step)!=0)
        {
            return false;
        }
        offset+=step;
    }
    if(hmd2_finish(&ctx,digest)!=0)
    {
        return false;
    }
    return memcmp(digest,expected,sizeof(digest))==0;
}

int hmd2_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    static const char *messages[]=
    {
        "",
        "a",
        "abc",
        "message digest",
        "abcdefghijklmnopqrstuvwxyz",
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789",
        "12345678901234567890123456789012345678901234567890123456789012345678901234567890",
    };
    static const char *expected[]=
    {
        "8350E5A3E24C153DF2275C9F80692773",
        "32EC01EC4A6DAC72C0AB96FB34C0B5D1",
        "DA853B0D3F88D99B30283A69E6DED6BB",
        "AB4F496BFB2A530B219FF33031FE06B0",
        "4E8DDFF3650292AB5A4108C3AA47940B",
        "DA33DEF2A42DF13975352846C30338CD",
        "D5976F79D83D3A0DC9806C3C66F3EFD8",
    };
    static const size_t chunk_sizes[]= {1,3,15,16,17,64};
    for(size_t i=0; i<sizeof(messages)/sizeof(messages[0]); i++)
    {
        size_t length=strlen(messages[i]);
        hmd2_md2_t digest= {0};
        bool local=(hmd2_md2((const uint8_t *)messages[i],length,digest)==0);
        local=(local && hmd2_test_check(messages[i][0]==0?"empty":messages[i],digest,expected[i]));
        for(size_t j=0; j<sizeof(chunk_sizes)/sizeof(chunk_sizes[0]); j++)
        {
            uint8_t expected_value[sizeof(hmd2_md2_t)]= {0};
            hmd2_test_hex(expected[i],expected_value,sizeof(expected_value));
            local=(local && hmd2_test_incremental((const uint8_t *)messages[i],length,chunk_sizes[j],expected_value));
        }
        ok=(ok && local);
    }

    {
        hmd2_md2_t digest= {0};
        bool local=(hmd2_md2(NULL,0,digest)==0)
                   && hmd2_test_check("null-empty",digest,"8350E5A3E24C153DF2275C9F80692773");
        printf("hcrypto md2 null-empty: %s\r\n",local?"ok":"failed");
        ok=(ok && local);
    }

    {
        uint8_t data[33];
        for(size_t i=0; i<sizeof(data); i++)
        {
            data[i]=(uint8_t)(i*5+1);
        }
        bool local=true;
        for(size_t length=0; length<=sizeof(data); length++)
        {
            hmd2_md2_t one= {0};
            hmd2_context_t ctx;
            hmd2_md2_t inc= {0};
            local=(local && hmd2_md2(data,length,one)==0)
                  && (hmd2_starts(&ctx)==0)
                  && (length==0 || hmd2_update(&ctx,data,length)==0)
                  && (hmd2_finish(&ctx,inc)==0)
                  && (memcmp(one,inc,sizeof(one))==0);
        }
        printf("hcrypto md2 boundary: %s\r\n",local?"ok":"failed");
        ok=(ok && local);
    }

    {
        hmd2_context_t ctx;
        hmd2_md2_t digest= {0};
        bool local=(hmd2_starts(NULL)!=0)
                   && (hmd2_starts(&ctx)==0)
                   && (hmd2_update(NULL,NULL,0)!=0)
                   && (hmd2_update(&ctx,NULL,0)==0)
                   && (hmd2_update(&ctx,(const uint8_t *)"abc",3)==0)
                   && (hmd2_update(&ctx,NULL,1)!=0)
                   && (hmd2_finish(&ctx,NULL)!=0)
                   && (hmd2_finish(&ctx,digest)==0)
                   && (hmd2_md2((const uint8_t *)"abc",3,NULL)!=0);
        printf("hcrypto md2 parameters: %s\r\n",local?"ok":"failed");
        ok=(ok && local);
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hmd2_test(argc,argv);
}
