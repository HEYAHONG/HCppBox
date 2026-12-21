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
    hhsm_object_template_t object_template;
    hhsm_object_template_init(&object_template);
    ok=ok && (object_template.struct_size==(uint32_t)sizeof(object_template));
    hhsm_object_attributes_t object_attributes;
    memset(&object_attributes,0,sizeof(object_attributes));
    object_attributes.struct_size=(uint32_t)sizeof(object_attributes);
    hhsm_store_ops_t store_ops;
    hhsm_store_ops_init(&store_ops);
    ok=ok && (store_ops.abi_version==HHSM_STORE_ABI_VERSION);
#if HHSM_PKCS11_ENABLE
    hhsm_pkcs11_config_t pkcs11_config;
    hhsm_pkcs11_config_init(&pkcs11_config);
    ok=ok && (pkcs11_config.struct_size==(uint32_t)sizeof(pkcs11_config));
    ok=ok && (hhsm_pkcs11_error_from_ckr(CKR_OK)==HHSM_OK);
    hhsm_pkcs11_extension_t pkcs11_extension;
    hhsm_pkcs11_extension_init(&pkcs11_extension);
    ok=ok && (pkcs11_extension.abi_version==HHSM_PKCS11_EXTENSION_ABI_VERSION);
    ok=ok && (pkcs11_extension.struct_size==(uint32_t)sizeof(pkcs11_extension));
    hhsm_pkcs11_mechanism_map_t pkcs11_map;
    hhsm_pkcs11_mechanism_map_init(&pkcs11_map);
    ok=ok && (pkcs11_map.struct_size==(uint32_t)sizeof(pkcs11_map));
#endif
    hhsm_backup_params_t backup_params;
    hhsm_backup_params_init(&backup_params);
    ok=ok && (backup_params.struct_size==(uint32_t)sizeof(backup_params));
    ok=ok && (hhsm_error_string(HHSM_ERR_CONFLICT)!=NULL);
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
#if HHSM_PKCS11_ENABLE
            uint8_t vendor_output[4];
            size_t vendor_length=0U;
            ok=ok && (hhsm_provider_vendor_call(provider,1U,NULL,0U,vendor_output,sizeof(vendor_output),&vendor_length)==HHSM_ERR_NOT_SUPPORTED);
#endif
            ok=ok && (hhsm_context_unregister_provider(context,provider)==HHSM_OK);
        }
        hhsm_context_destroy(context);
    }
    printf("hhsm_header_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
