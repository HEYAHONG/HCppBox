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
    ok=ok && (HPKCS7_PEM_MAX_LABEL_LENGTH>0U);
    ok=ok && (HPKCS7_PEM_MAX_LINE_LENGTH>0U);
    ok=ok && (HPKCS7_PEM_LINE_LENGTH>0U);
    ok=ok && (hpkcs7_status_string(HPKCS7_OK)!=NULL);
    hpkcs7_limits_t limits;
    hpkcs7_limits_init(&limits);
    ok=ok && (limits.max_depth==HPKCS7_MAX_DEPTH);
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
    printf("hpkcs7_header_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
