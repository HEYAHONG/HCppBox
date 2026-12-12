/*
 * hbox 单元测试
 * NULL摘要（兼容OpenSSL NULL digest）空输出与参数测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

int hnull_digest_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    {
        static const size_t lengths[]= {0,1,7,64,255,4096};
        hnull_digest_context_t ctx;
        bool local=(HNULL_DIGEST_SIZE==0)
                   && (hnull_digest_starts(&ctx)==0);
        uint64_t total=0;
        for(size_t i=0; i<sizeof(lengths)/sizeof(lengths[0]); i++)
        {
            uint8_t buffer[4096];
            memset(buffer,0x5A,sizeof(buffer));
            local=(local && (hnull_digest_update(&ctx,buffer,lengths[i])==0));
            total+=lengths[i];
        }
        local=(local && (ctx.total==total))
              && (hnull_digest_finish(&ctx)==0)
              && (hnull_digest_finish(&ctx)==0);
        printf("hcrypto null digest: %s\r\n",local?"ok":"failed");
        ok=(ok && local);
    }

    {
        uint8_t data[8]= {1,2,3,4,5,6,7,8};
        uint8_t copy[8];
        memcpy(copy,data,sizeof(data));
        hnull_digest_context_t ctx;
        bool local=(hnull_digest_starts(&ctx)==0)
                   && (hnull_digest_update(&ctx,data,sizeof(data))==0)
                   && (memcmp(data,copy,sizeof(data))==0)
                   && (ctx.total==sizeof(data))
                   && (hnull_digest_finish(&ctx)==0)
                   && (hnull_digest(NULL,0)==0)
                   && (hnull_digest(data,sizeof(data))==0);
        printf("hcrypto null digest passthrough input: %s\r\n",local?"ok":"failed");
        ok=(ok && local);
    }

    {
        hnull_digest_context_t ctx;
        bool local=(hnull_digest_starts(NULL)!=0)
                   && (hnull_digest_starts(&ctx)==0)
                   && (hnull_digest_update(NULL,NULL,0)!=0)
                   && (hnull_digest_update(&ctx,NULL,0)==0)
                   && (hnull_digest_update(&ctx,NULL,1)!=0)
                   && (hnull_digest_finish(NULL)!=0)
                   && (hnull_digest_finish(&ctx)==0)
                   && (hnull_digest(NULL,1)!=0);
        printf("hcrypto null digest parameters: %s\r\n",local?"ok":"failed");
        ok=(ok && local);
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hnull_digest_test(argc,argv);
}
