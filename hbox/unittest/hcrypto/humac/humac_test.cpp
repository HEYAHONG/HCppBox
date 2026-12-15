/*
 * hbox 单元测试
 * UMAC (RFC 4418) 已知答案测试。
 * 32/64/96位向量来源: RFC 4418 Appendix Test Vectors (AES-128)。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "hbox.h"

static bool humac_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

int humac_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    static const char key_string[]="abcdefghijklmnop";
    static const char nonce_string[]="bcdefghi";
    static const struct
    {
        char fill;
        size_t count;
        const char *tag32;
        const char *tag64;
        const char *tag96;
        const char *tag128;
    } vectors[]=
    {
        {0,0,"113145FB","6E155FAD26900BE1","32FEDB100C79AD58F07FF764","32FEDB100C79AD58F07FF7643CC60465"},
        {'a',3,"3B91D102","44B5CB542F220104","185E4FE905CBA7BD85E4C2DC","185E4FE905CBA7BD85E4C2DC3D117D8D"},
        {'a',1024,"599B350B","26BF2F5D60118BD9","7A54ABE04AF82D60FB298C3C","7A54ABE04AF82D60FB298C3CBD195BCB"},
        {'a',32768,"58DCF532","27F8EF643B0D118D","7B136BD911E4B734286EF2BE",NULL},
        {'a',1048576,"DB6364D1","A4477E87E9F55853","F8ACFA3AC31CFEEA047F7B11",NULL}
    };
    bool ok=true;
    humac_context_t ctx;
    ok=ok && (humac_set_key(&ctx,(const uint8_t *)key_string,HUMAC_KEY_SIZE)==0);
    for(size_t i=0; ok && i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        std::vector<uint8_t> message(vectors[i].count,vectors[i].fill);
        const uint8_t *msg=message.empty()?NULL:message.data();
        uint8_t expected32[4],expected64[8],expected96[12],expected128[16];
        uint8_t tag32[4],tag64[8],tag96[12],tag128[16];
        bool vector_ok=true;
        vector_ok=vector_ok && humac_test_hex(vectors[i].tag32,expected32,sizeof(expected32));
        vector_ok=vector_ok && humac_test_hex(vectors[i].tag64,expected64,sizeof(expected64));
        vector_ok=vector_ok && humac_test_hex(vectors[i].tag96,expected96,sizeof(expected96));
        vector_ok=vector_ok && (humac_generate(&ctx,(const uint8_t *)nonce_string,8,msg,message.size(),tag32,4)==0);
        vector_ok=vector_ok && (memcmp(tag32,expected32,sizeof(tag32))==0);
        vector_ok=vector_ok && (humac_generate(&ctx,(const uint8_t *)nonce_string,8,msg,message.size(),tag64,8)==0);
        vector_ok=vector_ok && (memcmp(tag64,expected64,sizeof(tag64))==0);
        vector_ok=vector_ok && (humac_generate(&ctx,(const uint8_t *)nonce_string,8,msg,message.size(),tag96,12)==0);
        vector_ok=vector_ok && (memcmp(tag96,expected96,sizeof(tag96))==0);
        vector_ok=vector_ok && (humac_verify(&ctx,(const uint8_t *)nonce_string,8,msg,message.size(),tag64,8)==0);
        vector_ok=vector_ok && (humac_generate(&ctx,(const uint8_t *)nonce_string,8,msg,message.size(),tag128,16)==0);
        vector_ok=vector_ok && (humac_verify(&ctx,(const uint8_t *)nonce_string,8,msg,message.size(),tag128,16)==0);
        if(vectors[i].tag128!=NULL)
        {
            vector_ok=vector_ok && humac_test_hex(vectors[i].tag128,expected128,sizeof(expected128));
            vector_ok=vector_ok && (memcmp(tag128,expected128,sizeof(expected128))==0);
        }
        printf("hcrypto umac vector %u (%u bytes): %s\r\n",(unsigned)i,(unsigned)message.size(),vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }

    {
        static const struct
        {
            size_t count;
            const char *tag32;
            const char *tag64;
            const char *tag96;
        } abc_vectors[]=
        {
            {1,"ABF3A3A0","D4D7B9F6BD4FBFCF","883C3D4B97A61976FFCF2323"},
            {500,"ABEB3C8B","D4CF26DDEFD5C01A","8824A260C53C66A36C9260A6"}
        };
        for(size_t v=0; v<(sizeof(abc_vectors)/sizeof(abc_vectors[0])); v++)
        {
            std::vector<uint8_t> msg;
            for(size_t i=0; i<abc_vectors[v].count; i++)
            {
                msg.push_back('a');
                msg.push_back('b');
                msg.push_back('c');
            }
            uint8_t expected32[4],expected64[8],expected96[12];
            uint8_t tag32[4],tag64[8],tag96[12];
            bool vector_ok=humac_test_hex(abc_vectors[v].tag32,expected32,sizeof(expected32));
            vector_ok=vector_ok && humac_test_hex(abc_vectors[v].tag64,expected64,sizeof(expected64));
            vector_ok=vector_ok && humac_test_hex(abc_vectors[v].tag96,expected96,sizeof(expected96));
            vector_ok=vector_ok && (humac_32((const uint8_t *)key_string,(const uint8_t *)nonce_string,8,msg.data(),msg.size(),tag32)==0);
            vector_ok=vector_ok && (memcmp(tag32,expected32,sizeof(tag32))==0);
            vector_ok=vector_ok && (humac_64((const uint8_t *)key_string,(const uint8_t *)nonce_string,8,msg.data(),msg.size(),tag64)==0);
            vector_ok=vector_ok && (memcmp(tag64,expected64,sizeof(tag64))==0);
            vector_ok=vector_ok && (humac_96((const uint8_t *)key_string,(const uint8_t *)nonce_string,8,msg.data(),msg.size(),tag96)==0);
            vector_ok=vector_ok && (memcmp(tag96,expected96,sizeof(tag96))==0);
            printf("hcrypto umac abc*%u: %s\r\n",(unsigned)abc_vectors[v].count,vector_ok?"ok":"failed");
            ok=ok && vector_ok;
        }
    }
    {
        /* RFC 4418 Errata 3507: 'a'*2^25 的更正向量(覆盖L2 128位POLY路径)。 */
        std::vector<uint8_t> msg(1u<<25,'a');
        uint8_t tag32[4],tag64[8],tag96[12],tag128[16];
        uint8_t expected32[4],expected64[8],expected96[12];
        bool vector_ok=humac_test_hex("85EE5CAE",expected32,sizeof(expected32));
        vector_ok=vector_ok && humac_test_hex("FACA46F856E9B45F",expected64,sizeof(expected64));
        vector_ok=vector_ok && humac_test_hex("A621C2457C0012E64F3FDAE9",expected96,sizeof(expected96));
        vector_ok=vector_ok && (humac_32((const uint8_t *)key_string,(const uint8_t *)nonce_string,8,msg.data(),msg.size(),tag32)==0);
        vector_ok=vector_ok && (memcmp(tag32,expected32,sizeof(tag32))==0);
        vector_ok=vector_ok && (humac_64((const uint8_t *)key_string,(const uint8_t *)nonce_string,8,msg.data(),msg.size(),tag64)==0);
        vector_ok=vector_ok && (memcmp(tag64,expected64,sizeof(tag64))==0);
        vector_ok=vector_ok && (humac_96((const uint8_t *)key_string,(const uint8_t *)nonce_string,8,msg.data(),msg.size(),tag96)==0);
        vector_ok=vector_ok && (memcmp(tag96,expected96,sizeof(tag96))==0);
        vector_ok=vector_ok && (humac_128((const uint8_t *)key_string,(const uint8_t *)nonce_string,8,msg.data(),msg.size(),tag128)==0);
        vector_ok=vector_ok && (humac_verify(&ctx,(const uint8_t *)nonce_string,8,msg.data(),msg.size(),tag128,16)==0);
        printf("hcrypto umac a*2^25 (L2 128-bit poly): %s\r\n",vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }
    {
        /* 独立Python RFC 4418参考实现生成的非8字节nonce向量（taglen=4/8/12/16）。 */
        static const struct
        {
            size_t nonce_length;
            const char *tag32;
            const char *tag64;
            const char *tag96;
            const char *tag128;
        } nonce_vectors[]=
        {
            {1,"FFE653BB","FFE653BB7787CF41","FFE653BB7787CF41AA860C88","FFE653BB7787CF41AA860C88D67FD8B7"},
            {16,"CC3A7DA5","792CEF4B8DB0590E","A487861E6081F3E635B43BAF","A487861E6081F3E635B43BAF1F7F9856"}
        };
        uint8_t nonce16[16];
        for(size_t i=0; i<16; i++)
        {
            nonce16[i]=(uint8_t)i;
        }
        const uint8_t message[]={'h','e','l','l','o'};
        for(size_t v=0; v<(sizeof(nonce_vectors)/sizeof(nonce_vectors[0])); v++)
        {
            uint8_t tag32[4],tag64[8],tag96[12],tag128[16];
            uint8_t expected32[4],expected64[8],expected96[12],expected128[16];
            const uint8_t *nonce=(nonce_vectors[v].nonce_length==1)?(const uint8_t *)"x":nonce16;
            bool vector_ok=humac_test_hex(nonce_vectors[v].tag32,expected32,sizeof(expected32));
            vector_ok=vector_ok && humac_test_hex(nonce_vectors[v].tag64,expected64,sizeof(expected64));
            vector_ok=vector_ok && humac_test_hex(nonce_vectors[v].tag96,expected96,sizeof(expected96));
            vector_ok=vector_ok && humac_test_hex(nonce_vectors[v].tag128,expected128,sizeof(expected128));
            vector_ok=vector_ok && (humac_generate(&ctx,nonce,nonce_vectors[v].nonce_length,message,sizeof(message),tag32,4)==0);
            vector_ok=vector_ok && (memcmp(tag32,expected32,sizeof(tag32))==0);
            vector_ok=vector_ok && (humac_generate(&ctx,nonce,nonce_vectors[v].nonce_length,message,sizeof(message),tag64,8)==0);
            vector_ok=vector_ok && (memcmp(tag64,expected64,sizeof(tag64))==0);
            vector_ok=vector_ok && (humac_generate(&ctx,nonce,nonce_vectors[v].nonce_length,message,sizeof(message),tag96,12)==0);
            vector_ok=vector_ok && (memcmp(tag96,expected96,sizeof(tag96))==0);
            vector_ok=vector_ok && (humac_generate(&ctx,nonce,nonce_vectors[v].nonce_length,message,sizeof(message),tag128,16)==0);
            vector_ok=vector_ok && (memcmp(tag128,expected128,sizeof(tag128))==0);
            printf("hcrypto umac nonce len %u: %s\r\n",(unsigned)nonce_vectors[v].nonce_length,vector_ok?"ok":"failed");
            ok=ok && vector_ok;
        }
    }
    {
        uint8_t key[16]={0};
        uint8_t nonce[8]={0};
        uint8_t message[33]={0};
        uint8_t tag[16];
        bool argument_ok=true;
        argument_ok=argument_ok && (humac_set_key(NULL,key,sizeof(key))!=0);
        argument_ok=argument_ok && (humac_set_key(&ctx,NULL,sizeof(key))!=0);
        argument_ok=argument_ok && (humac_set_key(&ctx,key,15)!=0);
        argument_ok=argument_ok && (humac_set_key(&ctx,key,17)!=0);
        argument_ok=argument_ok && (humac_set_key(&ctx,key,sizeof(key))==0);
        argument_ok=argument_ok && (humac_generate(NULL,nonce,8,message,3,tag,8)!=0);
        argument_ok=argument_ok && (humac_generate(&ctx,NULL,8,message,3,tag,8)!=0);
        argument_ok=argument_ok && (humac_generate(&ctx,nonce,0,message,3,tag,8)!=0);
        argument_ok=argument_ok && (humac_generate(&ctx,nonce,17,message,3,tag,8)!=0);
        argument_ok=argument_ok && (humac_generate(&ctx,nonce,8,NULL,3,tag,8)!=0);
        argument_ok=argument_ok && (humac_generate(&ctx,nonce,8,message,3,NULL,8)!=0);
        argument_ok=argument_ok && (humac_generate(&ctx,nonce,8,message,3,tag,0)!=0);
        argument_ok=argument_ok && (humac_generate(&ctx,nonce,8,message,3,tag,3)!=0);
        argument_ok=argument_ok && (humac_generate(&ctx,nonce,8,message,3,tag,8)==0);
        tag[0]^=1;
        argument_ok=argument_ok && (humac_verify(&ctx,nonce,8,message,3,tag,8)!=0);
        tag[0]^=1;
        argument_ok=argument_ok && (humac_verify(&ctx,nonce,8,message,3,tag,8)==0);
        argument_ok=argument_ok && (humac_verify(&ctx,nonce,8,message,3,NULL,8)!=0);
        /* 非字节对齐长度与大于16字节消息边界 */
        uint8_t long_message[2049];
        for(size_t i=0; i<sizeof(long_message); i++)
        {
            long_message[i]=(uint8_t)(i*7+3);
        }
        for(size_t length=0; length<=33; length++)
        {
            argument_ok=argument_ok && (humac_generate(&ctx,nonce,8,long_message,length,tag,16)==0);
            argument_ok=argument_ok && (humac_verify(&ctx,nonce,8,long_message,length,tag,16)==0);
        }
        argument_ok=argument_ok && (humac_128(key,nonce,8,long_message,sizeof(long_message),tag)==0);
        argument_ok=argument_ok && (humac_verify(&ctx,nonce,8,long_message,sizeof(long_message),tag,16)==0);
        printf("hcrypto umac argument/tamper: %s\r\n",argument_ok?"ok":"failed");
        ok=ok && argument_ok;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return humac_test(argc,argv);
}
