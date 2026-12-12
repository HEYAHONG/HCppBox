/*
 * hbox 单元测试
 * KMAC128/KMAC256（NIST SP 800-185）测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hkmac_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hkmac_test_vector(bool is256,const char *key_hex,const char *message_hex,const char *custom,const char *output_hex)
{
    uint8_t key[256];
    size_t key_length=strlen(key_hex)/2;
    uint8_t message[256];
    size_t message_length=(message_hex==NULL)?0:strlen(message_hex)/2;
    uint8_t expected[64];
    size_t output_length=strlen(output_hex)/2;
    uint8_t output[64]= {0};
    size_t custom_length=(custom==NULL)?0:strlen(custom);
    bool same=(key_length<=sizeof(key)) && (message_length<=sizeof(message)) && (output_length<=sizeof(expected))
              && hkmac_test_hex(key_hex,key,key_length)
              && ((message_length==0) || hkmac_test_hex(message_hex,message,message_length))
              && hkmac_test_hex(output_hex,expected,output_length);
    if(same)
    {
        if(is256)
        {
            same=(hkmac256(key,key_length,message,message_length,(const uint8_t *)custom,custom_length,output,output_length)==0);
        }
        else
        {
            same=(hkmac128(key,key_length,message,message_length,(const uint8_t *)custom,custom_length,output,output_length)==0);
        }
        same=same && (memcmp(output,expected,output_length)==0);
    }
    if(same)
    {
        hkmac_context_t ctx;
        if(is256)
        {
            same=(hkmac256_starts(&ctx,key,key_length,(const uint8_t *)custom,custom_length)==0);
        }
        else
        {
            same=(hkmac128_starts(&ctx,key,key_length,(const uint8_t *)custom,custom_length)==0);
        }
        size_t offset=0;
        size_t chunk=1;
        while(same && (offset<message_length))
        {
            size_t current=chunk;
            if(current>message_length-offset)
            {
                current=message_length-offset;
            }
            same=is256?(hkmac256_update(&ctx,&message[offset],current)==0):(hkmac128_update(&ctx,&message[offset],current)==0);
            offset+=current;
            chunk=(chunk%5)+2;
        }
        if(is256)
        {
            same=same && (hkmac256_finish(&ctx,output,output_length)==0);
        }
        else
        {
            same=same && (hkmac128_finish(&ctx,output,output_length)==0);
        }
        same=same && (memcmp(output,expected,output_length)==0);
    }
    printf("hcrypto hkmac%d %s%s: %s\r\n",is256?256:128,key_hex,custom==NULL?"":" custom",same?"ok":"failed");
    return same;
}

int hkmac_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    const char *key="404142434445464748494a4b4c4d4e4f505152535455565758595a5b5c5d5e5f";
    const char *message4="00010203";
    char message64[129];
    char message200[401];
    for(size_t i=0; i<64; i++)
    {
        (void)sprintf(&message64[i*2],"%02x",(unsigned int)i);
    }
    message64[128]='\0';
    for(size_t i=0; i<200; i++)
    {
        (void)sprintf(&message200[i*2],"%02x",(unsigned int)i);
    }
    message200[400]='\0';
    ok=hkmac_test_vector(false,key,message4,NULL,"e5780b0d3ea6f7d3a429c5706aa43a00fadbd7d49628839e3187243f456ee14e") && ok;
    ok=hkmac_test_vector(false,key,message4,"My Tagged Application","3b1fba963cd8b0b59e8c1a6d71888b7143651af8ba0a7070c0979e2811324aa5") && ok;
    ok=hkmac_test_vector(false,key,message200,"My Tagged Application","1f5b4e6cca02209e0dcb5ca635b89a15e271ecc760071dfd805faa38f9729230") && ok;
    ok=hkmac_test_vector(true,key,message4,"My Tagged Application","20c570c31346f703c9ac36c61c03cb64c3970d0cfc787e9b79599d273a68d2f7f69d4cc3de9d104a351689f27cf6f5951f0103f33f4f24871024d9c27773a8dd") && ok;
    ok=hkmac_test_vector(true,key,message200,NULL,"75358cf39e41494e949707927cee0af20a3ff553904c86b08f21cc414bcfd691589d27cf5e15369cbbff8b9a4c2eb17800855d0235ff635da82533ec6b759b69") && ok;
    {
        char key163[327];
        for(size_t i=0; i<163; i++)
        {
            (void)sprintf(&key163[i*2],"%02x",(unsigned int)i);
        }
        key163[326]='\0';
        ok=hkmac_test_vector(false,key163,NULL,NULL,"b9f9ebed6fdb1436b821f5c852d8c6f397de85541caec716da13fe8a395013a5") && ok;
        ok=hkmac_test_vector(false,key163,message4,NULL,"3c91f409400a21bef7b65ad2124fc93cf5a8bb1943b57b0c1715cc075992bc89") && ok;
    }
    {
        char key131[263];
        for(size_t i=0; i<131; i++)
        {
            (void)sprintf(&key131[i*2],"%02x",(unsigned int)i);
        }
        key131[262]='\0';
        ok=hkmac_test_vector(true,key131,NULL,NULL,"381791cefab7034af53ff64db4b9b242ce8701d2538aec7fbefd5c27b24e5e1fe81bbcf12dc2ab4b29e5d437ac8017d1a96b58f93518d537a25e73cc95d8a0e1") && ok;
        ok=hkmac_test_vector(true,key131,message4,NULL,"1daf617a552565278b83681a8ad4ca2e10415a3fbd602973b2c72e82b0255144cf5b528f29ef6ffee0fbb027c62b40d4aea3efdf36835ec5a89f6201467c02d5") && ok;
    }
    {
        uint8_t key[16]= {0};
        uint8_t output[64]= {0};
        uint8_t output2[64]= {0};
        bool same=(hkmac128(NULL,0,NULL,0,NULL,0,output,32)==0)
                  && (hkmac256(NULL,0,NULL,0,NULL,0,output2,64)==0)
                  && (memcmp(output,output2,sizeof(output))!=0)
                  && (hkmac128(key,sizeof(key),NULL,0,NULL,0,NULL,0)==0)
                  && (hkmac128(NULL,1,NULL,0,NULL,0,output,32)!=0)
                  && (hkmac128(key,sizeof(key),NULL,0,(const uint8_t *)"x",1,NULL,32)!=0)
                  && (hkmac128(key,sizeof(key),NULL,0,NULL,0,NULL,32)!=0)
                  && (hkmac128_update(NULL,NULL,0)!=0)
                  && (hkmac128_finish(NULL,NULL,0)!=0);
        printf("hcrypto hkmac invalid parameters: %s\r\n",same?"ok":"failed");
        ok=same && ok;
    }
    {
        uint8_t key[32];
        uint8_t message[4];
        uint8_t expected[32];
        uint8_t output[64];
        bool same=hkmac_test_hex("404142434445464748494a4b4c4d4e4f505152535455565758595a5b5c5d5e5f",key,sizeof(key))
             && hkmac_test_hex("00010203",message,sizeof(message))
             && hkmac_test_hex("e5780b0d3ea6f7d3a429c5706aa43a00fadbd7d49628839e3187243f456ee14e",expected,sizeof(expected))
             && (hkmac128(key,sizeof(key),message,sizeof(message),NULL,0,output,sizeof(expected))==0)
             && (memcmp(output,expected,sizeof(expected))==0);
        message[0]^=0x01;
        same=same && (hkmac128(key,sizeof(key),message,sizeof(message),NULL,0,output,sizeof(expected))==0)
             && (memcmp(output,expected,sizeof(expected))!=0);
        message[0]^=0x01;
        key[0]^=0x01;
        same=same && (hkmac128(key,sizeof(key),message,sizeof(message),NULL,0,output,sizeof(expected))==0)
             && (memcmp(output,expected,sizeof(expected))!=0);
        key[0]^=0x01;
        same=same && (hkmac128(key,sizeof(key),message,sizeof(message),(const uint8_t *)"x",1,output,sizeof(expected))==0)
             && (memcmp(output,expected,sizeof(expected))!=0);
        same=same && (hkmac128(key,sizeof(key),message,sizeof(message),NULL,0,output,64)==0)
             && (memcmp(output,expected,sizeof(expected))!=0);
        printf("hcrypto hkmac tamper: %s\r\n",same?"ok":"failed");
        ok=same && ok;
    }
    {
        uint8_t key[16]= {0};
        hkmac_context_t ctx;
        uint8_t output[32];
        bool same=(hkmac128_starts(&ctx,key,sizeof(key),NULL,0)==0)
                  && (hkmac128_update(&ctx,NULL,0)==0)
                  && (hkmac128_update(&ctx,NULL,1)!=0)
                  && (hkmac128_finish(&ctx,output,sizeof(output))==0)
                  && (hkmac128_finish(&ctx,output,sizeof(output))!=0)
                  && (hkmac128_update(&ctx,NULL,0)!=0);
        printf("hcrypto hkmac state handling: %s\r\n",same?"ok":"failed");
        ok=same && ok;
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hkmac_test(argc,argv);
}
