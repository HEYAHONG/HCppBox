/*
 * hbox 单元测试
 * AES-CMAC（RFC 4493 / NIST SP 800-38B）测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hcmac_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hcmac_test_vector(const char *key_hex,const char *message_hex,const char *mac_hex,bool segmented)
{
    uint8_t key[64];
    size_t key_length=strlen(key_hex)/2;
    uint8_t message[128];
    size_t message_length=(message_hex==NULL)?0:strlen(message_hex)/2;
    uint8_t expected[HCMAC_BLOCK_SIZE];
    uint8_t mac[HCMAC_BLOCK_SIZE]= {0};
    bool same=(key_length<=sizeof(key))
              && hcmac_test_hex(key_hex,key,key_length)
              && ((message_length==0) || hcmac_test_hex(message_hex,message,message_length))
              && hcmac_test_hex(mac_hex,expected,sizeof(expected));
    if(same)
    {
        same=(hcmac(key,key_length,message,message_length,mac)==0)
             && (memcmp(mac,expected,sizeof(expected))==0);
    }
    if(same && segmented)
    {
        hcmac_context_t ctx;
        same=(hcmac_starts(&ctx,key,key_length)==0);
        size_t offset=0;
        size_t chunk=1;
        while(same && (offset<message_length))
        {
            size_t current=chunk;
            if(current>message_length-offset)
            {
                current=message_length-offset;
            }
            same=(hcmac_update(&ctx,&message[offset],current)==0);
            offset+=current;
            chunk=(chunk%7)+1;
        }
        same=same && (hcmac_finish(&ctx,mac)==0)
             && (memcmp(mac,expected,sizeof(expected))==0);
    }
    printf("hcrypto hcmac %s%s: %s\r\n",key_hex,segmented?" segmented":"",same?"ok":"failed");
    return same;
}

static bool hcmac_des3_test_vector(const char *key_hex,const char *message_hex,const char *mac_hex,bool segmented)
{
    uint8_t key[32];
    size_t key_length=strlen(key_hex)/2;
    uint8_t message[128];
    size_t message_length=(message_hex==NULL)?0:strlen(message_hex)/2;
    uint8_t expected[HCMAC_DES3_BLOCK_SIZE];
    uint8_t mac[HCMAC_DES3_BLOCK_SIZE]= {0};
    bool same=(key_length<=sizeof(key))
              && hcmac_test_hex(key_hex,key,key_length)
              && ((message_length==0) || hcmac_test_hex(message_hex,message,message_length))
              && hcmac_test_hex(mac_hex,expected,sizeof(expected));
    if(same)
    {
        same=(hcmac_des3(key,key_length,message,message_length,mac)==0)
             && (memcmp(mac,expected,sizeof(expected))==0);
    }
    if(same && segmented)
    {
        hcmac_des3_context_t ctx;
        same=(hcmac_des3_starts(&ctx,key,key_length)==0);
        size_t offset=0;
        size_t chunk=1;
        while(same && (offset<message_length))
        {
            size_t current=chunk;
            if(current>message_length-offset)
            {
                current=message_length-offset;
            }
            same=(hcmac_des3_update(&ctx,&message[offset],current)==0);
            offset+=current;
            chunk=(chunk%5)+1;
        }
        same=same && (hcmac_des3_finish(&ctx,mac)==0)
             && (memcmp(mac,expected,sizeof(expected))==0);
    }
    printf("hcrypto hcmac-des3 %s%s: %s\r\n",key_hex,segmented?" segmented":"",same?"ok":"failed");
    return same;
}

int hcmac_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    const char *message64="6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e5130c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710";
    const char *message16="6bc1bee22e409f96e93d7e117393172a";
    const char *message40="6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e5130c81c46a35ce411";
    {
        const char *key="2b7e151628aed2a6abf7158809cf4f3c";
        ok=hcmac_test_vector(key,NULL,"bb1d6929e95937287fa37d129b756746",true) && ok;
        ok=hcmac_test_vector(key,message16,"070a16b46b4d4144f79bdd9dd04a287c",true) && ok;
        ok=hcmac_test_vector(key,message40,"dfa66747de9ae63030ca32611497c827",true) && ok;
        ok=hcmac_test_vector(key,message64,"51f0bebf7e3b9d92fc49741779363cfe",true) && ok;
    }
    {
        const char *key="8e73b0f7da0e6452c810f32b809079e562f8ead2522c6b7b";
        ok=hcmac_test_vector(key,NULL,"d17ddf46adaacde531cac483de7a9367",true) && ok;
        ok=hcmac_test_vector(key,message16,"9e99a7bf31e710900662f65e617c5184",true) && ok;
        ok=hcmac_test_vector(key,message40,"8a1de5be2eb31aad089a82e6ee908b0e",true) && ok;
        ok=hcmac_test_vector(key,message64,"a1d5df0eed790f794d77589659f39a11",true) && ok;
    }
    {
        const char *key="603deb1015ca71be2b73aef0857d77811f352c073b6108d72d9810a30914dff4";
        ok=hcmac_test_vector(key,NULL,"028962f61b7bf89efc6b551f4667d983",true) && ok;
        ok=hcmac_test_vector(key,message16,"28a7023f452e8f82bd4bf28d8c37c35c",true) && ok;
        ok=hcmac_test_vector(key,message40,"aaf3d8f1de5640c232f5b169b9c911e6",true) && ok;
        ok=hcmac_test_vector(key,message64,"e1992190549f6ed5696a2c056c315410",true) && ok;
    }
    {
        uint8_t key[64]= {0};
        const size_t bad_lengths[]= {0,1,15,17,23,25,31,33,48};
        bool same=true;
        for(size_t i=0; i<sizeof(bad_lengths)/sizeof(bad_lengths[0]); i++)
        {
            hcmac_context_t ctx;
            same=same && (hcmac_starts(&ctx,key,bad_lengths[i])!=0);
        }
        same=same && (hcmac_starts(NULL,key,16)!=0);
        same=same && (hcmac_starts(NULL,NULL,0)!=0);
        hcmac_context_t ctx;
        same=same && (hcmac_starts(&ctx,NULL,16)!=0);
        same=same && (hcmac_update(NULL,NULL,0)!=0);
        same=same && (hcmac_finish(NULL,NULL)!=0);
        printf("hcrypto hcmac invalid parameters: %s\r\n",same?"ok":"failed");
        ok=same && ok;
    }
    {
        uint8_t key[16];
        uint8_t message[16];
        uint8_t expected[16];
        uint8_t mac[16];
        bool same=hcmac_test_hex("2b7e151628aed2a6abf7158809cf4f3c",key,sizeof(key))
                  && hcmac_test_hex("6bc1bee22e409f96e93d7e117393172a",message,sizeof(message))
                  && hcmac_test_hex("070a16b46b4d4144f79bdd9dd04a287c",expected,sizeof(expected))
                  && (hcmac(key,sizeof(key),message,sizeof(message),mac)==0)
                  && (memcmp(mac,expected,sizeof(expected))==0);
        message[0]^=0x01;
        same=same && (hcmac(key,sizeof(key),message,sizeof(message),mac)==0)
             && (memcmp(mac,expected,sizeof(expected))!=0);
        message[0]^=0x01;
        key[0]^=0x01;
        same=same && (hcmac(key,sizeof(key),message,sizeof(message),mac)==0)
             && (memcmp(mac,expected,sizeof(expected))!=0);
        printf("hcrypto hcmac tamper: %s\r\n",same?"ok":"failed");
        ok=same && ok;
    }
    {
        uint8_t key[16]= {0};
        hcmac_context_t ctx;
        uint8_t mac[16];
        bool same=(hcmac_starts(&ctx,key,sizeof(key))==0)
                  && (hcmac_update(&ctx,NULL,0)==0)
                  && (hcmac_update(&ctx,NULL,1)!=0)
                  && (hcmac_finish(&ctx,mac)==0)
                  && (hcmac_finish(&ctx,mac)!=0)
                  && (hcmac_update(&ctx,NULL,0)!=0);
        printf("hcrypto hcmac state handling: %s\r\n",same?"ok":"failed");
        ok=same && ok;
    }
    {
        /*
         * DES3-CMAC向量来自nettle testsuite/cmac-test.c，
         * 并由OpenSSL 3.5.5 EVP_MAC CMAC（DES-EDE3）复核。
         */
        const char *key="0123456789abcdef23456789abcdef01456789abcdef0123";
        ok=hcmac_des3_test_vector(key,NULL,"7db0d37df936c550",true) && ok;
        ok=hcmac_des3_test_vector(key,"6bc1bee22e409f96e93d7e117393172a","30239cf1f52e6609",true) && ok;
        ok=hcmac_des3_test_vector(key,"6bc1bee22e409f96e93d7e117393172aae2d8a57","6c9f3ee4923f6be2",true) && ok;
        ok=hcmac_des3_test_vector(key,"6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51","99429bd0bf7904e5",true) && ok;
    }
    {
        const char *key="fedcba98765432100123456789abcdef89abcdef01234567";
        ok=hcmac_des3_test_vector(key,"616263","d3d289a587091963",true) && ok;
        ok=hcmac_des3_test_vector(key,"000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f","6f6c8b793a77bb57",true) && ok;
    }
    {
        uint8_t key[32]= {0};
        const size_t bad_lengths[]= {0,1,7,16,17,23,25,32,48};
        bool same=true;
        for(size_t i=0; i<sizeof(bad_lengths)/sizeof(bad_lengths[0]); i++)
        {
            hcmac_des3_context_t ctx;
            same=same && (hcmac_des3_starts(&ctx,key,bad_lengths[i])!=0);
        }
        same=same && (hcmac_des3_starts(NULL,key,HCMAC_DES3_KEY_SIZE)!=0);
        same=same && (hcmac_des3_starts(NULL,NULL,0)!=0);
        hcmac_des3_context_t ctx;
        same=same && (hcmac_des3_starts(&ctx,NULL,HCMAC_DES3_KEY_SIZE)!=0);
        same=same && (hcmac_des3_update(NULL,NULL,0)!=0);
        same=same && (hcmac_des3_finish(NULL,NULL)!=0);
        printf("hcrypto hcmac-des3 invalid parameters: %s\r\n",same?"ok":"failed");
        ok=same && ok;
    }
    {
        uint8_t key[HCMAC_DES3_KEY_SIZE];
        uint8_t message[16];
        uint8_t expected[8];
        uint8_t mac[8];
        bool same=hcmac_test_hex("0123456789abcdef23456789abcdef01456789abcdef0123",key,sizeof(key))
                  && hcmac_test_hex("6bc1bee22e409f96e93d7e117393172a",message,sizeof(message))
                  && hcmac_test_hex("30239cf1f52e6609",expected,sizeof(expected))
                  && (hcmac_des3(key,sizeof(key),message,1,mac)==0)
                  && (memcmp(mac,expected,sizeof(expected))!=0)
                  && (hcmac_des3(key,sizeof(key),message,sizeof(message),mac)==0)
                  && (memcmp(mac,expected,sizeof(expected))==0)
                  && (hcmac_des3(key,sizeof(key),message,sizeof(message),NULL)!=0);
        printf("hcrypto hcmac-des3 short-message and output checks: %s\r\n",same?"ok":"failed");
        ok=same && ok;
    }
    {
        uint8_t key[HCMAC_DES3_KEY_SIZE]= {0};
        hcmac_des3_context_t ctx;
        uint8_t mac[HCMAC_DES3_BLOCK_SIZE];
        bool same=(hcmac_des3_starts(&ctx,key,sizeof(key))==0)
                  && (hcmac_des3_update(&ctx,NULL,0)==0)
                  && (hcmac_des3_update(&ctx,NULL,1)!=0)
                  && (hcmac_des3_finish(&ctx,mac)==0)
                  && (hcmac_des3_finish(&ctx,mac)!=0)
                  && (hcmac_des3_update(&ctx,NULL,0)!=0);
        printf("hcrypto hcmac-des3 state handling: %s\r\n",same?"ok":"failed");
        ok=same && ok;
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcmac_test(argc,argv);
}
