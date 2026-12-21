/*
 * hbox 单元测试
 * hpkcs7公共头文件C语言可编译性与最小功能检查。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hcrypto/hpkcs7.h"

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=ok && (HPKCS7_MAX_INPUT_LENGTH>0U);
    ok=ok && (HPKCS7_MAX_DEPTH>0U);
    ok=ok && (HPKCS7_MAX_ELEMENTS>0U);
    ok=ok && (HPKCS7_MAX_CONTENT_LENGTH>0U);
    ok=ok && (HPKCS7_MAX_OID_LENGTH>0U);
    ok=ok && (HPKCS7_MAX_ALGORITHM_PARAMETERS_LENGTH>0U);
    ok=ok && (HPKCS7_MAX_ATTRIBUTES>0U);
    ok=ok && (HPKCS7_MAX_ATTRIBUTE_VALUES>0U);
    ok=ok && (HPKCS7_MAX_CERTIFICATES>0U);
    ok=ok && (HPKCS7_MAX_CRLS>0U);
    ok=ok && (HPKCS7_MAX_SIGNERS>0U);
    ok=ok && (HPKCS7_MAX_SIGNATURE_LENGTH>0U);
    ok=ok && (HPKCS7_MAX_RECIPIENTS>0U);
    ok=ok && (HPKCS7_MAX_ENCRYPTED_KEY_LENGTH>0U);
    ok=ok && (HPKCS7_MAX_KDF_ITERATIONS>0U);
    ok=ok && (HPKCS7_MAX_SALT_LENGTH>0U);
    ok=ok && (HPKCS7_MAX_IV_LENGTH>0U);
    ok=ok && (HPKCS7_MAX_PASSWORD_LENGTH>0U);
    ok=ok && (HPKCS7_ALLOW_WEAK_ALGORITHMS==0 || HPKCS7_ALLOW_WEAK_ALGORITHMS==1);
    ok=ok && (HPKCS7_PEM_MAX_LABEL_LENGTH>0U);
    ok=ok && (HPKCS7_PEM_MAX_LINE_LENGTH>0U);
    ok=ok && (HPKCS7_PEM_LINE_LENGTH>0U);
    ok=ok && (hpkcs7_status_string(HPKCS7_OK)!=NULL);
    ok=ok && (hpkcs7_status_string(HPKCS7_ERROR_INVALID_SIGNATURE)!=NULL);
    ok=ok && (hpkcs7_status_string(HPKCS7_ERROR_WEAK_ALGORITHM)!=NULL);
    ok=ok && (hpkcs7_status_string(HPKCS7_ERROR_DECRYPTION_FAILED)!=NULL);
    ok=ok && (hpkcs7_status_string(HPKCS7_ERROR_RECIPIENT_NOT_FOUND)!=NULL);
    ok=ok && (hpkcs7_status_string(HPKCS7_ERROR_KEY_OPERATION_FAILED)!=NULL);
    ok=ok && (hpkcs7_status_string(HPKCS7_ERROR_POLICY_DENIED)!=NULL);
    ok=ok && (hpkcs7_status_string(HPKCS7_ERROR_KEY_AGREEMENT_FAILED)!=NULL);
    hpkcs7_limits_t limits;
    hpkcs7_limits_init(&limits);
    ok=ok && (limits.max_depth==HPKCS7_MAX_DEPTH);
    ok=ok && (limits.max_signers==HPKCS7_MAX_SIGNERS);
    ok=ok && (limits.max_signature_length==HPKCS7_MAX_SIGNATURE_LENGTH);
    ok=ok && (limits.max_recipients==HPKCS7_MAX_RECIPIENTS);
    ok=ok && (limits.max_encrypted_key_length==HPKCS7_MAX_ENCRYPTED_KEY_LENGTH);
    ok=ok && (limits.max_kdf_iterations==HPKCS7_MAX_KDF_ITERATIONS);
    ok=ok && (limits.max_salt_length==HPKCS7_MAX_SALT_LENGTH);
    ok=ok && (limits.max_iv_length==HPKCS7_MAX_IV_LENGTH);
    ok=ok && (limits.max_password_length==HPKCS7_MAX_PASSWORD_LENGTH);
    hpkcs7_content_info_t info;
    hpkcs7_content_info_init(&info);
    const uint8_t data[]={'h','e','l','l','o'};
    ok=ok && (hpkcs7_content_info_set_data(&info,data,sizeof(data),&limits)==HPKCS7_OK);
    uint8_t encoded[64];
    size_t encoded_length=0;
    ok=ok && (hpkcs7_content_info_encode(&info,encoded,sizeof(encoded),&encoded_length,&limits)==HPKCS7_OK);
    hpkcs7_content_info_t parsed;
    hpkcs7_content_info_init(&parsed);
    ok=ok && (hpkcs7_content_info_parse(encoded,encoded_length,&limits,&parsed)==HPKCS7_OK);
    ok=ok && (parsed.known_type==HPKCS7_CONTENT_TYPE_DATA) && (parsed.data_length==sizeof(data));
    ok=ok && (parsed.data_length==sizeof(data)) && (memcmp(parsed.data,data,sizeof(data))==0);
    hpkcs7_content_info_free(&parsed);
    hpkcs7_content_info_free(&info);
    hpkcs7_content_info_free(&parsed);
    hpkcs7_content_info_free(&info);
    hpkcs7_signed_data_t signed_data;
    hpkcs7_signed_data_init(&signed_data);
    ok=ok && (hpkcs7_signed_data_verify(&signed_data,NULL,&limits)==HPKCS7_ERROR_MISSING);
    hpkcs7_signed_data_free(&signed_data);
    hpkcs7_signer_identifier_t identifier;
    hpkcs7_signer_identifier_init(&identifier);
    hpkcs7_signer_identifier_free(&identifier);
    hpkcs7_recipient_identifier_t recipient_identifier;
    hpkcs7_recipient_identifier_init(&recipient_identifier);
    hpkcs7_recipient_identifier_free(&recipient_identifier);
    hpkcs7_recipient_identifier_free(&recipient_identifier);
    ok=ok && (recipient_identifier.issuer==NULL) && (recipient_identifier.serial_number==NULL);
    hpkcs7_originator_identifier_t originator_identifier;
    hpkcs7_originator_identifier_init(&originator_identifier);
    hpkcs7_originator_identifier_free(&originator_identifier);
    hpkcs7_kek_identifier_t kek_identifier;
    hpkcs7_kek_identifier_init(&kek_identifier);
    hpkcs7_kek_identifier_free(&kek_identifier);
    hpkcs7_recipient_info_t recipient_info;
    hpkcs7_recipient_info_init(&recipient_info);
    hpkcs7_recipient_info_free(&recipient_info);
    hpkcs7_recipient_info_free(&recipient_info);
    hpkcs7_recipient_info_set_t recipient_set;
    hpkcs7_recipient_info_set_init(&recipient_set);
    hpkcs7_recipient_info_set_free(&recipient_set);
    hpkcs7_originator_info_t originator_info;
    hpkcs7_originator_info_init(&originator_info);
    hpkcs7_originator_info_free(&originator_info);
    hpkcs7_encrypted_content_info_t encrypted_content_info;
    hpkcs7_encrypted_content_info_init(&encrypted_content_info);
    hpkcs7_encrypted_content_info_free(&encrypted_content_info);
    hpkcs7_enveloped_data_t enveloped;
    hpkcs7_enveloped_data_init(&enveloped);
    hpkcs7_enveloped_data_free(&enveloped);
    hpkcs7_enveloped_data_free(&enveloped);
    ok=ok && (enveloped.recipient_infos.items==NULL) && (enveloped.recipient_infos.count==0);
    hpkcs7_auth_enveloped_data_t auth_enveloped;
    hpkcs7_auth_enveloped_data_init(&auth_enveloped);
    hpkcs7_auth_enveloped_data_free(&auth_enveloped);
    hpkcs7_auth_enveloped_data_free(&auth_enveloped);
    ok=ok && (auth_enveloped.mac==NULL) && (auth_enveloped.mac_length==0);
    hpkcs7_encrypted_data_t encrypted_data;
    hpkcs7_encrypted_data_init(&encrypted_data);
    hpkcs7_encrypted_data_free(&encrypted_data);
    hpkcs7_encrypted_data_free(&encrypted_data);
    ok=ok && (encrypted_data.encrypted_content_info.encrypted_content==NULL);
    ok=ok && (hpkcs7_enveloped_data_parse(NULL,0,&limits,&enveloped)==HPKCS7_ERROR_INVALID_ARGUMENT);
    ok=ok && (hpkcs7_auth_enveloped_data_parse(NULL,0,&limits,&auth_enveloped)==HPKCS7_ERROR_INVALID_ARGUMENT);
    ok=ok && (hpkcs7_encrypted_data_parse(NULL,0,&limits,&encrypted_data)==HPKCS7_ERROR_INVALID_ARGUMENT);
    size_t plaintext_length=0;
    hpkcs7_recipient_decrypt_options_t decrypt_options;
    memset(&decrypt_options,0,sizeof(decrypt_options));
    ok=ok && (hpkcs7_enveloped_data_decrypt(NULL,0,&decrypt_options,NULL,0,&plaintext_length,&limits)==HPKCS7_ERROR_INVALID_ARGUMENT);
    ok=ok && (hpkcs7_encrypted_data_decrypt(NULL,0,data,sizeof(data),NULL,0,&plaintext_length,&limits)==HPKCS7_ERROR_INVALID_ARGUMENT);
    printf("hpkcs7_header_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
