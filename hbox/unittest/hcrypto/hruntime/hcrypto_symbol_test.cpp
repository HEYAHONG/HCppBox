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
        {"hmlkem512_keypair",(uintptr_t)&hmlkem512_keypair},
        {"hmlkem512_keypair_derand",(uintptr_t)&hmlkem512_keypair_derand},
        {"hmlkem512_check_encapsulation_key",(uintptr_t)&hmlkem512_check_encapsulation_key},
        {"hmlkem512_encaps",(uintptr_t)&hmlkem512_encaps},
        {"hmlkem512_encaps_derand",(uintptr_t)&hmlkem512_encaps_derand},
        {"hmlkem512_decaps",(uintptr_t)&hmlkem512_decaps},
        {"hmlkem768_keypair",(uintptr_t)&hmlkem768_keypair},
        {"hmlkem768_keypair_derand",(uintptr_t)&hmlkem768_keypair_derand},
        {"hmlkem768_check_encapsulation_key",(uintptr_t)&hmlkem768_check_encapsulation_key},
        {"hmlkem768_encaps",(uintptr_t)&hmlkem768_encaps},
        {"hmlkem768_encaps_derand",(uintptr_t)&hmlkem768_encaps_derand},
        {"hmlkem768_decaps",(uintptr_t)&hmlkem768_decaps},
        {"hmlkem1024_keypair",(uintptr_t)&hmlkem1024_keypair},
        {"hmlkem1024_keypair_derand",(uintptr_t)&hmlkem1024_keypair_derand},
        {"hmlkem1024_check_encapsulation_key",(uintptr_t)&hmlkem1024_check_encapsulation_key},
        {"hmlkem1024_encaps",(uintptr_t)&hmlkem1024_encaps},
        {"hmlkem1024_encaps_derand",(uintptr_t)&hmlkem1024_encaps_derand},
        {"hmlkem1024_decaps",(uintptr_t)&hmlkem1024_decaps},
        {"hmldsa44_keypair",(uintptr_t)&hmldsa44_keypair},
        {"hmldsa44_keypair_derand",(uintptr_t)&hmldsa44_keypair_derand},
        {"hmldsa44_sign",(uintptr_t)&hmldsa44_sign},
        {"hmldsa44_sign_derand",(uintptr_t)&hmldsa44_sign_derand},
        {"hmldsa44_sign_ctx",(uintptr_t)&hmldsa44_sign_ctx},
        {"hmldsa44_sign_ctx_derand",(uintptr_t)&hmldsa44_sign_ctx_derand},
        {"hmldsa44_verify",(uintptr_t)&hmldsa44_verify},
        {"hmldsa44_verify_ctx",(uintptr_t)&hmldsa44_verify_ctx},
        {"hmldsa65_keypair",(uintptr_t)&hmldsa65_keypair},
        {"hmldsa65_keypair_derand",(uintptr_t)&hmldsa65_keypair_derand},
        {"hmldsa65_sign",(uintptr_t)&hmldsa65_sign},
        {"hmldsa65_sign_derand",(uintptr_t)&hmldsa65_sign_derand},
        {"hmldsa65_sign_ctx",(uintptr_t)&hmldsa65_sign_ctx},
        {"hmldsa65_sign_ctx_derand",(uintptr_t)&hmldsa65_sign_ctx_derand},
        {"hmldsa65_verify",(uintptr_t)&hmldsa65_verify},
        {"hmldsa65_verify_ctx",(uintptr_t)&hmldsa65_verify_ctx},
        {"hmldsa87_keypair",(uintptr_t)&hmldsa87_keypair},
        {"hmldsa87_keypair_derand",(uintptr_t)&hmldsa87_keypair_derand},
        {"hmldsa87_sign",(uintptr_t)&hmldsa87_sign},
        {"hmldsa87_sign_derand",(uintptr_t)&hmldsa87_sign_derand},
        {"hmldsa87_sign_ctx",(uintptr_t)&hmldsa87_sign_ctx},
        {"hmldsa87_sign_ctx_derand",(uintptr_t)&hmldsa87_sign_ctx_derand},
        {"hmldsa87_verify",(uintptr_t)&hmldsa87_verify},
        {"hmldsa87_verify_ctx",(uintptr_t)&hmldsa87_verify_ctx},
        {"hslhdsa_sha2_128s_keypair",(uintptr_t)&hslhdsa_sha2_128s_keypair},
        {"hslhdsa_sha2_128s_keypair_derand",(uintptr_t)&hslhdsa_sha2_128s_keypair_derand},
        {"hslhdsa_sha2_128s_sign",(uintptr_t)&hslhdsa_sha2_128s_sign},
        {"hslhdsa_sha2_128s_sign_derand",(uintptr_t)&hslhdsa_sha2_128s_sign_derand},
        {"hslhdsa_sha2_128s_verify",(uintptr_t)&hslhdsa_sha2_128s_verify},
        {"hslhdsa_sha2_128f_keypair",(uintptr_t)&hslhdsa_sha2_128f_keypair},
        {"hslhdsa_sha2_128f_keypair_derand",(uintptr_t)&hslhdsa_sha2_128f_keypair_derand},
        {"hslhdsa_sha2_128f_sign",(uintptr_t)&hslhdsa_sha2_128f_sign},
        {"hslhdsa_sha2_128f_sign_derand",(uintptr_t)&hslhdsa_sha2_128f_sign_derand},
        {"hslhdsa_sha2_128f_verify",(uintptr_t)&hslhdsa_sha2_128f_verify},
        {"hslhdsa_sha2_192s_keypair",(uintptr_t)&hslhdsa_sha2_192s_keypair},
        {"hslhdsa_sha2_192s_keypair_derand",(uintptr_t)&hslhdsa_sha2_192s_keypair_derand},
        {"hslhdsa_sha2_192s_sign",(uintptr_t)&hslhdsa_sha2_192s_sign},
        {"hslhdsa_sha2_192s_sign_derand",(uintptr_t)&hslhdsa_sha2_192s_sign_derand},
        {"hslhdsa_sha2_192s_verify",(uintptr_t)&hslhdsa_sha2_192s_verify},
        {"hslhdsa_sha2_192f_keypair",(uintptr_t)&hslhdsa_sha2_192f_keypair},
        {"hslhdsa_sha2_192f_keypair_derand",(uintptr_t)&hslhdsa_sha2_192f_keypair_derand},
        {"hslhdsa_sha2_192f_sign",(uintptr_t)&hslhdsa_sha2_192f_sign},
        {"hslhdsa_sha2_192f_sign_derand",(uintptr_t)&hslhdsa_sha2_192f_sign_derand},
        {"hslhdsa_sha2_192f_verify",(uintptr_t)&hslhdsa_sha2_192f_verify},
        {"hslhdsa_sha2_256s_keypair",(uintptr_t)&hslhdsa_sha2_256s_keypair},
        {"hslhdsa_sha2_256s_keypair_derand",(uintptr_t)&hslhdsa_sha2_256s_keypair_derand},
        {"hslhdsa_sha2_256s_sign",(uintptr_t)&hslhdsa_sha2_256s_sign},
        {"hslhdsa_sha2_256s_sign_derand",(uintptr_t)&hslhdsa_sha2_256s_sign_derand},
        {"hslhdsa_sha2_256s_verify",(uintptr_t)&hslhdsa_sha2_256s_verify},
        {"hslhdsa_sha2_256f_keypair",(uintptr_t)&hslhdsa_sha2_256f_keypair},
        {"hslhdsa_sha2_256f_keypair_derand",(uintptr_t)&hslhdsa_sha2_256f_keypair_derand},
        {"hslhdsa_sha2_256f_sign",(uintptr_t)&hslhdsa_sha2_256f_sign},
        {"hslhdsa_sha2_256f_sign_derand",(uintptr_t)&hslhdsa_sha2_256f_sign_derand},
        {"hslhdsa_sha2_256f_verify",(uintptr_t)&hslhdsa_sha2_256f_verify},
        {"hslhdsa_shake_128s_keypair",(uintptr_t)&hslhdsa_shake_128s_keypair},
        {"hslhdsa_shake_128s_keypair_derand",(uintptr_t)&hslhdsa_shake_128s_keypair_derand},
        {"hslhdsa_shake_128s_sign",(uintptr_t)&hslhdsa_shake_128s_sign},
        {"hslhdsa_shake_128s_sign_derand",(uintptr_t)&hslhdsa_shake_128s_sign_derand},
        {"hslhdsa_shake_128s_verify",(uintptr_t)&hslhdsa_shake_128s_verify},
        {"hslhdsa_shake_128f_keypair",(uintptr_t)&hslhdsa_shake_128f_keypair},
        {"hslhdsa_shake_128f_keypair_derand",(uintptr_t)&hslhdsa_shake_128f_keypair_derand},
        {"hslhdsa_shake_128f_sign",(uintptr_t)&hslhdsa_shake_128f_sign},
        {"hslhdsa_shake_128f_sign_derand",(uintptr_t)&hslhdsa_shake_128f_sign_derand},
        {"hslhdsa_shake_128f_verify",(uintptr_t)&hslhdsa_shake_128f_verify},
        {"hslhdsa_shake_192s_keypair",(uintptr_t)&hslhdsa_shake_192s_keypair},
        {"hslhdsa_shake_192s_keypair_derand",(uintptr_t)&hslhdsa_shake_192s_keypair_derand},
        {"hslhdsa_shake_192s_sign",(uintptr_t)&hslhdsa_shake_192s_sign},
        {"hslhdsa_shake_192s_sign_derand",(uintptr_t)&hslhdsa_shake_192s_sign_derand},
        {"hslhdsa_shake_192s_verify",(uintptr_t)&hslhdsa_shake_192s_verify},
        {"hslhdsa_shake_192f_keypair",(uintptr_t)&hslhdsa_shake_192f_keypair},
        {"hslhdsa_shake_192f_keypair_derand",(uintptr_t)&hslhdsa_shake_192f_keypair_derand},
        {"hslhdsa_shake_192f_sign",(uintptr_t)&hslhdsa_shake_192f_sign},
        {"hslhdsa_shake_192f_sign_derand",(uintptr_t)&hslhdsa_shake_192f_sign_derand},
        {"hslhdsa_shake_192f_verify",(uintptr_t)&hslhdsa_shake_192f_verify},
        {"hslhdsa_shake_256s_keypair",(uintptr_t)&hslhdsa_shake_256s_keypair},
        {"hslhdsa_shake_256s_keypair_derand",(uintptr_t)&hslhdsa_shake_256s_keypair_derand},
        {"hslhdsa_shake_256s_sign",(uintptr_t)&hslhdsa_shake_256s_sign},
        {"hslhdsa_shake_256s_sign_derand",(uintptr_t)&hslhdsa_shake_256s_sign_derand},
        {"hslhdsa_shake_256s_verify",(uintptr_t)&hslhdsa_shake_256s_verify},
        {"hslhdsa_shake_256f_keypair",(uintptr_t)&hslhdsa_shake_256f_keypair},
        {"hslhdsa_shake_256f_keypair_derand",(uintptr_t)&hslhdsa_shake_256f_keypair_derand},
        {"hslhdsa_shake_256f_sign",(uintptr_t)&hslhdsa_shake_256f_sign},
        {"hslhdsa_shake_256f_sign_derand",(uintptr_t)&hslhdsa_shake_256f_sign_derand},
        {"hslhdsa_shake_256f_verify",(uintptr_t)&hslhdsa_shake_256f_verify},
        {"hlms_params_init",(uintptr_t)&hlms_params_init},
        {"hlms_public_key_size",(uintptr_t)&hlms_public_key_size},
        {"hlms_private_key_size",(uintptr_t)&hlms_private_key_size},
        {"hlms_signature_size",(uintptr_t)&hlms_signature_size},
        {"hlms_keypair",(uintptr_t)&hlms_keypair},
        {"hlms_keypair_derand",(uintptr_t)&hlms_keypair_derand},
        {"hlms_sign",(uintptr_t)&hlms_sign},
        {"hlms_sign_derand",(uintptr_t)&hlms_sign_derand},
        {"hlms_verify",(uintptr_t)&hlms_verify},
        {"hhss_params_init",(uintptr_t)&hhss_params_init},
        {"hhss_public_key_size",(uintptr_t)&hhss_public_key_size},
        {"hhss_private_key_size",(uintptr_t)&hhss_private_key_size},
        {"hhss_signature_size",(uintptr_t)&hhss_signature_size},
        {"hhss_keypair",(uintptr_t)&hhss_keypair},
        {"hhss_sign",(uintptr_t)&hhss_sign},
        {"hhss_verify",(uintptr_t)&hhss_verify},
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
