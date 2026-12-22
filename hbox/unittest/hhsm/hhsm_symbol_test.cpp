/*
 * hbox 单元测试
 * 校验HSM公共API已进入hruntime符号表。
 */
#include <stdint.h>
#include <stdio.h>
#include "hbox.h"

typedef struct
{
    const char *name;
    uintptr_t address;
} hhsm_symbol_test_entry_t;

int hhsm_symbol_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    static const hhsm_symbol_test_entry_t entries[]=
    {
        {"hhsm_error_string",(uintptr_t)&hhsm_error_string},
        {"hhsm_secure_zero",(uintptr_t)&hhsm_secure_zero},
        {"hhsm_runtime_config_init",(uintptr_t)&hhsm_runtime_config_init},
        {"hhsm_context_create",(uintptr_t)&hhsm_context_create},
        {"hhsm_context_destroy",(uintptr_t)&hhsm_context_destroy},
        {"hhsm_provider_ops_init",(uintptr_t)&hhsm_provider_ops_init},
        {"hhsm_context_register_provider",(uintptr_t)&hhsm_context_register_provider},
        {"hhsm_context_unregister_provider",(uintptr_t)&hhsm_context_unregister_provider},
        {"hhsm_context_find_provider",(uintptr_t)&hhsm_context_find_provider},
        {"hhsm_context_select_provider",(uintptr_t)&hhsm_context_select_provider},
        {"hhsm_context_get_selected_provider",(uintptr_t)&hhsm_context_get_selected_provider},
        {"hhsm_context_get_provider_count",(uintptr_t)&hhsm_context_get_provider_count},
        {"hhsm_provider_get_name",(uintptr_t)&hhsm_provider_get_name},
        {"hhsm_provider_get_info",(uintptr_t)&hhsm_provider_get_info},
        {"hhsm_provider_get_slot_list",(uintptr_t)&hhsm_provider_get_slot_list},
        {"hhsm_slot_get_info",(uintptr_t)&hhsm_slot_get_info},
        {"hhsm_token_get_info",(uintptr_t)&hhsm_token_get_info},
        {"hhsm_provider_has_mechanism",(uintptr_t)&hhsm_provider_has_mechanism},
        {"hhsm_session_open_params_init",(uintptr_t)&hhsm_session_open_params_init},
        {"hhsm_session_open",(uintptr_t)&hhsm_session_open},
        {"hhsm_session_close",(uintptr_t)&hhsm_session_close},
        {"hhsm_session_get_info",(uintptr_t)&hhsm_session_get_info},
        {"hhsm_session_login",(uintptr_t)&hhsm_session_login},
        {"hhsm_session_logout",(uintptr_t)&hhsm_session_logout},
        {"hhsm_role_permissions",(uintptr_t)&hhsm_role_permissions},
        {"hhsm_session_check_permission",(uintptr_t)&hhsm_session_check_permission},
        {"hhsm_session_has_permission",(uintptr_t)&hhsm_session_has_permission},
        {"hhsm_token_init",(uintptr_t)&hhsm_token_init},
        {"hhsm_token_uninit",(uintptr_t)&hhsm_token_uninit},
        {"hhsm_token_factory_reset",(uintptr_t)&hhsm_token_factory_reset},
        {"hhsm_so_pin_change",(uintptr_t)&hhsm_so_pin_change},
        {"hhsm_user_pin_set",(uintptr_t)&hhsm_user_pin_set},
        {"hhsm_user_pin_change",(uintptr_t)&hhsm_user_pin_change},
        {"hhsm_user_pin_unblock",(uintptr_t)&hhsm_user_pin_unblock},
        {"hhsm_operation_request_init",(uintptr_t)&hhsm_operation_request_init},
        {"hhsm_operation_submit",(uintptr_t)&hhsm_operation_submit},
        {"hhsm_operation_poll",(uintptr_t)&hhsm_operation_poll},
        {"hhsm_operation_cancel",(uintptr_t)&hhsm_operation_cancel},
        {"hhsm_operation_wait",(uintptr_t)&hhsm_operation_wait},
        {"hhsm_operation_release",(uintptr_t)&hhsm_operation_release},
        {"hhsm_soft_config_init",(uintptr_t)&hhsm_soft_config_init},
        {"hhsm_soft_provider_create",(uintptr_t)&hhsm_soft_provider_create},
        {"hhsm_mock_config_init",(uintptr_t)&hhsm_mock_config_init},
        {"hhsm_mock_provider_create",(uintptr_t)&hhsm_mock_provider_create},
        {"hhsm_object_template_init",(uintptr_t)&hhsm_object_template_init},
        {"hhsm_object_update_params_init",(uintptr_t)&hhsm_object_update_params_init},
        {"hhsm_object_copy_params_init",(uintptr_t)&hhsm_object_copy_params_init},
        {"hhsm_object_rotate_params_init",(uintptr_t)&hhsm_object_rotate_params_init},
        {"hhsm_object_find_params_init",(uintptr_t)&hhsm_object_find_params_init},
        {"hhsm_object_operation_request_init",(uintptr_t)&hhsm_object_operation_request_init},
        {"hhsm_object_create",(uintptr_t)&hhsm_object_create},
        {"hhsm_object_import",(uintptr_t)&hhsm_object_import},
        {"hhsm_object_generate",(uintptr_t)&hhsm_object_generate},
        {"hhsm_object_open",(uintptr_t)&hhsm_object_open},
        {"hhsm_object_close",(uintptr_t)&hhsm_object_close},
        {"hhsm_object_get_attributes",(uintptr_t)&hhsm_object_get_attributes},
        {"hhsm_object_update_attributes",(uintptr_t)&hhsm_object_update_attributes},
        {"hhsm_object_find",(uintptr_t)&hhsm_object_find},
        {"hhsm_object_enumerate",(uintptr_t)&hhsm_object_enumerate},
        {"hhsm_object_destroy",(uintptr_t)&hhsm_object_destroy},
        {"hhsm_object_copy",(uintptr_t)&hhsm_object_copy},
        {"hhsm_object_rotate",(uintptr_t)&hhsm_object_rotate},
        {"hhsm_object_export",(uintptr_t)&hhsm_object_export},
        {"hhsm_object_wrap_key",(uintptr_t)&hhsm_object_wrap_key},
        {"hhsm_object_unwrap_key",(uintptr_t)&hhsm_object_unwrap_key},
        {"hhsm_object_check_operation",(uintptr_t)&hhsm_object_check_operation},
        {"hhsm_object_use",(uintptr_t)&hhsm_object_use},
        {"hhsm_atomic_state_open",(uintptr_t)&hhsm_atomic_state_open},
        {"hhsm_atomic_state_get_info",(uintptr_t)&hhsm_atomic_state_get_info},
        {"hhsm_atomic_state_read",(uintptr_t)&hhsm_atomic_state_read},
        {"hhsm_atomic_state_compare_and_swap",(uintptr_t)&hhsm_atomic_state_compare_and_swap},
        {"hhsm_atomic_state_close",(uintptr_t)&hhsm_atomic_state_close},
        {"hhsm_store_ops_init",(uintptr_t)&hhsm_store_ops_init},
        {"hhsm_memory_store_config_init",(uintptr_t)&hhsm_memory_store_config_init},
        {"hhsm_memory_store_create",(uintptr_t)&hhsm_memory_store_create},
        {"hhsm_memory_store_destroy",(uintptr_t)&hhsm_memory_store_destroy},
        {"hhsm_memory_store_load",(uintptr_t)&hhsm_memory_store_load},
        {"hhsm_memory_store_store",(uintptr_t)&hhsm_memory_store_store},
        {"hhsm_memory_store_remove",(uintptr_t)&hhsm_memory_store_remove},
        {"hhsm_backup_params_init",(uintptr_t)&hhsm_backup_params_init},
        {"hhsm_session_backup_export",(uintptr_t)&hhsm_session_backup_export},
        {"hhsm_session_backup_restore",(uintptr_t)&hhsm_session_backup_restore},
        {"hhsm_backup_export",(uintptr_t)&hhsm_backup_export},
        {"hhsm_backup_restore",(uintptr_t)&hhsm_backup_restore},
        {"hhsm_mechanism_params_init",(uintptr_t)&hhsm_mechanism_params_init},
        {"hhsm_provider_get_mechanism_info",(uintptr_t)&hhsm_provider_get_mechanism_info},
        {"hhsm_signature_algorithm_to_mechanism",(uintptr_t)&hhsm_signature_algorithm_to_mechanism},
        {"hhsm_mechanism_to_signature_algorithm",(uintptr_t)&hhsm_mechanism_to_signature_algorithm},
        {"hhsm_mechanism_params_from_signature_algorithm",(uintptr_t)&hhsm_mechanism_params_from_signature_algorithm},
        {"hhsm_object_export_public_key",(uintptr_t)&hhsm_object_export_public_key},
        {"hhsm_mechanism_operation_open",(uintptr_t)&hhsm_mechanism_operation_open},
        {"hhsm_mechanism_operation_update",(uintptr_t)&hhsm_mechanism_operation_update},
        {"hhsm_mechanism_operation_final",(uintptr_t)&hhsm_mechanism_operation_final},
        {"hhsm_mechanism_operation_abort",(uintptr_t)&hhsm_mechanism_operation_abort},
        {"hhsm_hpke_params_init",(uintptr_t)&hhsm_hpke_params_init},
        {"hhsm_hpke_sender_setup",(uintptr_t)&hhsm_hpke_sender_setup},
        {"hhsm_hpke_receiver_setup",(uintptr_t)&hhsm_hpke_receiver_setup},
        {"hhsm_hpke_seal",(uintptr_t)&hhsm_hpke_seal},
        {"hhsm_hpke_open",(uintptr_t)&hhsm_hpke_open},
        {"hhsm_hpke_export",(uintptr_t)&hhsm_hpke_export},
        {"hhsm_hpke_close",(uintptr_t)&hhsm_hpke_close},
        {"hhsm_object_wrap_key_ex",(uintptr_t)&hhsm_object_wrap_key_ex},
        {"hhsm_object_unwrap_key_ex",(uintptr_t)&hhsm_object_unwrap_key_ex},
        {"hhsm_object_derive_key",(uintptr_t)&hhsm_object_derive_key},
        {"hhsm_mechanism_is_stateful",(uintptr_t)&hhsm_mechanism_is_stateful},
        {"hhsm_mechanism_is_post_quantum",(uintptr_t)&hhsm_mechanism_is_post_quantum},
        {"hhsm_object_stateful_sign",(uintptr_t)&hhsm_object_stateful_sign},
        {"hhsm_object_stateful_signature_info",(uintptr_t)&hhsm_object_stateful_signature_info},
        {"hx509_hsm_key_binding_init",(uintptr_t)&hx509_hsm_key_binding_init},
        {"hx509_hsm_key_binding_valid",(uintptr_t)&hx509_hsm_key_binding_valid},
        {"hx509_private_key_bind_hsm",(uintptr_t)&hx509_private_key_bind_hsm},
        {"hx509_private_key_is_hsm",(uintptr_t)&hx509_private_key_is_hsm},
        {"hx509_hsm_tbs_sign",(uintptr_t)&hx509_hsm_tbs_sign},
        {"hx509_hsm_tbs_sign_pss_ex",(uintptr_t)&hx509_hsm_tbs_sign_pss_ex},
        {"hx509_hsm_tbs_sign_stateful",(uintptr_t)&hx509_hsm_tbs_sign_stateful},
        {"hx509_hsm_stateful_sign",(uintptr_t)&hx509_hsm_stateful_sign},
        {"hx509_hsm_key_use",(uintptr_t)&hx509_hsm_key_use},
        {"hx509_hsm_key_encrypt",(uintptr_t)&hx509_hsm_key_encrypt},
        {"hx509_hsm_key_decrypt",(uintptr_t)&hx509_hsm_key_decrypt},
        {"hx509_hsm_key_agree",(uintptr_t)&hx509_hsm_key_agree},
        {"hx509_hsm_key_verify",(uintptr_t)&hx509_hsm_key_verify},
        {"hx509_hsm_import_private_key_material",(uintptr_t)&hx509_hsm_import_private_key_material},
        {"hx509_hsm_import_private_key_struct",(uintptr_t)&hx509_hsm_import_private_key_struct},
        {"hx509_hsm_import_private_key_der",(uintptr_t)&hx509_hsm_import_private_key_der},
        {"hx509_hsm_import_private_key_pem",(uintptr_t)&hx509_hsm_import_private_key_pem},
        {"hx509_hsm_import_private_key_pkcs12",(uintptr_t)&hx509_hsm_import_private_key_pkcs12},
        {"hx509_hsm_import_public_key_spki",(uintptr_t)&hx509_hsm_import_public_key_spki},
        {"hx509_hsm_import_certificate",(uintptr_t)&hx509_hsm_import_certificate},
        {"hx509_hsm_export_public_key_spki",(uintptr_t)&hx509_hsm_export_public_key_spki},
        {"hx509_hsm_export_public_key_pem",(uintptr_t)&hx509_hsm_export_public_key_pem},
        {"hx509_hsm_export_certificate_pem",(uintptr_t)&hx509_hsm_export_certificate_pem},
        {"hx509_hsm_export_private_key_wrapped",(uintptr_t)&hx509_hsm_export_private_key_wrapped},
        {"hx509_hsm_unwrap_private_key",(uintptr_t)&hx509_hsm_unwrap_private_key},
        {"hx509_hsm_export_private_key_plaintext",(uintptr_t)&hx509_hsm_export_private_key_plaintext},
        {"hx509_certificate_request_verify",(uintptr_t)&hx509_certificate_request_verify},
#if HHSM_PKCS11_ENABLE
        {"hhsm_pkcs11_config_init",(uintptr_t)&hhsm_pkcs11_config_init},
        {"hhsm_pkcs11_extension_init",(uintptr_t)&hhsm_pkcs11_extension_init},
        {"hhsm_pkcs11_mechanism_map_init",(uintptr_t)&hhsm_pkcs11_mechanism_map_init},
        {"hhsm_pkcs11_provider_create",(uintptr_t)&hhsm_pkcs11_provider_create},
        {"hhsm_pkcs11_error_from_ckr",(uintptr_t)&hhsm_pkcs11_error_from_ckr},
        {"hhsm_provider_vendor_call",(uintptr_t)&hhsm_provider_vendor_call},
#endif
    };
    bool ok=true;
    for(size_t i=0;i<(sizeof(entries)/sizeof(entries[0]));i++)
    {
        const hruntime_symbol_t *symbol=hruntime_symbol_find(entries[i].name);
        bool found=(symbol!=NULL) && (symbol->symbol_addr==entries[i].address);
        printf("hhsm symbol: %s = %s\r\n",entries[i].name,found?"ok":"missing");
        ok=found && ok;
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hhsm_symbol_test(argc,argv);
}
