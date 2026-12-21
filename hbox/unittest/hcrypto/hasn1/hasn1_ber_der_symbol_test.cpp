/*
 * hbox 单元测试
 * 校验hasn1_ber扩展公共API已进入hruntime符号表。
 */
#include <stdint.h>
#include <stdio.h>
#include "hbox.h"

typedef struct
{
    const char *name;
    uintptr_t address;
} hasn1_ber_der_symbol_test_entry_t;

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    static const hasn1_ber_der_symbol_test_entry_t entries[]=
    {
        {"hasn1_ber_status_string",(uintptr_t)&hasn1_ber_status_string},
        {"hasn1_ber_raw_init",(uintptr_t)&hasn1_ber_raw_init},
        {"hasn1_ber_raw_free",(uintptr_t)&hasn1_ber_raw_free},
        {"hasn1_ber_raw_copy",(uintptr_t)&hasn1_ber_raw_copy},
        {"hasn1_ber_tlv_get",(uintptr_t)&hasn1_ber_tlv_get},
        {"hasn1_ber_tlv_validate",(uintptr_t)&hasn1_ber_tlv_validate},
        {"hasn1_ber_tlv_encode",(uintptr_t)&hasn1_ber_tlv_encode},
        {"hasn1_ber_tlv_normalize",(uintptr_t)&hasn1_ber_tlv_normalize},
        {"hasn1_ber_boolean_get",(uintptr_t)&hasn1_ber_boolean_get},
        {"hasn1_ber_boolean_parse",(uintptr_t)&hasn1_ber_boolean_parse},
        {"hasn1_ber_boolean_encode",(uintptr_t)&hasn1_ber_boolean_encode},
        {"hasn1_ber_boolean_reencode",(uintptr_t)&hasn1_ber_boolean_reencode},
        {"hasn1_ber_boolean_normalize",(uintptr_t)&hasn1_ber_boolean_normalize}
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(entries)/sizeof(entries[0])); i++)
    {
        const hruntime_symbol_t *symbol=hruntime_symbol_find(entries[i].name);
        bool found=(symbol!=NULL) && (symbol->symbol_addr==entries[i].address);
        printf("hasn1_ber_der symbol: %s = %s\r\n",entries[i].name,found?"ok":"missing");
        ok=found && ok;
    }
    return ok?0:1;
}
