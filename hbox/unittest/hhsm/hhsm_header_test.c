/*
 * hbox 单元测试
 * HSM公共头文件C语言可编译性与最小桩链接检查。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=ok && (hhsm_error_string(HHSM_OK)!=NULL);
    uint8_t buffer[16];
    memset(buffer,0xFF,sizeof(buffer));
    hhsm_secure_zero(buffer,sizeof(buffer));
    for(size_t i=0;i<sizeof(buffer);i++)
    {
        ok=ok && (buffer[i]==0U);
    }
    hhsm_runtime_config_t runtime_config;
    hhsm_runtime_config_init(&runtime_config);
    ok=ok && (runtime_config.struct_size==(uint32_t)sizeof(runtime_config));
    hhsm_context_t *context=NULL;
    hhsm_error_t err=hhsm_context_create(&runtime_config,&context);
    ok=ok && (err==HHSM_OK) && (context!=NULL);
    if(context!=NULL)
    {
        hhsm_provider_t *provider=NULL;
        hhsm_provider_ops_t ops;
        hhsm_provider_ops_init(&ops);
        err=hhsm_context_register_provider(context,"stub",&ops,NULL,&provider);
        ok=ok && (err==HHSM_OK) && (provider!=NULL);
        if(provider!=NULL)
        {
            const char *name=hhsm_provider_get_name(provider);
            ok=ok && (name!=NULL) && (strcmp(name,"stub")==0);
            ok=ok && (hhsm_context_unregister_provider(context,provider)==HHSM_OK);
        }
        hhsm_context_destroy(context);
    }
    printf("hhsm_header_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
