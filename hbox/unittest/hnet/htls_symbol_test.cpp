/*
 * hbox 单元测试
 * 校验htls上下文锁回调公共API已进入hruntime符号表。
 */
#include <stdint.h>
#include <stdio.h>
#include "hbox.h"

typedef struct
{
    const char *name;
    uintptr_t address;
} htls_symbol_test_entry_t;

int htls_symbol_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    static const htls_symbol_test_entry_t entries[]=
    {
        {"htls_tls_config_set_lock",(uintptr_t)&htls_tls_config_set_lock},
        {"htls_dtls_config_set_lock",(uintptr_t)&htls_dtls_config_set_lock},
        {"htls_quic_config_set_lock",(uintptr_t)&htls_quic_config_set_lock},
        {"htls_session_cache_set_lock",(uintptr_t)&htls_session_cache_set_lock},
        {"htls_certificate_store_set_lock",(uintptr_t)&htls_certificate_store_set_lock},
        {"htls_credentials_set_lock",(uintptr_t)&htls_credentials_set_lock},
        {"htls_bio_set_lock",(uintptr_t)&htls_bio_set_lock},
        {"htls_tls_config_set_server_certificate_types",(uintptr_t)&htls_tls_config_set_server_certificate_types},
        {"htls_tls_config_set_client_certificate_types",(uintptr_t)&htls_tls_config_set_client_certificate_types},
        {"htls_send_fatal_alert",(uintptr_t)&htls_send_fatal_alert},
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(entries)/sizeof(entries[0])); i++)
    {
        const hruntime_symbol_t *symbol=hruntime_symbol_find(entries[i].name);
        bool found=(symbol!=NULL) && (symbol->symbol_addr==entries[i].address);
        printf("htls symbol: %s = %s\r\n",entries[i].name,found?"ok":"missing");
        ok=found && ok;
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return htls_symbol_test(argc,argv);
}
