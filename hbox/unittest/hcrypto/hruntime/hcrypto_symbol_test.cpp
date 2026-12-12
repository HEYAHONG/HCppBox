/*
 * hbox 单元测试
 * 校验hcrypto新增公共API已进入hruntime符号表。
 */
#include <stdint.h>
#include <stdio.h>
#include "hbox.h"

typedef struct
{
    const char *name;
    uintptr_t address;
} hcrypto_symbol_test_entry_t;

int hcrypto_symbol_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    static const hcrypto_symbol_test_entry_t entries[]=
    {
        {"hpkcs8_decrypt",(uintptr_t)&hpkcs8_decrypt},
        {"hpkcs12_parse",(uintptr_t)&hpkcs12_parse},
        {"hpkcs12_parse_ex",(uintptr_t)&hpkcs12_parse_ex},
        {"hpkcs12_result_free",(uintptr_t)&hpkcs12_result_free},
        {"hasn1_file_pem_private_key_read_ex",(uintptr_t)&hasn1_file_pem_private_key_read_ex},
        {"hccm_set_key",(uintptr_t)&hccm_set_key},
        {"hccm_encrypt",(uintptr_t)&hccm_encrypt},
        {"hccm_decrypt",(uintptr_t)&hccm_decrypt},
        {"hdes_set_key",(uintptr_t)&hdes_set_key},
        {"hdes_encrypt_block",(uintptr_t)&hdes_encrypt_block},
        {"hdes_decrypt_block",(uintptr_t)&hdes_decrypt_block},
        {"hasn1_x509_name_constraints_check",(uintptr_t)&hasn1_x509_name_constraints_check},
        {"hasn1_x509_name_constraints_check_ex",(uintptr_t)&hasn1_x509_name_constraints_check_ex},
        {"hx509_certificate_name_constraints_check",(uintptr_t)&hx509_certificate_name_constraints_check},
        {"hx509_certificate_check_crl",(uintptr_t)&hx509_certificate_check_crl},
        {"hx509_certificate_check_crl_at",(uintptr_t)&hx509_certificate_check_crl_at},
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(entries)/sizeof(entries[0])); i++)
    {
        const hruntime_symbol_t *symbol=hruntime_symbol_find(entries[i].name);
        bool found=(symbol!=NULL) && (symbol->symbol_addr==entries[i].address);
        printf("hcrypto symbol: %s = %s\r\n",entries[i].name,found?"ok":"missing");
        ok=found && ok;
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcrypto_symbol_test(argc,argv);
}
