/*
 * hbox 单元测试
 * 校验hpkcs7公共API已进入hruntime符号表。
 */
#include <stdint.h>
#include <stdio.h>
#include "hbox.h"

typedef struct
{
    const char *name;
    uintptr_t address;
} hpkcs7_symbol_test_entry_t;

int hpkcs7_symbol_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    static const hpkcs7_symbol_test_entry_t entries[]=
    {
        {"hpkcs7_algorithm_identifier_encode",(uintptr_t)&hpkcs7_algorithm_identifier_encode},
        {"hpkcs7_algorithm_identifier_free",(uintptr_t)&hpkcs7_algorithm_identifier_free},
        {"hpkcs7_algorithm_identifier_init",(uintptr_t)&hpkcs7_algorithm_identifier_init},
        {"hpkcs7_algorithm_identifier_parse",(uintptr_t)&hpkcs7_algorithm_identifier_parse},
        {"hpkcs7_algorithm_identifier_set",(uintptr_t)&hpkcs7_algorithm_identifier_set},
        {"hpkcs7_algorithm_identifier_set_free",(uintptr_t)&hpkcs7_algorithm_identifier_set_free},
        {"hpkcs7_algorithm_identifier_set_init",(uintptr_t)&hpkcs7_algorithm_identifier_set_init},
        {"hpkcs7_asn1_validate",(uintptr_t)&hpkcs7_asn1_validate},
        {"hpkcs7_attribute_encode",(uintptr_t)&hpkcs7_attribute_encode},
        {"hpkcs7_attribute_free",(uintptr_t)&hpkcs7_attribute_free},
        {"hpkcs7_attribute_init",(uintptr_t)&hpkcs7_attribute_init},
        {"hpkcs7_attribute_parse",(uintptr_t)&hpkcs7_attribute_parse},
        {"hpkcs7_attributes_encode",(uintptr_t)&hpkcs7_attributes_encode},
        {"hpkcs7_attributes_free",(uintptr_t)&hpkcs7_attributes_free},
        {"hpkcs7_attributes_get",(uintptr_t)&hpkcs7_attributes_get},
        {"hpkcs7_attributes_init",(uintptr_t)&hpkcs7_attributes_init},
        {"hpkcs7_attributes_parse",(uintptr_t)&hpkcs7_attributes_parse},
        {"hpkcs7_auth_enveloped_data_encode",(uintptr_t)&hpkcs7_auth_enveloped_data_encode},
        {"hpkcs7_auth_enveloped_data_encode_pem",(uintptr_t)&hpkcs7_auth_enveloped_data_encode_pem},
        {"hpkcs7_auth_enveloped_data_free",(uintptr_t)&hpkcs7_auth_enveloped_data_free},
        {"hpkcs7_auth_enveloped_data_init",(uintptr_t)&hpkcs7_auth_enveloped_data_init},
        {"hpkcs7_auth_enveloped_data_parse",(uintptr_t)&hpkcs7_auth_enveloped_data_parse},
        {"hpkcs7_auth_enveloped_data_parse_pem",(uintptr_t)&hpkcs7_auth_enveloped_data_parse_pem},
        {"hpkcs7_ber_validate",(uintptr_t)&hpkcs7_ber_validate},
        {"hpkcs7_certificate_choice_encode",(uintptr_t)&hpkcs7_certificate_choice_encode},
        {"hpkcs7_certificate_choice_free",(uintptr_t)&hpkcs7_certificate_choice_free},
        {"hpkcs7_certificate_choice_parse",(uintptr_t)&hpkcs7_certificate_choice_parse},
        {"hpkcs7_certificate_set_encode",(uintptr_t)&hpkcs7_certificate_set_encode},
        {"hpkcs7_certificate_set_free",(uintptr_t)&hpkcs7_certificate_set_free},
        {"hpkcs7_certificate_set_init",(uintptr_t)&hpkcs7_certificate_set_init},
        {"hpkcs7_certificate_set_parse",(uintptr_t)&hpkcs7_certificate_set_parse},
        {"hpkcs7_content_info_encode",(uintptr_t)&hpkcs7_content_info_encode},
        {"hpkcs7_content_info_free",(uintptr_t)&hpkcs7_content_info_free},
        {"hpkcs7_content_info_init",(uintptr_t)&hpkcs7_content_info_init},
        {"hpkcs7_content_info_parse",(uintptr_t)&hpkcs7_content_info_parse},
        {"hpkcs7_content_info_parse_pem",(uintptr_t)&hpkcs7_content_info_parse_pem},
        {"hpkcs7_content_info_set_data",(uintptr_t)&hpkcs7_content_info_set_data},
        {"hpkcs7_content_type_from_oid",(uintptr_t)&hpkcs7_content_type_from_oid},
        {"hpkcs7_content_type_oid",(uintptr_t)&hpkcs7_content_type_oid},
        {"hpkcs7_der_validate",(uintptr_t)&hpkcs7_der_validate},
        {"hpkcs7_encapsulated_content_info_free",(uintptr_t)&hpkcs7_encapsulated_content_info_free},
        {"hpkcs7_encapsulated_content_info_init",(uintptr_t)&hpkcs7_encapsulated_content_info_init},
        {"hpkcs7_encrypted_content_info_encode",(uintptr_t)&hpkcs7_encrypted_content_info_encode},
        {"hpkcs7_encrypted_content_info_free",(uintptr_t)&hpkcs7_encrypted_content_info_free},
        {"hpkcs7_encrypted_content_info_init",(uintptr_t)&hpkcs7_encrypted_content_info_init},
        {"hpkcs7_encrypted_content_info_parse",(uintptr_t)&hpkcs7_encrypted_content_info_parse},
        {"hpkcs7_encrypted_data_decrypt",(uintptr_t)&hpkcs7_encrypted_data_decrypt},
        {"hpkcs7_encrypted_data_decrypt_pem",(uintptr_t)&hpkcs7_encrypted_data_decrypt_pem},
        {"hpkcs7_encrypted_data_encode",(uintptr_t)&hpkcs7_encrypted_data_encode},
        {"hpkcs7_encrypted_data_encode_pem",(uintptr_t)&hpkcs7_encrypted_data_encode_pem},
        {"hpkcs7_encrypted_data_encrypt",(uintptr_t)&hpkcs7_encrypted_data_encrypt},
        {"hpkcs7_encrypted_data_free",(uintptr_t)&hpkcs7_encrypted_data_free},
        {"hpkcs7_encrypted_data_init",(uintptr_t)&hpkcs7_encrypted_data_init},
        {"hpkcs7_encrypted_data_parse",(uintptr_t)&hpkcs7_encrypted_data_parse},
        {"hpkcs7_encrypted_data_parse_pem",(uintptr_t)&hpkcs7_encrypted_data_parse_pem},
        {"hpkcs7_enveloped_data_decrypt",(uintptr_t)&hpkcs7_enveloped_data_decrypt},
        {"hpkcs7_enveloped_data_decrypt_pem",(uintptr_t)&hpkcs7_enveloped_data_decrypt_pem},
        {"hpkcs7_enveloped_data_encode",(uintptr_t)&hpkcs7_enveloped_data_encode},
        {"hpkcs7_enveloped_data_encode_pem",(uintptr_t)&hpkcs7_enveloped_data_encode_pem},
        {"hpkcs7_enveloped_data_encrypt",(uintptr_t)&hpkcs7_enveloped_data_encrypt},
        {"hpkcs7_enveloped_data_free",(uintptr_t)&hpkcs7_enveloped_data_free},
        {"hpkcs7_enveloped_data_init",(uintptr_t)&hpkcs7_enveloped_data_init},
        {"hpkcs7_enveloped_data_parse",(uintptr_t)&hpkcs7_enveloped_data_parse},
        {"hpkcs7_enveloped_data_parse_pem",(uintptr_t)&hpkcs7_enveloped_data_parse_pem},
        {"hpkcs7_kek_identifier_free",(uintptr_t)&hpkcs7_kek_identifier_free},
        {"hpkcs7_kek_identifier_init",(uintptr_t)&hpkcs7_kek_identifier_init},
        {"hpkcs7_kem_recipient_info_encode",(uintptr_t)&hpkcs7_kem_recipient_info_encode},
        {"hpkcs7_kem_recipient_info_free",(uintptr_t)&hpkcs7_kem_recipient_info_free},
        {"hpkcs7_kem_recipient_info_init",(uintptr_t)&hpkcs7_kem_recipient_info_init},
        {"hpkcs7_kem_recipient_info_parse",(uintptr_t)&hpkcs7_kem_recipient_info_parse},
        {"hpkcs7_limits_init",(uintptr_t)&hpkcs7_limits_init},
        {"hpkcs7_oid_copy",(uintptr_t)&hpkcs7_oid_copy},
        {"hpkcs7_oid_decode",(uintptr_t)&hpkcs7_oid_decode},
        {"hpkcs7_oid_encode",(uintptr_t)&hpkcs7_oid_encode},
        {"hpkcs7_oid_equal",(uintptr_t)&hpkcs7_oid_equal},
        {"hpkcs7_oid_free",(uintptr_t)&hpkcs7_oid_free},
        {"hpkcs7_oid_init",(uintptr_t)&hpkcs7_oid_init},
        {"hpkcs7_originator_identifier_encode",(uintptr_t)&hpkcs7_originator_identifier_encode},
        {"hpkcs7_originator_identifier_free",(uintptr_t)&hpkcs7_originator_identifier_free},
        {"hpkcs7_originator_identifier_init",(uintptr_t)&hpkcs7_originator_identifier_init},
        {"hpkcs7_originator_identifier_parse",(uintptr_t)&hpkcs7_originator_identifier_parse},
        {"hpkcs7_originator_info_free",(uintptr_t)&hpkcs7_originator_info_free},
        {"hpkcs7_originator_info_init",(uintptr_t)&hpkcs7_originator_info_init},
        {"hpkcs7_pem_decode",(uintptr_t)&hpkcs7_pem_decode},
        {"hpkcs7_pem_encode",(uintptr_t)&hpkcs7_pem_encode},
        {"hpkcs7_recipient_identifier_encode",(uintptr_t)&hpkcs7_recipient_identifier_encode},
        {"hpkcs7_recipient_identifier_encode_ex",(uintptr_t)&hpkcs7_recipient_identifier_encode_ex},
        {"hpkcs7_recipient_identifier_free",(uintptr_t)&hpkcs7_recipient_identifier_free},
        {"hpkcs7_recipient_identifier_init",(uintptr_t)&hpkcs7_recipient_identifier_init},
        {"hpkcs7_recipient_identifier_parse",(uintptr_t)&hpkcs7_recipient_identifier_parse},
        {"hpkcs7_recipient_identifier_parse_ex",(uintptr_t)&hpkcs7_recipient_identifier_parse_ex},
        {"hpkcs7_recipient_info_encode",(uintptr_t)&hpkcs7_recipient_info_encode},
        {"hpkcs7_recipient_info_free",(uintptr_t)&hpkcs7_recipient_info_free},
        {"hpkcs7_recipient_info_init",(uintptr_t)&hpkcs7_recipient_info_init},
        {"hpkcs7_recipient_info_parse",(uintptr_t)&hpkcs7_recipient_info_parse},
        {"hpkcs7_recipient_info_set_encode",(uintptr_t)&hpkcs7_recipient_info_set_encode},
        {"hpkcs7_recipient_info_set_free",(uintptr_t)&hpkcs7_recipient_info_set_free},
        {"hpkcs7_recipient_info_set_init",(uintptr_t)&hpkcs7_recipient_info_set_init},
        {"hpkcs7_recipient_info_set_parse",(uintptr_t)&hpkcs7_recipient_info_set_parse},
        {"hpkcs7_revocation_choice_encode",(uintptr_t)&hpkcs7_revocation_choice_encode},
        {"hpkcs7_revocation_choice_free",(uintptr_t)&hpkcs7_revocation_choice_free},
        {"hpkcs7_revocation_choice_parse",(uintptr_t)&hpkcs7_revocation_choice_parse},
        {"hpkcs7_revocation_set_encode",(uintptr_t)&hpkcs7_revocation_set_encode},
        {"hpkcs7_revocation_set_free",(uintptr_t)&hpkcs7_revocation_set_free},
        {"hpkcs7_revocation_set_init",(uintptr_t)&hpkcs7_revocation_set_init},
        {"hpkcs7_revocation_set_parse",(uintptr_t)&hpkcs7_revocation_set_parse},
        {"hpkcs7_signed_data_encode",(uintptr_t)&hpkcs7_signed_data_encode},
        {"hpkcs7_signed_data_free",(uintptr_t)&hpkcs7_signed_data_free},
        {"hpkcs7_signed_data_init",(uintptr_t)&hpkcs7_signed_data_init},
        {"hpkcs7_signed_data_parse",(uintptr_t)&hpkcs7_signed_data_parse},
        {"hpkcs7_signed_data_parse_pem",(uintptr_t)&hpkcs7_signed_data_parse_pem},
        {"hpkcs7_signed_data_sign",(uintptr_t)&hpkcs7_signed_data_sign},
        {"hpkcs7_signed_data_verify",(uintptr_t)&hpkcs7_signed_data_verify},
        {"hpkcs7_signer_identifier_encode",(uintptr_t)&hpkcs7_signer_identifier_encode},
        {"hpkcs7_signer_identifier_free",(uintptr_t)&hpkcs7_signer_identifier_free},
        {"hpkcs7_signer_identifier_init",(uintptr_t)&hpkcs7_signer_identifier_init},
        {"hpkcs7_signer_identifier_parse",(uintptr_t)&hpkcs7_signer_identifier_parse},
        {"hpkcs7_signer_info_free",(uintptr_t)&hpkcs7_signer_info_free},
        {"hpkcs7_signer_info_init",(uintptr_t)&hpkcs7_signer_info_init},
        {"hpkcs7_status_string",(uintptr_t)&hpkcs7_status_string},
        {"hpkcs7_tlv_is_context",(uintptr_t)&hpkcs7_tlv_is_context},
        {"hpkcs7_tlv_is_universal",(uintptr_t)&hpkcs7_tlv_is_universal},
        {"hpkcs7_tlv_parse",(uintptr_t)&hpkcs7_tlv_parse},
        {"hpkcs7_version_encode",(uintptr_t)&hpkcs7_version_encode},
        {"hpkcs7_version_parse",(uintptr_t)&hpkcs7_version_parse}
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(entries)/sizeof(entries[0])); i++)
    {
        const hruntime_symbol_t *symbol=hruntime_symbol_find(entries[i].name);
        bool found=(symbol!=NULL) && (symbol->symbol_addr==entries[i].address);
        printf("hpkcs7 symbol: %s = %s\r\n",entries[i].name,found?"ok":"missing");
        ok=found && ok;
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpkcs7_symbol_test(argc,argv);
}
