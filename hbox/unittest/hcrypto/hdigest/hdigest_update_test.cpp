/*
 * hbox 单元测试：MD4/MD5/RIPEMD-160/SM3 流式更新参数校验与长度计数。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

template <typename Ctx>
static bool hdigest_test_update(const char *name,
                                int (*starts)(Ctx *),
                                int (*update)(Ctx *,const uint8_t *,size_t),
                                int (*finish)(Ctx *,uint8_t *),
                                void (*add_length)(Ctx *,size_t),
                                size_t digest_size)
{
    bool ok=true;
    Ctx ctx;
    Ctx snapshot;
    uint8_t data[80];
    uint8_t digest[64];
    for(size_t i=0; i<sizeof(data); i++)
    {
        data[i]=(uint8_t)(i*13+7);
    }
    memset(digest,0,sizeof(digest));

    ok=ok && (starts(&ctx)==0);
    snapshot=ctx;
    ok=ok && (update(&ctx,NULL,1)==-1) && (memcmp(&ctx,&snapshot,sizeof(ctx))==0);
    ok=ok && (update(&ctx,NULL,0)==0) && (memcmp(&ctx,&snapshot,sizeof(ctx))==0);
    ok=ok && (update(&ctx,data,0)==0) && (memcmp(&ctx,&snapshot,sizeof(ctx))==0);
    ok=ok && (update(&ctx,data,17)==0);
    snapshot=ctx;
    ok=ok && (update(&ctx,NULL,5)==-1) && (memcmp(&ctx,&snapshot,sizeof(ctx))==0);

    ok=ok && (starts(&ctx)==0);
    ctx.total[0]=0xFFFFFFF0u;
    ctx.total[1]=0;
    ok=ok && (update(&ctx,data,0x20)==0) && (ctx.total[0]==0x10u) && (ctx.total[1]==1u);

    ok=ok && (starts(&ctx)==0);
    add_length(&ctx,(size_t)0xFFFFFFFFu);
    ok=ok && (ctx.total[0]==0xFFFFFFFFu) && (ctx.total[1]==0);
    add_length(&ctx,(size_t)1);
    ok=ok && (ctx.total[0]==0) && (ctx.total[1]==1);
#if SIZE_MAX > 0xFFFFFFFFu
    ok=ok && (starts(&ctx)==0);
    add_length(&ctx,(size_t)(((uint64_t)1u<<32)+0xFFFFFFFFULL));
    ok=ok && (ctx.total[0]==0xFFFFFFFFu) && (ctx.total[1]==1);
    add_length(&ctx,(size_t)1);
    ok=ok && (ctx.total[0]==0) && (ctx.total[1]==2);
    ok=ok && (starts(&ctx)==0);
    add_length(&ctx,(size_t)(((uint64_t)1u<<32)+5u));
    ok=ok && (ctx.total[0]==5) && (ctx.total[1]==1);
#endif

    ok=ok && (starts(&ctx)==0) && (update(&ctx,data,sizeof(data))==0)
         && (finish(&ctx,digest)==0) && (digest_size<=sizeof(digest));
    printf("hcrypto %s update state: %s\r\n",name,ok?"ok":"failed");
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=hdigest_test_update<hmd4_context_t>("md4",hmd4_starts,hmd4_update,hmd4_finish,hmd4_test_add_length,sizeof(hmd4_md4_t)) && ok;
    ok=hdigest_test_update<hmd5_context_t>("md5",hmd5_starts,hmd5_update,hmd5_finish,hmd5_test_add_length,sizeof(hmd5_md5_t)) && ok;
    ok=hdigest_test_update<hripemd160_context_t>("ripemd160",hripemd160_starts,hripemd160_update,hripemd160_finish,hripemd160_test_add_length,sizeof(hripemd160_ripemd160_t)) && ok;
    ok=hdigest_test_update<hsm3_context_t>("sm3",hsm3_starts,hsm3_update,hsm3_finish,hsm3_test_add_length,sizeof(hsm3_sm3_t)) && ok;
    return ok?0:1;
}
