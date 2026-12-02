/*
 * hbox 单元测试
 * 本文件参考 test/HBoxTest 中的测试内容，按组件/子组件拆分。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <thread>
#include <chrono>
#include <functional>
#include <string>
#include <random>
#include <vector>
#include "hbox.h"
#ifdef HBOX_UNITTEST_WITH_RC
#include "hrc.h"
#define hbox_unittest_resource_get RCGetHandle
#else
/* 不依赖hrc资源组件:缺少资源时返回NULL */
static const uint8_t *hbox_unittest_resource_get(const char *name)
{
    (void)name;
    return NULL;
}
#endif

int hasn1_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        /*
         * 可使用 openssl asn1parse --inform pem --in emqx/client-key.pem查看pem内容
         */
        const uint8_t *key_pem=hbox_unittest_resource_get("emqx/client-key.pem");
        uint8_t bin_pem[4096]= {0};
        if(key_pem!=NULL)
        {
            std::string pem((const char *)key_pem);
            auto GetLine=[](std::string &data) -> std::string
            {
                std::string::size_type pos=data.find("\n");
                std::string ret;
                if(pos!=std::string::npos)
                {
                    ret=data.substr(0,pos+1);
                    data=data.substr(pos+1);
                }
                else
                {
                    ret=data;
                    data.clear();
                }
                return ret;
            };
            std::string base64_pem;
            bool  is_begin=false;
            do
            {
                std::string Line=GetLine(pem);
                if(Line.find("END RSA PRIVATE KEY")!= std::string::npos)
                {
                    is_begin=false;
                }
                if(is_begin)
                {
                    base64_pem+=Line;
                }
                if(Line.find("BEGIN RSA PRIVATE KEY")!= std::string::npos)
                {
                    is_begin=true;
                }

            }
            while(!pem.empty());
            size_t len=hbase64_decode(bin_pem,sizeof(bin_pem),(const char *)base64_pem.c_str(),base64_pem.length());
            printf("hcrypto asn1:input length=%d\r\n",(int)len);
            /*
             * RSAPrivateKey (PKCS#1)
             *
             *  RSAPrivateKey ::= SEQUENCE {
             *      version           Version,
             *      modulus           INTEGER,  -- n
             *      publicExponent    INTEGER,  -- e
             *      privateExponent   INTEGER,  -- d
             *      prime1            INTEGER,  -- p
             *      prime2            INTEGER,  -- q
             *      exponent1         INTEGER,  -- d mod (p-1)
             *      exponent2         INTEGER,  -- d mod (q-1)
             *      coefficient       INTEGER,  -- (inverse of q) mod p
             *      otherPrimeInfos   OtherPrimeInfos OPTIONAL
             *  }
             */
            hasn1_ber_parse([](void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
            {
                printf("hcrypto asn1:depth=%d,index=%d,class=%02X,p_c=%02X,tag=%d,value length=%d\r\n",(int)depth,(int)index,(int)hasn1_ber_type_class_get(type),(int)hasn1_ber_type_p_c_get(type),(int)hasn1_ber_type_tag_get(type),(int)value->length);
                if(hasn1_ber_type_p_c_get(type)==HASN1_BER_TYPE_PRIMITIVE)
                {
                    printf("hcrypto asn1:");
                    for(size_t i=0; i<value->length; i++)
                    {
                        printf("%02X",(int)value->value[i]);
                    }
                    printf("\r\n");

                }
            },NULL,0,bin_pem,len);

            {
                hrsa2048_public_key_t pubkey= {0};
                hrsa2048_public_key_load_from_asn1_private_key(&pubkey,bin_pem,len);
                hrsa2048_private_key_t prikey= {0};
                hrsa2048_private_key_load_from_asn1_private_key(&prikey,bin_pem,len);
                {

                    hrsa2048_context_t ctx;
                    uint8_t msg[129];
                    hgetrandom(msg,sizeof(msg),0);
                    while(msg[0]==0)
                    {
                        hgetrandom(msg,1,0);
                    }
                    hrsa2048_data_block_t data_block_in= {0};
                    hpkcs1_padding(data_block_in,sizeof(data_block_in),msg,sizeof(msg),HPKCS1_BT_TYPE_0);
                    hrsa2048_cipher_message_t cipher_message= {0};
                    hrsa2048_encipher(&ctx,cipher_message,data_block_in,&prikey);
                    hrsa2048_data_block_t data_block= {0};
                    hrsa2048_decipher(&ctx,data_block,cipher_message,&pubkey);
                    const uint8_t *msg_ptr=NULL;
                    hpkcs1_check_padding(data_block,sizeof(data_block),&msg_ptr,NULL);
                    bool block_same=(memcmp(data_block_in,data_block,sizeof(msg))==0);
                    bool msg_same=(memcmp(msg,msg_ptr,sizeof(msg))==0);
                    printf("hcrypto rsa2048:test 0 data block %s,msg %s!\r\n",block_same?"ok":"failed",msg_same?"ok":"failed");
                    if(!block_same || !msg_same)
                    {
                        ok=false;
                    }
                }
                {

                    hrsa2048_context_t ctx;
                    uint8_t msg[129];
                    hgetrandom(msg,sizeof(msg),0);
                    hrsa2048_data_block_t data_block_in= {0};
                    hpkcs1_padding(data_block_in,sizeof(data_block_in),msg,sizeof(msg),HPKCS1_BT_TYPE_1);
                    hrsa2048_cipher_message_t cipher_message= {0};
                    hrsa2048_encipher(&ctx,cipher_message,data_block_in,&prikey);
                    hrsa2048_data_block_t data_block= {0};
                    hrsa2048_decipher(&ctx,data_block,cipher_message,&pubkey);
                    const uint8_t *msg_ptr=NULL;
                    hpkcs1_check_padding(data_block,sizeof(data_block),&msg_ptr,NULL);
                    bool block_same=(memcmp(data_block_in,data_block,sizeof(msg))==0);
                    bool msg_same=(memcmp(msg,msg_ptr,sizeof(msg))==0);
                    printf("hcrypto rsa2048:test 1 data block %s,msg %s!\r\n",block_same?"ok":"failed",msg_same?"ok":"failed");
                    if(!block_same || !msg_same)
                    {
                        ok=false;
                    }
                }
                {

                    hrsa2048_context_t ctx;
                    uint8_t msg[129];
                    hgetrandom(msg,sizeof(msg),0);
                    hrsa2048_data_block_t data_block_in= {0};
                    hpkcs1_padding(data_block_in,sizeof(data_block_in),msg,sizeof(msg),HPKCS1_BT_TYPE_2);
                    hrsa2048_cipher_message_t cipher_message= {0};
                    hrsa2048_encipher(&ctx,cipher_message,data_block_in,&prikey);
                    hrsa2048_data_block_t data_block= {0};
                    hrsa2048_decipher(&ctx,data_block,cipher_message,&pubkey);
                    const uint8_t *msg_ptr=NULL;
                    hpkcs1_check_padding(data_block,sizeof(data_block),&msg_ptr,NULL);
                    bool block_same=(memcmp(data_block_in,data_block,sizeof(msg))==0);
                    bool msg_same=(memcmp(msg,msg_ptr,sizeof(msg))==0);
                    printf("hcrypto rsa2048:test 2 data block %s,msg %s!\r\n",block_same?"ok":"failed",msg_same?"ok":"failed");
                    if(!block_same || !msg_same)
                    {
                        ok=false;
                    }
                }
            }
        }
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hasn1_test(argc,argv);
}
