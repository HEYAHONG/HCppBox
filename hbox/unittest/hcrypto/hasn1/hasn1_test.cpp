/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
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

typedef struct
{
    size_t count;
    bool ok;
} hasn1_encode_parse_check_t;

static void hasn1_encode_parse_check_callback(void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
{
    (void)depth;
    (void)index;
    hasn1_encode_parse_check_t *check=(hasn1_encode_parse_check_t *)usr;
    check->count++;
    check->ok=(check->ok && (hasn1_ber_type_tag_get(type)==HASN1_BER_TYPE_TAG_INTEGER) && (value->length==3));
}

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
                (void)usr;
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
                hrsa2048_public_key_t pubkey= {};
                hrsa2048_public_key_load_from_asn1_private_key(&pubkey,bin_pem,len);
                hrsa2048_private_key_t prikey= {};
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

    {
        printf("hcrypto asn1 encode test:start!\r\n");
        hasn1_ber_type_t type;
        memset(&type,0,sizeof(type));
        hasn1_ber_type_class_set(&type,HASN1_BER_TYPE_CLASS_UNIVERSAL);
        hasn1_ber_type_p_c_set(&type,HASN1_BER_TYPE_PRIMITIVE);
        hasn1_ber_type_tag_set(&type,HASN1_BER_TYPE_TAG_INTEGER);

        uint8_t integer_value[]= {0x01,0x02,0x03};
        hasn1_ber_value_t value= {integer_value,sizeof(integer_value)};
        uint8_t buffer[64]= {0};
        size_t query_length=hasn1_ber_encode(&type,&value,NULL,0);
        size_t encoded_length=hasn1_ber_encode(&type,&value,buffer,sizeof(buffer));
        bool same=(query_length==encoded_length) && (encoded_length==5)
                  && (buffer[0]==0x02) && (buffer[1]==0x03)
                  && (memcmp(&buffer[2],integer_value,sizeof(integer_value))==0);
        same=(same && (hasn1_ber_encode(&type,&value,buffer,encoded_length-1)==0));

        hasn1_encode_parse_check_t parse_check= {0,true};
        same=(same && hasn1_ber_parse(hasn1_encode_parse_check_callback,&parse_check,0,buffer,encoded_length));
        same=(same && parse_check.ok && (parse_check.count==1));

        hasn1_ber_length_t length;
        uint8_t length_buffer[16]= {0};
        length.length=127;
        same=(same && (hasn1_ber_encode_length(&length,length_buffer,sizeof(length_buffer))==1) && (length_buffer[0]==0x7F));
        length.length=128;
        same=(same && (hasn1_ber_encode_length(&length,length_buffer,sizeof(length_buffer))==2) && (length_buffer[0]==0x81) && (length_buffer[1]==0x80));
        length.length=255;
        same=(same && (hasn1_ber_encode_length(&length,length_buffer,sizeof(length_buffer))==2) && (length_buffer[0]==0x81) && (length_buffer[1]==0xFF));
        length.length=256;
        same=(same && (hasn1_ber_encode_length(&length,length_buffer,sizeof(length_buffer))==3) && (length_buffer[0]==0x82) && (length_buffer[1]==0x01) && (length_buffer[2]==0x00));
        length.length=65536;
        same=(same && (hasn1_ber_encode_length(&length,NULL,0)==4) && (hasn1_ber_encode_length(&length,length_buffer,sizeof(length_buffer))==4)
              && (length_buffer[0]==0x83) && (length_buffer[1]==0x01) && (length_buffer[2]==0x00) && (length_buffer[3]==0x00));
        same=(same && (hasn1_ber_encode_length(NULL,NULL,0)==1) && (hasn1_ber_encode_length(NULL,length_buffer,sizeof(length_buffer))==1) && (length_buffer[0]==0x80));

        hasn1_ber_type_p_c_set(&type,HASN1_BER_TYPE_CONSTRUCTED);
        hasn1_ber_type_tag_set(&type,HASN1_BER_TYPE_TAG_SEQUENCE);
        hasn1_ber_value_t sequence_value= {buffer,encoded_length};
        uint8_t sequence_buffer[64]= {0};
        size_t sequence_length=hasn1_ber_encode(&type,&sequence_value,sequence_buffer,sizeof(sequence_buffer));
        same=(same && (sequence_length==encoded_length+2)
              && (sequence_buffer[0]==0x30) && (sequence_buffer[1]==(uint8_t)encoded_length)
              && (memcmp(&sequence_buffer[2],buffer,encoded_length)==0));
        same=(same && (hasn1_ber_encode(&type,NULL,sequence_buffer,sizeof(sequence_buffer))==2)
              && (sequence_buffer[0]==0x30) && (sequence_buffer[1]==0x80));

        hasn1_ber_value_t empty_value= {NULL,0};
        same=(same && (hasn1_ber_encode(&type,&empty_value,sequence_buffer,sizeof(sequence_buffer))==2)
              && (sequence_buffer[0]==0x30) && (sequence_buffer[1]==0x00));

        printf("hcrypto asn1 encode test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
        printf("hcrypto asn1 encode test:end!\r\n");
    }

    {
        bool x509_strict=true;
        size_t skip_certs=99;
        static const uint8_t inhibit_valid[]={0x02,0x01,0x05};
        static const uint8_t inhibit_zero[]={0x02,0x01,0x00};
        static const uint8_t inhibit_negative[]={0x02,0x01,0x80};
        static const uint8_t inhibit_nonminimal[]={0x02,0x02,0x00,0x01};
        static const uint8_t inhibit_trailing[]={0x02,0x01,0x05,0x00};
        x509_strict=x509_strict && hasn1_x509_inhibit_any_policy_parse(inhibit_valid,sizeof(inhibit_valid),&skip_certs) && (skip_certs==5);
        x509_strict=x509_strict && hasn1_x509_inhibit_any_policy_parse(inhibit_zero,sizeof(inhibit_zero),&skip_certs) && (skip_certs==0);
        x509_strict=x509_strict && !hasn1_x509_inhibit_any_policy_parse(inhibit_negative,sizeof(inhibit_negative),&skip_certs);
        x509_strict=x509_strict && !hasn1_x509_inhibit_any_policy_parse(inhibit_nonminimal,sizeof(inhibit_nonminimal),&skip_certs);
        x509_strict=x509_strict && !hasn1_x509_inhibit_any_policy_parse(inhibit_trailing,sizeof(inhibit_trailing),&skip_certs);

        bool has_require=false,has_inhibit=false;
        size_t require_value=0,inhibit_value=0;
        static const uint8_t pc_valid[]={0x30,0x03,0x80,0x01,0x05};
        static const uint8_t pc_negative[]={0x30,0x03,0x80,0x01,0x80};
        static const uint8_t pc_nonminimal[]={0x30,0x04,0x80,0x02,0x00,0x01};
        static const uint8_t pc_constructed[]={0x30,0x05,0xA0,0x03,0x02,0x01,0x05};
        static const uint8_t pc_trailing[]={0x30,0x03,0x80,0x01,0x05,0x00};
        static const uint8_t pc_order[]={0x30,0x06,0x81,0x01,0x02,0x80,0x01,0x05};
        x509_strict=x509_strict && hasn1_x509_policy_constraints_parse(pc_valid,sizeof(pc_valid),&has_require,&require_value,&has_inhibit,&inhibit_value)
                      && has_require && (require_value==5) && !has_inhibit;
        x509_strict=x509_strict && !hasn1_x509_policy_constraints_parse(pc_negative,sizeof(pc_negative),&has_require,&require_value,&has_inhibit,&inhibit_value);
        x509_strict=x509_strict && !hasn1_x509_policy_constraints_parse(pc_nonminimal,sizeof(pc_nonminimal),&has_require,&require_value,&has_inhibit,&inhibit_value);
        x509_strict=x509_strict && !hasn1_x509_policy_constraints_parse(pc_constructed,sizeof(pc_constructed),&has_require,&require_value,&has_inhibit,&inhibit_value);
        x509_strict=x509_strict && !hasn1_x509_policy_constraints_parse(pc_trailing,sizeof(pc_trailing),&has_require,&require_value,&has_inhibit,&inhibit_value);
        x509_strict=x509_strict && !hasn1_x509_policy_constraints_parse(pc_order,sizeof(pc_order),&has_require,&require_value,&has_inhibit,&inhibit_value);
        printf("hcrypto asn1 x509 strict integer test: %s\r\n",x509_strict?"ok":"failed");
        if(!x509_strict)
        {
            ok=false;
        }
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hasn1_test(argc,argv);
}
