/*
 * hbox 单元测试
 * MDC2（ISO 10118-2 / OpenSSL legacy）标准向量、增量与参数测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hmdc2_test_hex(const char *hex,uint8_t *output,size_t length)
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

static bool hmdc2_test_check(const char *name,const uint8_t *digest,const char *expected)
{
    uint8_t value[sizeof(hmdc2_mdc2_t)]= {0};
    bool ok=hmdc2_test_hex(expected,value,sizeof(value))
            && (memcmp(digest,value,sizeof(value))==0);
    printf("hcrypto mdc2 %s: %s\r\n",name,ok?"ok":"failed");
    return ok;
}

static bool hmdc2_test_incremental(const uint8_t *input,size_t length,size_t chunk,unsigned int pad_type,const char *expected)
{
    hmdc2_context_t ctx;
    hmdc2_mdc2_t digest= {0};
    uint8_t value[sizeof(hmdc2_mdc2_t)]= {0};
    if(!hmdc2_test_hex(expected,value,sizeof(value)))
    {
        return false;
    }
    if(hmdc2_starts_ex(&ctx,pad_type)!=0)
    {
        return false;
    }
    size_t offset=0;
    while(offset<length)
    {
        size_t step=(length-offset<chunk)?(length-offset):chunk;
        if(hmdc2_update(&ctx,input+offset,step)!=0)
        {
            return false;
        }
        offset+=step;
    }
    if(hmdc2_finish(&ctx,digest)!=0)
    {
        return false;
    }
    return memcmp(digest,value,sizeof(digest))==0;
}

int hmdc2_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    static const uint8_t message[]="Now is the time for all ";
    static const size_t message_length=sizeof(message)-1;
    static const char *expected_pad1="42E50CD224BACEBA760BDD2BD409281A";
    static const char *expected_pad2="2E4679B5ADD9CA7535D87AFEAB33BEE2";

    {
        hmdc2_mdc2_t digest= {0};
        bool local=(hmdc2_mdc2(NULL,0,digest)==0)
                   && hmdc2_test_check("empty",digest,"52525252525252522525252525252525")
                   && hmdc2_test_incremental(NULL,0,1,1,"52525252525252522525252525252525");
        ok=(ok && local);
    }
    {
        hmdc2_mdc2_t digest= {0};
        bool local=(hmdc2_mdc2(message,message_length,digest)==0)
                   && hmdc2_test_check("pad1",digest,expected_pad1);
        ok=(ok && local);
    }
    {
        hmdc2_context_t ctx;
        hmdc2_mdc2_t digest= {0};
        bool local=(hmdc2_starts_ex(&ctx,2)==0)
                   && (hmdc2_update(&ctx,message,message_length)==0)
                   && (hmdc2_finish(&ctx,digest)==0)
                   && hmdc2_test_check("pad2",digest,expected_pad2);
        ok=(ok && local);
    }
    {
        static const size_t chunk_sizes[]= {1,3,7,8,9,16};
        for(size_t i=0; i<sizeof(chunk_sizes)/sizeof(chunk_sizes[0]); i++)
        {
            bool local=hmdc2_test_incremental(message,message_length,chunk_sizes[i],1,expected_pad1)
                       && hmdc2_test_incremental(message,message_length,chunk_sizes[i],2,expected_pad2);
            printf("hcrypto mdc2 incremental chunk=%zu: %s\r\n",chunk_sizes[i],local?"ok":"failed");
            ok=(ok && local);
        }
    }
    {
        uint8_t data[17];
        for(size_t i=0; i<sizeof(data); i++)
        {
            data[i]=(uint8_t)(i*3+5);
        }
        bool local=true;
        for(size_t length=0; length<=sizeof(data); length++)
        {
            for(unsigned int pad_type=1; pad_type<=2; pad_type++)
            {
                hmdc2_mdc2_t one= {0};
                hmdc2_context_t ctx;
                hmdc2_mdc2_t inc= {0};
                local=(local && hmdc2_starts_ex(&ctx,pad_type)==0);
                if(length==0)
                {
                    local=(local && hmdc2_update(&ctx,NULL,0)==0);
                }
                else
                {
                    local=(local && hmdc2_update(&ctx,data,length)==0);
                }
                local=(local && hmdc2_finish(&ctx,inc)==0);
                if(pad_type==1)
                {
                    local=(local && hmdc2_mdc2(data,length,one)==0);
                }
                else
                {
                    hmdc2_context_t one_ctx;
                    local=(local && hmdc2_starts_ex(&one_ctx,pad_type)==0)
                          && (length==0 || hmdc2_update(&one_ctx,data,length)==0)
                          && (hmdc2_finish(&one_ctx,one)==0);
                }
                local=(local && memcmp(one,inc,sizeof(one))==0);
            }
        }
        printf("hcrypto mdc2 boundary: %s\r\n",local?"ok":"failed");
        ok=(ok && local);
    }

    {
        hmdc2_context_t ctx;
        hmdc2_mdc2_t digest= {0};
        bool local=(hmdc2_starts(NULL)!=0)
                   && (hmdc2_starts_ex(NULL,1)!=0)
                   && (hmdc2_starts(&ctx)==0)
                   && (hmdc2_update(NULL,NULL,0)!=0)
                   && (hmdc2_update(&ctx,NULL,0)==0)
                   && (hmdc2_update(&ctx,message,message_length)==0)
                   && (hmdc2_update(&ctx,NULL,1)!=0)
                   && (hmdc2_finish(&ctx,NULL)!=0)
                   && (hmdc2_finish(&ctx,digest)==0)
                   && (hmdc2_mdc2(message,message_length,NULL)!=0);
        printf("hcrypto mdc2 parameters: %s\r\n",local?"ok":"failed");
        ok=(ok && local);
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hmdc2_test(argc,argv);
}
