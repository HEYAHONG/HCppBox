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
