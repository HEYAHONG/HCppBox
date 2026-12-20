/*
 * hbox 单元测试
 * GMAC（AES-GCM，仅AAD）测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hgmac_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hgmac_test_vector(const char *key_hex,const char *iv_hex,const char *aad_hex,const char *tag_hex,bool segmented)
{
    uint8_t key[32];
    size_t key_length=strlen(key_hex)/2;
    uint8_t iv[32];
    size_t iv_length=strlen(iv_hex)/2;
    uint8_t aad[128];
    size_t aad_length=(aad_hex==NULL)?0:strlen(aad_hex)/2;
    uint8_t expected[HGMAC_TAG_SIZE];
    uint8_t tag[HGMAC_TAG_SIZE]= {0};
    bool same=(key_length<=sizeof(key)) && (iv_length<=sizeof(iv)) && (aad_length<=sizeof(aad))
              && hgmac_test_hex(key_hex,key,key_length)
              && hgmac_test_hex(iv_hex,iv,iv_length)
              && ((aad_length==0) || hgmac_test_hex(aad_hex,aad,aad_length))
              && hgmac_test_hex(tag_hex,expected,sizeof(expected));
    if(same)
    {
        same=(hgmac(key,key_length,iv,iv_length,aad,aad_length,tag)==0)
             && (memcmp(tag,expected,sizeof(expected))==0);
    }
    if(same && segmented)
    {
        hgmac_context_t ctx;
        same=(hgmac_starts(&ctx,key,key_length,iv,iv_length)==0);
        size_t offset=0;
        size_t chunk=1;
        while(same && (offset<aad_length))
        {
            size_t current=chunk;
            if(current>aad_length-offset)
            {
                current=aad_length-offset;
            }
            same=(hgmac_update(&ctx,&aad[offset],current)==0);
            offset+=current;
            chunk=(chunk%5)+2;
        }
        same=same && (hgmac_finish(&ctx,tag)==0)
             && (memcmp(tag,expected,sizeof(expected))==0);
    }
    printf("hcrypto hgmac %s %s%s: %s\r\n",key_hex,iv_hex,segmented?" segmented":"",same?"ok":"failed");
    return same;
}

int hgmac_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=hgmac_test_vector("00000000000000000000000000000000","000000000000000000000000",NULL,"58e2fccefa7e3061367f1d57a4e7455a",true) && ok;
    ok=hgmac_test_vector("feffe9928665731c6d6a8f9467308308","cafebabefacedbaddecaf888","feedfacedeadbeeffeedfacedeadbeefabaddad2","346434fd51d5cd0c5887ec63e39b907a",true) && ok;
    ok=hgmac_test_vector("603deb1015ca71be2b73aef0857d77811f352c073b6108d72d9810a30914dff4","cafebabefacedbaddecaf888","feedfacedeadbeeffeedfacedeadbeefabaddad2","082814398a229b08a03b4936dada7959",true) && ok;
    ok=hgmac_test_vector("000000000000000000000000000000000000000000000000","000000000000000000000000",NULL,"cd33b28ac773f74ba00ed1f312572435",true) && ok;
    ok=hgmac_test_vector("feffe9928665731c6d6a8f9467308308feffe9928665731c","cafebabefacedbaddecaf888","feedfacedeadbeeffeedfacedeadbeefabaddad2","c8253387e5f78673d538a60d50527a92",true) && ok;
    ok=hgmac_test_vector("feffe9928665731c6d6a8f9467308308feffe9928665731c","cafebabefacedbad","feedfacedeadbeeffeedfacedeadbeefabaddad2","7ba64f48824e0d4068f5612297aeca07",true) && ok;
    ok=hgmac_test_vector("feffe9928665731c6d6a8f9467308308","cafebabefacedbad","feedfacedeadbeeffeedfacedeadbeefabaddad2","ef6995e531e81a01f5b2f7762cc60bd2",true) && ok;
    ok=hgmac_test_vector("feffe9928665731c6d6a8f9467308308","cafebabefacedbad",NULL,"e94ab9535c72bea9e089c93d48e62fb0",true) && ok;
    ok=hgmac_test_vector("0000000000000000000000000000000000000000000000000000000000000000","000000000000000000000000",NULL,"530f8afbc74536b9a963b4f1c4cb738b",true) && ok;
    {
        uint8_t key[64]= {0};
        uint8_t iv[12]= {0};
        const size_t bad_lengths[]= {0,1,15,20,28,31,33,48};
        bool same=true;
        for(size_t i=0; i<sizeof(bad_lengths)/sizeof(bad_lengths[0]); i++)
        {
            hgmac_context_t ctx;
            same=same && (hgmac_starts(&ctx,key,bad_lengths[i],iv,sizeof(iv))!=0);
        }
        hgmac_context_t ctx;
        same=same && (hgmac_starts(&ctx,key,16,NULL,12)!=0);
        same=same && (hgmac_starts(&ctx,key,16,iv,0)!=0);
        same=same && (hgmac_starts(NULL,key,16,iv,sizeof(iv))!=0);
        same=same && (hgmac_update(NULL,NULL,0)!=0);
        same=same && (hgmac_finish(NULL,NULL)!=0);
        same=same && (hgmac(NULL,16,iv,sizeof(iv),NULL,0,key)!=0);
        printf("hcrypto hgmac invalid parameters: %s\r\n",same?"ok":"failed");
        ok=same && ok;
    }
    {
        uint8_t key[16];
        uint8_t iv[12];
        uint8_t aad[20];
        uint8_t expected[16];
        uint8_t tag[16];
        bool same=hgmac_test_hex("feffe9928665731c6d6a8f9467308308",key,sizeof(key))
                  && hgmac_test_hex("cafebabefacedbaddecaf888",iv,sizeof(iv))
                  && hgmac_test_hex("feedfacedeadbeeffeedfacedeadbeefabaddad2",aad,sizeof(aad))
                  && hgmac_test_hex("346434fd51d5cd0c5887ec63e39b907a",expected,sizeof(expected))
                  && (hgmac(key,sizeof(key),iv,sizeof(iv),aad,sizeof(aad),tag)==0)
                  && (memcmp(tag,expected,sizeof(expected))==0);
        aad[0]^=0x01;
        same=same && (hgmac(key,sizeof(key),iv,sizeof(iv),aad,sizeof(aad),tag)==0)
             && (memcmp(tag,expected,sizeof(expected))!=0);
        aad[0]^=0x01;
        key[0]^=0x01;
        same=same && (hgmac(key,sizeof(key),iv,sizeof(iv),aad,sizeof(aad),tag)==0)
             && (memcmp(tag,expected,sizeof(expected))!=0);
        key[0]^=0x01;
        iv[0]^=0x01;
        same=same && (hgmac(key,sizeof(key),iv,sizeof(iv),aad,sizeof(aad),tag)==0)
             && (memcmp(tag,expected,sizeof(expected))!=0);
        printf("hcrypto hgmac tamper: %s\r\n",same?"ok":"failed");
        ok=same && ok;
    }
    {
        uint8_t key[16]= {0};
        uint8_t iv[12]= {0};
        hgmac_context_t ctx;
        uint8_t tag[16];
        bool same=(hgmac_starts(&ctx,key,sizeof(key),iv,sizeof(iv))==0)
                  && (hgmac_update(&ctx,NULL,0)==0)
                  && (hgmac_update(&ctx,NULL,1)!=0)
                  && (hgmac_finish(&ctx,tag)==0)
                  && (hgmac_finish(&ctx,tag)!=0)
                  && (hgmac_update(&ctx,NULL,0)!=0);
        printf("hcrypto hgmac state handling: %s\r\n",same?"ok":"failed");
        ok=same && ok;
    }
    {
        uint8_t key[16]= {0};
        uint8_t iv[12]= {0};
        hgmac_context_t ctx;
        memset(&ctx,0,sizeof(ctx));
        uint8_t tag[16]= {0};
        bool zero_state=(hgmac_update(&ctx,NULL,0)!=0) && (hgmac_finish(&ctx,tag)!=0);
        bool init_ok=(hgmac_starts(&ctx,key,sizeof(key),iv,sizeof(iv))==0);
        bool bad_reinit=init_ok && (hgmac_starts(&ctx,key,15,iv,sizeof(iv))!=0);
        bool cleared=true;
        for(size_t i=0; i<sizeof(ctx); i++)
        {
            cleared=cleared && (((const uint8_t *)&ctx)[i]==0);
        }
        memset(tag,0xAA,sizeof(tag));
        bool rejected=bad_reinit && cleared && (hgmac_update(&ctx,NULL,0)!=0) && (hgmac_finish(&ctx,tag)!=0) && (tag[0]==0);
        memset(tag,0xAA,sizeof(tag));
        bool one_shot_fail=(hgmac(NULL,16,iv,sizeof(iv),NULL,0,tag)!=0) && (tag[0]==0);
        bool state_ok=zero_state && rejected && one_shot_fail;
        printf("hcrypto hgmac key state: %s\r\n",state_ok?"ok":"failed");
        ok=state_ok && ok;
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hgmac_test(argc,argv);
}
