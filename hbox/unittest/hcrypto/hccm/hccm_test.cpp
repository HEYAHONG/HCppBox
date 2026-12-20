/*
 * hbox 单元测试
 * AES-CCM 参数校验与已知向量测试。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "hbox.h"

static bool hccm_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hccm_test_buffer_is_zero(const void *buffer,size_t length)
{
    const uint8_t *data=(const uint8_t *)buffer;
    for(size_t i=0; i<length; i++)
    {
        if(data[i]!=0)
        {
            return false;
        }
    }
    return true;
}

/*
 * 固定向量由OpenSSL 3.5 (cryptography 49.0)生成：
 *   key = 404142...4f, plaintext = 2021...3f, aad = 0001020304050607
 * 覆盖nonce长度7..13与tag长度4/6/8/10/12/14/16。
 */
static const uint8_t hccm_test_key[16]=
{
    0x40,0x41,0x42,0x43,0x44,0x45,0x46,0x47,
    0x48,0x49,0x4A,0x4B,0x4C,0x4D,0x4E,0x4F
};

static const uint8_t hccm_test_aad[8]=
{
    0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07
};

static const uint8_t hccm_test_plain[32]=
{
    0x20,0x21,0x22,0x23,0x24,0x25,0x26,0x27,
    0x28,0x29,0x2A,0x2B,0x2C,0x2D,0x2E,0x2F,
    0x30,0x31,0x32,0x33,0x34,0x35,0x36,0x37,
    0x38,0x39,0x3A,0x3B,0x3C,0x3D,0x3E,0x3F
};

static const struct
{
    size_t nonce_length;
    size_t tag_length;
    uint8_t nonce[13];
    uint8_t tag[16];
    uint8_t cipher[32];
} hccm_test_vectors[]=
{
    {7,4,{0x10,0x11,0x12,0x13,0x14,0x15,0x16},{0x2C,0x93,0xBE,0xC9},{0x71,0x62,0x01,0x5B,0xC0,0x51,0x95,0x1E,0x59,0x18,0xAE,0xAF,0x3C,0x11,0xF3,0xD4,0xAC,0x36,0x3F,0x8D,0x5B,0x6A,0xF3,0xD3,0x69,0x60,0x3B,0x04,0xF2,0x4C,0xAE,0x29}},
    {8,6,{0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17},{0x64,0x80,0x49,0xBF,0x3D,0x71},{0xD2,0xA1,0xF0,0xE0,0x51,0xEA,0x5F,0x62,0x08,0x1A,0x77,0x92,0x07,0x3D,0x59,0x3D,0x53,0xCE,0x02,0xAB,0x20,0xCD,0xB6,0x1B,0x67,0x82,0x43,0xBE,0xA0,0xAC,0x67,0x58}},
    {9,8,{0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18},{0x22,0xB3,0x9F,0x4F,0xDB,0x88,0xE0,0x81},{0x20,0xCE,0x44,0x44,0x18,0x29,0x29,0xE1,0x7C,0x61,0x37,0xC9,0x06,0x3F,0xA4,0x49,0x43,0xF0,0xBB,0xE3,0xD3,0xAC,0x46,0x4C,0x96,0x14,0xCD,0x5F,0xFB,0xB0,0x7B,0xE9}},
    {10,10,{0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19},{0x16,0xE0,0x8F,0xA3,0x62,0x6C,0x41,0x73,0x30,0xA4},{0x36,0xA3,0x2F,0xBD,0x7C,0x2C,0xE0,0x49,0x52,0xAC,0xB0,0x4D,0x94,0xED,0x12,0xBD,0x32,0x8E,0x00,0x88,0x76,0x2E,0x51,0x85,0x6C,0x63,0x71,0xA1,0x88,0x7C,0x2A,0x1C}},
    {11,12,{0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19,0x1A},{0x53,0x29,0xE3,0xF2,0x5E,0xC4,0x04,0x7D,0x31,0x61,0x64,0x3D},{0xD6,0xD2,0x8B,0x1B,0x24,0xB8,0x5B,0x4F,0xFB,0xE0,0x99,0x88,0x09,0xDA,0xB6,0x2E,0x35,0x42,0x8A,0x3C,0xCA,0x41,0xBD,0xC8,0x80,0xD8,0x00,0x04,0xB0,0x3A,0x18,0xE3}},
    {12,14,{0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19,0x1A,0x1B},{0xFD,0xAD,0x22,0x49,0x15,0xEA,0x66,0x51,0x74,0x90,0x0F,0x84,0x02,0x64},{0xE3,0xB2,0x01,0xA9,0xF5,0xB7,0x1A,0x7A,0x9B,0x1C,0xEA,0xEC,0xCD,0x97,0xE7,0x0B,0x61,0x76,0xAA,0xD9,0xA4,0x42,0x8A,0xA5,0x54,0x1B,0xD1,0xD4,0x16,0xFA,0x0C,0xE3}},
    {13,16,{0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19,0x1A,0x1B,0x1C},{0xDF,0xCF,0xDB,0x96,0xE9,0x00,0x35,0x76,0x28,0x7B,0xAE,0x82,0x6A,0x2D,0xE7,0x99},{0x69,0x91,0x5D,0xAD,0x1E,0x84,0xC6,0x37,0x6A,0x68,0xC2,0x96,0x7E,0x4D,0xAB,0x61,0x5A,0xE0,0xFD,0x1F,0xAE,0xC4,0x4C,0xC4,0x84,0x82,0x85,0x29,0x46,0x3C,0xCF,0x72}}
};

static bool hccm_test_kat_one(size_t i)
{
    hccm_context_t ctx;
    bool match=(hccm_set_key(&ctx,hccm_test_key,128,hccm_test_vectors[i].tag_length)==0);
    uint8_t cipher[sizeof(hccm_test_plain)]={0};
    uint8_t tag[16]={0};
    match=match && hccm_encrypt(&ctx,hccm_test_vectors[i].nonce,hccm_test_vectors[i].nonce_length,hccm_test_aad,sizeof(hccm_test_aad),hccm_test_plain,sizeof(hccm_test_plain),cipher,tag);
    match=match && (memcmp(cipher,hccm_test_vectors[i].cipher,sizeof(hccm_test_plain))==0)
          && (memcmp(tag,hccm_test_vectors[i].tag,hccm_test_vectors[i].tag_length)==0);
    uint8_t plain[sizeof(hccm_test_plain)]={0};
    match=match && hccm_decrypt(&ctx,hccm_test_vectors[i].nonce,hccm_test_vectors[i].nonce_length,hccm_test_aad,sizeof(hccm_test_aad),cipher,sizeof(cipher),hccm_test_vectors[i].tag,plain);
    match=match && (memcmp(plain,hccm_test_plain,sizeof(hccm_test_plain))==0);
    printf("hcrypto ccm kat nonce=%d tag=%d: %s\r\n",(int)hccm_test_vectors[i].nonce_length,(int)hccm_test_vectors[i].tag_length,match?"ok":"failed");
    return match;
}

static bool hccm_test_kat(void)
{
    bool ok=true;
    for(size_t i=0; i<(sizeof(hccm_test_vectors)/sizeof(hccm_test_vectors[0])); i++)
    {
        ok=hccm_test_kat_one(i) && ok;
    }
    return ok;
}

/*
 * nonce长度为8..11时l为7..4，长度上限计算在32位平台上不能越过size_t位宽。
 */
static bool hccm_test_nonce_8_11_kat(void)
{
    bool ok=true;
    for(size_t i=0; i<(sizeof(hccm_test_vectors)/sizeof(hccm_test_vectors[0])); i++)
    {
        if((hccm_test_vectors[i].nonce_length>=8) && (hccm_test_vectors[i].nonce_length<=11))
        {
            ok=hccm_test_kat_one(i) && ok;
        }
    }
    return ok;
}

static bool hccm_test_cavs_decrypt(void)
{
    uint8_t key[16];
    uint8_t nonce[7];
    uint8_t plain_expected[24];
    uint8_t cipher[24];
    uint8_t tag[4];
    bool data_ok=hccm_test_hex("19ebfde2d5468ba0a3031bde629b11fd",key,sizeof(key))
                 && hccm_test_hex("5a8aa485c316e9",nonce,sizeof(nonce))
                 && hccm_test_hex("3796cf51b8726652a4204733b8fbb047cf00fb91a9837e22",plain_expected,sizeof(plain_expected))
                 && hccm_test_hex("a90e8ea44085ced791b2fdb7fd44b5cf0bd7d27718029bb7",cipher,sizeof(cipher))
                 && hccm_test_hex("03e1fa6b",tag,sizeof(tag));
    hccm_context_t ctx;
    uint8_t plain[sizeof(plain_expected)]={0};
    bool ok=data_ok && (hccm_set_key(&ctx,key,128,sizeof(tag))==0)
            && hccm_decrypt(&ctx,nonce,sizeof(nonce),NULL,0,cipher,sizeof(cipher),tag,plain)
            && (memcmp(plain,plain_expected,sizeof(plain))==0);
    printf("hcrypto ccm cavs decrypt: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hccm_test_aad_long_kat(void)
{
    /*
     * AAD >= 0xFF00 时按RFC 3610使用 0xFF 0xFE + 4字节长度编码。
     * 向量由OpenSSL 3.5.5生成：key=4041...4f, nonce=1011...1c,
     * plaintext=2021...3f, aad[i]=i&0xff, tag=16。
     */
    static const uint8_t expect_cipher[sizeof(hccm_test_plain)]=
    {
        0x69,0x91,0x5D,0xAD,0x1E,0x84,0xC6,0x37,0x6A,0x68,0xC2,0x96,0x7E,0x4D,0xAB,0x61,
        0x5A,0xE0,0xFD,0x1F,0xAE,0xC4,0x4C,0xC4,0x84,0x82,0x85,0x29,0x46,0x3C,0xCF,0x72
    };
    static const struct
    {
        size_t aad_length;
        uint8_t tag[16];
    } vectors[]=
    {
        {0xFF00,{0x6E,0xC4,0x4A,0x5F,0xF0,0xA0,0x03,0x1D,0xAC,0xB6,0xFB,0x00,0x19,0xE0,0x9D,0xFE}},
        {0xFFFF,{0x32,0x87,0x44,0x5B,0x23,0x44,0x53,0xC2,0xA3,0xF9,0xFE,0x2F,0xF0,0x81,0xA7,0xF5}},
    };
    uint8_t nonce[13];
    for(size_t i=0; i<sizeof(nonce); i++)
    {
        nonce[i]=(uint8_t)(0x10+i);
    }
    hccm_context_t ctx;
    bool ok=(hccm_set_key(&ctx,hccm_test_key,128,16)==0);
    for(size_t v=0; (v<(sizeof(vectors)/sizeof(vectors[0]))) && ok; v++)
    {
        std::vector<uint8_t> aad(vectors[v].aad_length);
        for(size_t i=0; i<aad.size(); i++)
        {
            aad[i]=(uint8_t)i;
        }
        uint8_t cipher[sizeof(hccm_test_plain)]={0};
        uint8_t tag[16]={0};
        bool match=hccm_encrypt(&ctx,nonce,sizeof(nonce),aad.data(),aad.size(),hccm_test_plain,sizeof(hccm_test_plain),cipher,tag);
        match=match && (memcmp(cipher,expect_cipher,sizeof(expect_cipher))==0)
              && (memcmp(tag,vectors[v].tag,sizeof(vectors[v].tag))==0);
        uint8_t plain[sizeof(hccm_test_plain)]={0};
        match=match && hccm_decrypt(&ctx,nonce,sizeof(nonce),aad.data(),aad.size(),cipher,sizeof(cipher),vectors[v].tag,plain)
              && (memcmp(plain,hccm_test_plain,sizeof(hccm_test_plain))==0);
        printf("hcrypto ccm aad=%d kat: %s\r\n",(int)vectors[v].aad_length,match?"ok":"failed");
        ok=match&&ok;
    }
    return ok;
}

static bool hccm_test_limits(void)
{
    bool ok=true;
    hccm_context_t ctx;
    uint8_t nonce[12];
    uint8_t pt[16];
    uint8_t out[16];
    uint8_t tag[16];
    memset(nonce,0x11,sizeof(nonce));
    memset(pt,0x22,sizeof(pt));
    memset(out,0,sizeof(out));
    memset(tag,0,sizeof(tag));
    ok=(ok && (hccm_set_key(&ctx,hccm_test_key,128,16)==0));

    /* 非法密钥参数后上下文被清零，后续运算失败且输出清零。 */
    {
        hccm_context_t bad;
        memset(&bad,0xAA,sizeof(bad));
        bool bad_bits=(hccm_set_key(&bad,hccm_test_key,100,16)!=0) && hccm_test_buffer_is_zero(&bad,sizeof(bad));
        memset(&bad,0xAA,sizeof(bad));
        bool bad_tag=(hccm_set_key(&bad,hccm_test_key,128,3)!=0) && hccm_test_buffer_is_zero(&bad,sizeof(bad));
        memset(&bad,0xAA,sizeof(bad));
        bool bad_key=(hccm_set_key(&bad,NULL,128,16)!=0) && hccm_test_buffer_is_zero(&bad,sizeof(bad));
        bool set_key_ok=bad_bits && bad_tag && bad_key;
        hccm_context_t zero_ctx;
        memset(&zero_ctx,0,sizeof(zero_ctx));
        memset(out,0xAA,sizeof(out));
        bool zero_encrypt=!hccm_encrypt(&zero_ctx,nonce,sizeof(nonce),NULL,0,pt,sizeof(pt),out,tag)
                          && hccm_test_buffer_is_zero(out,sizeof(out));
        memset(out,0xAA,sizeof(out));
        bool zero_decrypt=!hccm_decrypt(&zero_ctx,nonce,sizeof(nonce),NULL,0,out,sizeof(out),tag,out)
                          && hccm_test_buffer_is_zero(out,sizeof(out));
        memset(&bad,0xAA,sizeof(bad));
        bool cleared_bits=(hccm_set_key(&bad,hccm_test_key,100,16)!=0);
        memset(out,0xAA,sizeof(out));
        bool after_encrypt=cleared_bits && !hccm_encrypt(&bad,nonce,sizeof(nonce),NULL,0,pt,sizeof(pt),out,tag)
                           && hccm_test_buffer_is_zero(out,sizeof(out));
        memset(out,0xAA,sizeof(out));
        bool after_decrypt=cleared_bits && !hccm_decrypt(&bad,nonce,sizeof(nonce),NULL,0,out,sizeof(out),tag,out)
                           && hccm_test_buffer_is_zero(out,sizeof(out));
        bool rekey=cleared_bits && (hccm_set_key(&bad,hccm_test_key,128,16)==0)
                   && hccm_encrypt(&bad,nonce,sizeof(nonce),NULL,0,pt,sizeof(pt),out,tag)
                   && hccm_decrypt(&bad,nonce,sizeof(nonce),NULL,0,out,sizeof(out),tag,out);
        bool state_ok=zero_encrypt && zero_decrypt && after_encrypt && after_decrypt && rekey;
        printf("hcrypto ccm set_key failure clears context: %s state=%s\r\n",set_key_ok?"ok":"failed",state_ok?"ok":"failed");
        ok=(ok && set_key_ok && state_ok);
    }

    std::vector<uint8_t> aad_ok(65535);
    std::vector<uint8_t> aad_4byte(65536);
    for(size_t i=0; i<aad_ok.size(); i++)
    {
        aad_ok[i]=(uint8_t)(i*7+1);
    }
    for(size_t i=0; i<aad_4byte.size(); i++)
    {
        aad_4byte[i]=(uint8_t)(i*11+3);
    }
    bool aad_ok_result=hccm_encrypt(&ctx,nonce,sizeof(nonce),aad_ok.data(),aad_ok.size(),NULL,0,NULL,tag);
    bool aad_max_decrypt=hccm_decrypt(&ctx,nonce,sizeof(nonce),aad_ok.data(),aad_ok.size(),NULL,0,tag,NULL);
    bool aad_4byte_result=hccm_encrypt(&ctx,nonce,sizeof(nonce),aad_4byte.data(),aad_4byte.size(),NULL,0,NULL,tag);
    bool aad_4byte_decrypt=hccm_decrypt(&ctx,nonce,sizeof(nonce),aad_4byte.data(),aad_4byte.size(),NULL,0,tag,NULL);
    bool aad_overflow_reject=true;
#if SIZE_MAX > 0xFFFFFFFFu
    static const uint8_t aad_dummy=0;
    aad_overflow_reject=!hccm_encrypt(&ctx,nonce,sizeof(nonce),&aad_dummy,(size_t)0xFFFFFFFFu+1,NULL,0,NULL,tag);
#endif
    printf("hcrypto ccm aad limit: 65535=%s 65536=%s overflow-reject=%s\r\n",
           (aad_ok_result && aad_max_decrypt)?"ok":"failed",
           (aad_4byte_result && aad_4byte_decrypt)?"ok":"failed",
           aad_overflow_reject?"ok":"failed");
    ok=(ok && aad_ok_result && aad_max_decrypt && aad_4byte_result && aad_4byte_decrypt && aad_overflow_reject);

    bool null_ok=true;
    null_ok=null_ok && !hccm_encrypt(&ctx,nonce,sizeof(nonce),NULL,0,NULL,sizeof(pt),out,tag);
    null_ok=null_ok && !hccm_encrypt(&ctx,nonce,sizeof(nonce),NULL,0,pt,sizeof(pt),NULL,tag);
    null_ok=null_ok && !hccm_decrypt(&ctx,nonce,sizeof(nonce),NULL,0,NULL,sizeof(pt),tag,out);
    null_ok=null_ok && !hccm_decrypt(&ctx,nonce,sizeof(nonce),NULL,0,pt,sizeof(pt),tag,NULL);
    printf("hcrypto ccm null in/out: %s\r\n",null_ok?"ok":"failed");
    ok=(ok && null_ok);

    bool tag_ok=false;
    if(hccm_encrypt(&ctx,nonce,sizeof(nonce),NULL,0,pt,sizeof(pt),out,tag))
    {
        tag[0]^=0x01;
        memset(out,0xAA,sizeof(out));
        bool decrypt_ok=hccm_decrypt(&ctx,nonce,sizeof(nonce),NULL,0,out,sizeof(out),tag,out);
        bool zeroed=true;
        for(size_t i=0; i<sizeof(out); i++)
        {
            if(out[i]!=0)
            {
                zeroed=false;
            }
        }
        tag_ok=(!decrypt_ok) && zeroed;
    }
    printf("hcrypto ccm tag tamper: %s\r\n",tag_ok?"ok":"failed");
    ok=(ok && tag_ok);

    return ok;
}

int hccm_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && hccm_test_kat());
    ok=(ok && hccm_test_nonce_8_11_kat());
    ok=(ok && hccm_test_aad_long_kat());
    ok=(ok && hccm_test_cavs_decrypt());
    ok=(ok && hccm_test_limits());
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hccm_test(argc,argv);
}
