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
        {"htls_credentials_set_hsm_binding",(uintptr_t)&htls_credentials_set_hsm_binding},
        {"htls_tls_config_set_hsm_key_binding",(uintptr_t)&htls_tls_config_set_hsm_key_binding},
        {"htls_tls_config_set_hsm_stateful_signature",(uintptr_t)&htls_tls_config_set_hsm_stateful_signature},
        {"htls_server_certificate_set_hsm_binding",(uintptr_t)&htls_server_certificate_set_hsm_binding},
        {"htls_get_hsm_error",(uintptr_t)&htls_get_hsm_error},
        {"htls_dtls_config_set_hsm_binding",(uintptr_t)&htls_dtls_config_set_hsm_binding},
        {"htls_dtls_get_hsm_error",(uintptr_t)&htls_dtls_get_hsm_error},
        {"htls_quic_config_set_hsm_binding",(uintptr_t)&htls_quic_config_set_hsm_binding},
        {"htls_quic_get_hsm_error",(uintptr_t)&htls_quic_get_hsm_error},
        {"htls_bio_set_lock",(uintptr_t)&htls_bio_set_lock},
        {"htls_tls_config_set_server_certificate_types",(uintptr_t)&htls_tls_config_set_server_certificate_types},
        {"htls_tls_config_set_client_certificate_types",(uintptr_t)&htls_tls_config_set_client_certificate_types},
        {"htls_send_fatal_alert",(uintptr_t)&htls_send_fatal_alert},
        {"htls_persist_config_init",(uintptr_t)&htls_persist_config_init},
        {"htls_persist_free",(uintptr_t)&htls_persist_free},
        {"htls_session_cache_set_persistence",(uintptr_t)&htls_session_cache_set_persistence},
        {"htls_session_cache_load_persistent",(uintptr_t)&htls_session_cache_load_persistent},
        {"htls_session_cache_save_persistent",(uintptr_t)&htls_session_cache_save_persistent},
        {"htls_session_cache_persistence_failed",(uintptr_t)&htls_session_cache_persistence_failed},
        {"htls_session_cache_export",(uintptr_t)&htls_session_cache_export},
        {"htls_session_cache_import",(uintptr_t)&htls_session_cache_import},
        {"htls_replay_cache_export",(uintptr_t)&htls_replay_cache_export},
        {"htls_replay_cache_import",(uintptr_t)&htls_replay_cache_import},
        {"htls_replay_cache_save_persistent",(uintptr_t)&htls_replay_cache_save_persistent},
        {"htls_replay_cache_load_persistent",(uintptr_t)&htls_replay_cache_load_persistent},
        {"htls_tls_config_set_session_ticket_key_ring",(uintptr_t)&htls_tls_config_set_session_ticket_key_ring},
        {"htls_tls_config_set_early_data_replay_persistence",(uintptr_t)&htls_tls_config_set_early_data_replay_persistence},
        {"htls_ticket_key_ring_create",(uintptr_t)&htls_ticket_key_ring_create},
        {"htls_ticket_key_ring_free",(uintptr_t)&htls_ticket_key_ring_free},
        {"htls_ticket_key_ring_set_lock",(uintptr_t)&htls_ticket_key_ring_set_lock},
        {"htls_ticket_key_ring_set_persistence",(uintptr_t)&htls_ticket_key_ring_set_persistence},
        {"htls_ticket_key_ring_set_keys",(uintptr_t)&htls_ticket_key_ring_set_keys},
        {"htls_ticket_key_ring_rotate",(uintptr_t)&htls_ticket_key_ring_rotate},
        {"htls_ticket_key_ring_count",(uintptr_t)&htls_ticket_key_ring_count},
        {"htls_ticket_key_ring_load_persistent",(uintptr_t)&htls_ticket_key_ring_load_persistent},
        {"htls_ticket_key_ring_save_persistent",(uintptr_t)&htls_ticket_key_ring_save_persistent},
        {"htls_ticket_key_ring_export",(uintptr_t)&htls_ticket_key_ring_export},
        {"htls_ticket_key_ring_import",(uintptr_t)&htls_ticket_key_ring_import},
#if HTLS_ENABLE_OPS_HOOKS
        {"htls_ops_hooks_init",(uintptr_t)&htls_ops_hooks_init},
        {"htls_ops_hooks_valid",(uintptr_t)&htls_ops_hooks_valid},
        {"htls_tls_config_set_ops_hooks",(uintptr_t)&htls_tls_config_set_ops_hooks},
        {"htls_dtls_config_set_ops_hooks",(uintptr_t)&htls_dtls_config_set_ops_hooks},
        {"htls_quic_config_set_ops_hooks",(uintptr_t)&htls_quic_config_set_ops_hooks},
#endif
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
