/*
 * hbox 单元测试
 * 校验通过HBOX_CONFIG_HEADER覆盖hasn1_ber扩展配置宏。
 */
#include <stdint.h>
#include <stdio.h>
#include "hcrypto/hasn1.h"

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=ok && (HASN1_BER_DER_MAX_DEPTH==4u);
    ok=ok && (HASN1_BER_DER_MAX_ELEMENTS==5u);
    ok=ok && (hasn1_ber_status_string(HASN1_BER_OK)!=NULL);
    const uint8_t encoded[]={0x01,0x01,0xFF};
    hasn1_ber_tlv_t tlv;
    ok=ok && (hasn1_ber_tlv_get(&tlv,encoded,sizeof(encoded),HASN1_BER_ENCODING_DER,NULL)==HASN1_BER_OK);
    printf("hasn1_ber_config_header_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}
