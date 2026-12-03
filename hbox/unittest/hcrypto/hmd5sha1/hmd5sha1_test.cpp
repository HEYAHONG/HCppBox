/*
 * hbox 单元测试
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hbox.h"

static bool hmd5sha1_test_hex(const char *hex,uint8_t *value,size_t value_length)
{
    if(strlen(hex)!=value_length*2)
    {
        return false;
    }
    for(size_t i=0; i<value_length; i++)
    {
        unsigned int byte=0;
        if(sscanf(&hex[i*2],"%02x",&byte)!=1)
        {
            return false;
        }
        value[i]=(uint8_t)byte;
    }
    return true;
}

int hmd5sha1_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    const char *inputs[]={"","abc","abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"};
    const char *outputs[]=
    {
        "D41D8CD98F00B204E9800998ECF8427EDA39A3EE5E6B4B0D3255BFEF95601890AFD80709",
        "900150983CD24FB0D6963F7D28E17F72A9993E364706816ABA3E25717850C26C9CD0D89D",
        "8215EF0796A20BCAAAE116D3876C664A84983E441C3BD26EBAAE4AA1F95129E5E54670F1"
    };
    for(size_t i=0; i<sizeof(inputs)/sizeof(inputs[0]); i++)
    {
        hmd5sha1_t output;
        uint8_t expected[36];
        bool same=hmd5sha1_test_hex(outputs[i],expected,sizeof(expected))
                  && (hmd5sha1((const uint8_t *)inputs[i],strlen(inputs[i]),output)==0)
                  && (memcmp(output,expected,sizeof(expected))==0);
        printf("hcrypto md5-sha1 test %d: %s\r\n",(int)i,same?"ok":"failed");
        ok=(ok && same);
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hmd5sha1_test(argc,argv);
}
