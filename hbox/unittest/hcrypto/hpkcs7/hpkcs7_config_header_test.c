/*
 * hbox 单元测试
 * 校验通过HBOX_CONFIG_HEADER覆盖hpkcs7外部配置宏。
 */
#include <stdint.h>
#include <stdio.h>
#include "hcrypto/hpkcs7.h"

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=ok && (HPKCS7_MAX_INPUT_LENGTH==1234u);
    ok=ok && (HPKCS7_MAX_DEPTH==7u);
    ok=ok && (HPKCS7_MAX_ELEMENTS==77u);
    ok=ok && (HPKCS7_MAX_CONTENT_LENGTH==4321u);
    ok=ok && (HPKCS7_MAX_OID_LENGTH==33u);
    ok=ok && (HPKCS7_MAX_ALGORITHM_PARAMETERS_LENGTH==55u);
    ok=ok && (HPKCS7_MAX_ATTRIBUTES==5u);
    ok=ok && (HPKCS7_MAX_ATTRIBUTE_VALUES==6u);
    ok=ok && (HPKCS7_MAX_CERTIFICATES==7u);
    ok=ok && (HPKCS7_MAX_CRLS==8u);
    ok=ok && (HPKCS7_MAX_SIGNERS==9u);
    ok=ok && (HPKCS7_MAX_SIGNATURE_LENGTH==1111u);
    ok=ok && (HPKCS7_MAX_RECIPIENTS==10u);
    ok=ok && (HPKCS7_MAX_ENCRYPTED_KEY_LENGTH==999u);
    ok=ok && (HPKCS7_MAX_KDF_ITERATIONS==123u);
    ok=ok && (HPKCS7_MAX_SALT_LENGTH==45u);
    ok=ok && (HPKCS7_MAX_IV_LENGTH==17u);
    ok=ok && (HPKCS7_MAX_PASSWORD_LENGTH==66u);
    ok=ok && (HPKCS7_ALLOW_WEAK_ALGORITHMS==1);
    ok=ok && (HPKCS7_PEM_MAX_LABEL_LENGTH==31u);
    ok=ok && (HPKCS7_PEM_MAX_LINE_LENGTH==127u);
    ok=ok && (HPKCS7_PEM_LINE_LENGTH==48u);
    ok=ok && (hpkcs7_status_string(HPKCS7_OK)!=NULL);
    printf("hpkcs7_config_header_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
