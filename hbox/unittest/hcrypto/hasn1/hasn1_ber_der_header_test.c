/*
 * hbox 单元测试
 * hasn1_ber扩展接口公共头文件C语言可编译性与最小功能检查。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hcrypto/hasn1.h"

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=ok && (HASN1_BER_DER_MAX_DEPTH>0u);
    ok=ok && (HASN1_BER_DER_MAX_ELEMENTS>0u);
    ok=ok && (hasn1_ber_status_string(HASN1_BER_OK)!=NULL);
    ok=ok && (hasn1_ber_status_string(HASN1_BER_ERROR_NONCANONICAL)!=NULL);
    uint8_t encoded[4]={0};
    size_t encoded_length=0;
    ok=ok && (hasn1_ber_boolean_encode(true,encoded,sizeof(encoded),&encoded_length)==HASN1_BER_OK);
    ok=ok && (encoded_length==3) && (encoded[0]==0x01) && (encoded[1]==0x01) && (encoded[2]==0xFF);
    hasn1_ber_boolean_t boolean;
    ok=ok && (hasn1_ber_boolean_parse(&boolean,encoded,encoded_length,HASN1_BER_ENCODING_DER)==HASN1_BER_OK);
    ok=ok && boolean.value && boolean.tlv.canonical_der;
    hasn1_ber_tlv_t tlv;
    ok=ok && (hasn1_ber_tlv_get(&tlv,encoded,encoded_length,HASN1_BER_ENCODING_DER,NULL)==HASN1_BER_OK);
    hasn1_ber_raw_t raw;
    hasn1_ber_raw_init(&raw);
    ok=ok && (hasn1_ber_raw_copy(&raw,tlv.raw,tlv.raw_length)==HASN1_BER_OK);
    ok=ok && (raw.length==encoded_length) && (memcmp(raw.data,encoded,encoded_length)==0);
    hasn1_ber_raw_free(&raw);
    ok=ok && (hasn1_ber_tlv_validate(encoded,encoded_length,HASN1_BER_ENCODING_DER)==HASN1_BER_OK);
    printf("hasn1_ber_der_header_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
