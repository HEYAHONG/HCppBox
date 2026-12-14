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

static bool heddsa_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool heddsa_test_rfc8032(void)
{
    uint8_t secret[32];
    uint8_t public_key[32];
    uint8_t expected_public_key[32];
    uint8_t signature[64];
    uint8_t expected_signature[64];
    uint8_t message[1]={0};
    bool data_ok=heddsa_test_hex("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60",secret,sizeof(secret))
                 && heddsa_test_hex("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a",expected_public_key,sizeof(expected_public_key))
                 && heddsa_test_hex("e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b",expected_signature,sizeof(expected_signature));
    bool ok=data_ok;
    if(data_ok)
    {
        hed25519_edsign_sec_to_pub(NULL,public_key,secret);
        ok=ok && (memcmp(public_key,expected_public_key,sizeof(public_key))==0);
        hed25519_edsign_sign(signature,NULL,public_key,secret,message,0);
        ok=ok && (memcmp(signature,expected_signature,sizeof(signature))==0);
        hed25519_edsign_verify_state_t verify= {0};
        hed25519_edsign_verify_init(&verify,NULL,signature,public_key);
        hed25519_edsign_verify_add(&verify,message,0);
        ok=ok && hed25519_edsign_verify(&verify,signature,public_key);
    }
    printf("hcrypto ed25519 rfc8032 test1: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool heddsa_test_noncanonical(void)
{
    /*
     * RFC 8032 Test 1 公钥、签名；L = 2^252 + 27742317777372353535851937790883648493。
     */
    static const uint8_t order[32]=
    {
        0xed,0xd3,0xf5,0x5c,0x1a,0x63,0x12,0x58,
        0xd6,0x9c,0xf7,0xa2,0xde,0xf9,0xde,0x14,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x10
    };
    static const uint8_t field_p[32]=
    {
        0xed,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
        0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
        0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
        0xff,0xff,0xff,0xff,0xff,0xff,0xff,0x7f
    };
    uint8_t public_key[32];
    uint8_t signature[64];
    uint8_t message[1]={0};
    bool data_ok=heddsa_test_hex("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a",public_key,sizeof(public_key))
                 && heddsa_test_hex("e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b",signature,sizeof(signature));
    bool ok=data_ok;
    if(data_ok)
    {
        uint8_t modified_s[64];
        memcpy(modified_s,signature,sizeof(signature));
        uint32_t carry=0;
        for(size_t i=0; i<32; i++)
        {
            uint32_t value=(uint32_t)modified_s[32+i]+order[i]+carry;
            modified_s[32+i]=(uint8_t)value;
            carry=value>>8;
        }
        hed25519_edsign_verify_state_t verify= {0};
        hed25519_edsign_verify_init(&verify,NULL,modified_s,public_key);
        hed25519_edsign_verify_add(&verify,message,0);
        bool s_plus_l=hed25519_edsign_verify(&verify,modified_s,public_key);
        ok=ok && !s_plus_l;

        uint8_t invalid_public_key[32];
        memcpy(invalid_public_key,field_p,sizeof(invalid_public_key));
        hed25519_edsign_verify_state_t verify_p= {0};
        hed25519_edsign_verify_init(&verify_p,NULL,signature,invalid_public_key);
        hed25519_edsign_verify_add(&verify_p,message,0);
        bool y_equal_p=hed25519_edsign_verify(&verify_p,signature,invalid_public_key);
        ok=ok && !y_equal_p;

        invalid_public_key[0]=0xee;
        hed25519_edsign_verify_state_t verify_p1= {0};
        hed25519_edsign_verify_init(&verify_p1,NULL,signature,invalid_public_key);
        hed25519_edsign_verify_add(&verify_p1,message,0);
        bool y_above_p=hed25519_edsign_verify(&verify_p1,signature,invalid_public_key);
        ok=ok && !y_above_p;
        printf("hcrypto ed25519 noncanonical: S+L=%s y=p=%s y>p=%s\r\n",
               (!s_plus_l)?"ok":"failed",(!y_equal_p)?"ok":"failed",(!y_above_p)?"ok":"failed");
    }
    else
    {
        printf("hcrypto ed25519 noncanonical: data parse failed\r\n");
    }
    return ok;
}

static bool heddsa_test_ctx_kat(const char *secret_hex,const char *public_hex,const char *message_hex,const char *context_hex,const char *signature_hex)
{
    uint8_t secret[32];
    uint8_t public_key[32];
    uint8_t expected_public_key[32];
    uint8_t message[64];
    uint8_t context[HED25519_EDSIGN_CONTEXT_MAX_SIZE];
    uint8_t expected_signature[64];
    uint8_t signature[64]= {0};
    uint8_t wrong_context[HED25519_EDSIGN_CONTEXT_MAX_SIZE];
    size_t wrong_context_length=0;
    size_t message_length=strlen(message_hex)/2;
    size_t context_length=strlen(context_hex)/2;
    bool match=(message_length<=sizeof(message))
               && (context_length<=sizeof(context))
               && heddsa_test_hex(secret_hex,secret,sizeof(secret))
               && heddsa_test_hex(public_hex,expected_public_key,sizeof(expected_public_key))
               && heddsa_test_hex(message_hex,message,message_length)
               && heddsa_test_hex(context_hex,context,context_length)
               && heddsa_test_hex(signature_hex,expected_signature,sizeof(expected_signature));
    if(match)
    {
        memcpy(wrong_context,context,context_length);
        wrong_context_length=context_length;
        if(context_length>0)
        {
            wrong_context[0]^=0x01;
        }
        else
        {
            wrong_context[0]=0x01;
            wrong_context_length=1;
        }
        hed25519_edsign_sec_to_pub(NULL,public_key,secret);
        match=(memcmp(public_key,expected_public_key,sizeof(public_key))==0);
        match=match && hed25519_edsign_sign_ctx(signature,NULL,public_key,secret,message,message_length,context,context_length);
        match=match && (memcmp(signature,expected_signature,sizeof(signature))==0);
    }
    if(match)
    {
        match=hed25519_edsign_verify_ctx(NULL,expected_signature,expected_public_key,message,message_length,context,context_length);
    }
    if(match)
    {
        match=!hed25519_edsign_verify_ctx(NULL,expected_signature,expected_public_key,message,message_length,wrong_context,wrong_context_length);
    }
    if(match)
    {
        match=!hed25519_edsign_verify_ph(NULL,expected_signature,expected_public_key,message,message_length,context,context_length);
    }
    printf("hcrypto ed25519ctx kat (%d/%d): %s\r\n",(int)message_length,(int)context_length,match?"ok":"failed");
    return match;
}

static bool heddsa_test_ph_kat(void)
{
    uint8_t secret[32];
    uint8_t public_key[32];
    uint8_t expected_public_key[32];
    uint8_t message[3];
    uint8_t expected_signature[64];
    uint8_t signature[64]= {0};
    bool match=heddsa_test_hex("833fe62409237b9d62ec77587520911e9a759cec1d19755b7da901b96dca3d42",secret,sizeof(secret))
               && heddsa_test_hex("ec172b93ad5e563bf4932c70e1245034c35467ef2efd4d64ebf819683467e2bf",expected_public_key,sizeof(expected_public_key))
               && heddsa_test_hex("616263",message,sizeof(message))
               && heddsa_test_hex("98a70222f0b8121aa9d30f813d683f809e462b469c7ff87639499bb94e6dae4131f85042463c2a355a2003d062adf5aaa10b8c61e636062aaad11c2a26083406",expected_signature,sizeof(expected_signature));
    if(match)
    {
        hed25519_edsign_sec_to_pub(NULL,public_key,secret);
        match=(memcmp(public_key,expected_public_key,sizeof(public_key))==0);
        match=match && hed25519_edsign_sign_ph(signature,NULL,public_key,secret,message,sizeof(message),NULL,0);
        match=match && (memcmp(signature,expected_signature,sizeof(signature))==0);
        match=match && hed25519_edsign_verify_ph(NULL,expected_signature,expected_public_key,message,sizeof(message),NULL,0);
        match=match && !hed25519_edsign_verify_ph(NULL,expected_signature,expected_public_key,message,sizeof(message),(const uint8_t *)"foo",3);
        match=match && !hed25519_edsign_verify_ctx(NULL,expected_signature,expected_public_key,message,sizeof(message),NULL,0);
    }
    printf("hcrypto ed25519ph kat: %s\r\n",match?"ok":"failed");
    return match;
}

static bool heddsa_test_ctx_ph_roundtrip(void)
{
    uint8_t secret[32];
    uint8_t public_key[32];
    uint8_t message[64];
    uint8_t signature[64];
    static const uint8_t context[]= {0x01,0x02,0x03,0x04};
    static const uint8_t other_context[]= {0x01,0x02,0x03,0x05};
    bool match=hed25519_edsign_sec_generate_ex(secret);
    if(match)
    {
        hgetrandom(message,sizeof(message),0);
        hed25519_edsign_sec_to_pub(NULL,public_key,secret);
        match=hed25519_edsign_sign_ctx(signature,NULL,public_key,secret,message,sizeof(message),context,sizeof(context))
              && hed25519_edsign_verify_ctx(NULL,signature,public_key,message,sizeof(message),context,sizeof(context))
              && !hed25519_edsign_verify_ctx(NULL,signature,public_key,message,sizeof(message),other_context,sizeof(other_context))
              && !hed25519_edsign_verify_ctx(NULL,signature,public_key,message,sizeof(message),NULL,0)
              && !hed25519_edsign_verify_ph(NULL,signature,public_key,message,sizeof(message),context,sizeof(context));
    }
    if(match)
    {
        match=hed25519_edsign_sign_ph(signature,NULL,public_key,secret,message,sizeof(message),context,sizeof(context))
              && hed25519_edsign_verify_ph(NULL,signature,public_key,message,sizeof(message),context,sizeof(context))
              && !hed25519_edsign_verify_ph(NULL,signature,public_key,message,sizeof(message),other_context,sizeof(other_context))
              && !hed25519_edsign_verify_ph(NULL,signature,public_key,message,sizeof(message),NULL,0)
              && !hed25519_edsign_verify_ctx(NULL,signature,public_key,message,sizeof(message),context,sizeof(context));
    }
    if(match)
    {
        /*
         * 空上下文的Ed25519ctx仍使用dom2，因此与纯Ed25519签名不同，
         * 且两者不能互相验证。
         */
        uint8_t plain_signature[64];
        uint8_t ctx_signature[64];
        message[0]^=0x01;
        hed25519_edsign_sign(plain_signature,NULL,public_key,secret,message,sizeof(message));
        match=hed25519_edsign_sign_ctx(ctx_signature,NULL,public_key,secret,message,sizeof(message),NULL,0)
              && (memcmp(plain_signature,ctx_signature,sizeof(plain_signature))!=0)
              && hed25519_edsign_verify_ctx(NULL,ctx_signature,public_key,message,sizeof(message),NULL,0)
              && !hed25519_edsign_verify_ctx(NULL,plain_signature,public_key,message,sizeof(message),NULL,0);
    }
    if(match)
    {
        /*
         * 空消息的预哈希路径。
         */
        match=hed25519_edsign_sign_ph(signature,NULL,public_key,secret,NULL,0,NULL,0)
              && hed25519_edsign_verify_ph(NULL,signature,public_key,NULL,0,NULL,0);
    }
    if(match)
    {
        /*
         * 最大长度上下文。
         */
        uint8_t max_context[HED25519_EDSIGN_CONTEXT_MAX_SIZE];
        for(size_t i=0; i<sizeof(max_context); i++)
        {
            max_context[i]=(uint8_t)i;
        }
        match=hed25519_edsign_sign_ctx(signature,NULL,public_key,secret,message,sizeof(message),max_context,sizeof(max_context))
              && hed25519_edsign_verify_ctx(NULL,signature,public_key,message,sizeof(message),max_context,sizeof(max_context));
    }
    printf("hcrypto ed25519ctx/ph roundtrip: %s\r\n",match?"ok":"failed");
    return match;
}

static bool heddsa_test_ctx_empty_context(void)
{
    /*
     * Ed25519ctx空context固定向量：密钥与消息取自RFC 8032 §7.2测试向量，
     * context为空。签名由RFC 8032附录A参考实现独立生成：
     * dom2 = "SigEd25519 no Ed25519 collisions" || 0x00 || 0x00。
     * 该值与同密钥、同消息的纯Ed25519签名不同。
     */
    uint8_t secret[32];
    uint8_t public_key[32];
    uint8_t expected_public_key[32];
    uint8_t message[16];
    uint8_t expected_signature[64];
    uint8_t plain_signature[64];
    uint8_t ctx_signature[64];
    bool match=heddsa_test_hex("0305334e381af78f141cb666f6199f57bc3495335a256a95bd2a55bf546663f6",secret,sizeof(secret))
               && heddsa_test_hex("dfc9425e4f968f7f0c29f0259cf5f9aed6851c2bb4ad8bfb860cfee0ab248292",expected_public_key,sizeof(expected_public_key))
               && heddsa_test_hex("f726936d19c800494e3fdaff20b276a8",message,sizeof(message))
               && heddsa_test_hex("cc5e63a27e94afd3418338d2486fa92af9917c2d989e06e50277721c343818b42196bc292e68f34d859bbead179f54542d4b04dcfbfa4a684e3950fb1ccd8d0d",expected_signature,sizeof(expected_signature));
    if(match)
    {
        hed25519_edsign_sec_to_pub(NULL,public_key,secret);
        match=(memcmp(public_key,expected_public_key,sizeof(public_key))==0);

        /* 空context(含NULL,0)仍使用dom2，签名与固定向量一致 */
        match=match && hed25519_edsign_sign_ctx(ctx_signature,NULL,public_key,secret,message,sizeof(message),NULL,0)
              && (memcmp(ctx_signature,expected_signature,sizeof(expected_signature))==0);
        match=match && hed25519_edsign_verify_ctx(NULL,expected_signature,public_key,message,sizeof(message),NULL,0);

        /* 纯Ed25519签名与之不同，且verify_ctx(NULL,0)必须拒绝纯Ed25519签名 */
        hed25519_edsign_sign(plain_signature,NULL,public_key,secret,message,sizeof(message));
        match=match && (memcmp(plain_signature,expected_signature,sizeof(expected_signature))!=0);
        match=match && !hed25519_edsign_verify_ctx(NULL,plain_signature,public_key,message,sizeof(message),NULL,0);

        /* 纯Ed25519验签必须拒绝空context的Ed25519ctx签名 */
        hed25519_edsign_verify_state_t verify= {0};
        hed25519_edsign_verify_init(&verify,NULL,expected_signature,public_key);
        hed25519_edsign_verify_add(&verify,message,sizeof(message));
        match=match && !hed25519_edsign_verify(&verify,expected_signature,public_key);

        /* Ed25519ph使用phflag=1，必须拒绝Ed25519ctx签名 */
        match=match && !hed25519_edsign_verify_ph(NULL,expected_signature,public_key,message,sizeof(message),NULL,0);
    }
    printf("hcrypto ed25519ctx empty context: %s\r\n",match?"ok":"failed");
    return match;
}

static bool heddsa_test_ctx_ph_parameters(void)
{
    uint8_t signature[64];
    uint8_t public_key[32]= {0};
    uint8_t secret[32]= {0};
    uint8_t message[1]= {0};
    uint8_t context[256]= {0};
    bool reject=!hed25519_edsign_sign_ctx(signature,NULL,public_key,secret,message,sizeof(message),context,sizeof(context))
                && !hed25519_edsign_sign_ph(signature,NULL,public_key,secret,message,sizeof(message),context,sizeof(context))
                && !hed25519_edsign_sign_ctx(signature,NULL,public_key,secret,NULL,1,NULL,0)
                && !hed25519_edsign_sign_ctx(NULL,NULL,public_key,secret,message,sizeof(message),NULL,0)
                && !hed25519_edsign_sign_ctx(signature,NULL,NULL,secret,message,sizeof(message),NULL,0)
                && !hed25519_edsign_sign_ph(signature,NULL,public_key,NULL,message,sizeof(message),NULL,0)
                && !hed25519_edsign_verify_ctx(NULL,signature,public_key,message,sizeof(message),context,sizeof(context))
                && !hed25519_edsign_verify_ph(NULL,signature,public_key,message,sizeof(message),context,sizeof(context))
                && !hed25519_edsign_verify_ctx(NULL,NULL,public_key,message,sizeof(message),NULL,0)
                && !hed25519_edsign_verify_ctx(NULL,signature,NULL,message,sizeof(message),NULL,0)
                && !hed25519_edsign_verify_ctx(NULL,signature,public_key,NULL,1,NULL,0);
    printf("hcrypto ed25519ctx/ph parameters: %s\r\n",reject?"ok":"failed");
    return reject;
}

int heddsa_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && heddsa_test_rfc8032());
    ok=(ok && heddsa_test_noncanonical());
    ok=(ok && heddsa_test_ctx_kat("0305334e381af78f141cb666f6199f57bc3495335a256a95bd2a55bf546663f6","dfc9425e4f968f7f0c29f0259cf5f9aed6851c2bb4ad8bfb860cfee0ab248292","f726936d19c800494e3fdaff20b276a8","666f6f","55a4cc2f70a54e04288c5f4cd1e45a7bb520b36292911876cada7323198dd87a8b36950b95130022907a7fb7c4e9b2d5f6cca685a587b4b21f4b888e4e7edb0d"));
    ok=(ok && heddsa_test_ctx_kat("0305334e381af78f141cb666f6199f57bc3495335a256a95bd2a55bf546663f6","dfc9425e4f968f7f0c29f0259cf5f9aed6851c2bb4ad8bfb860cfee0ab248292","f726936d19c800494e3fdaff20b276a8","626172","fc60d5872fc46b3aa69f8b5b4351d5808f92bcc044606db097abab6dbcb1aee3216c48e8b3b66431b5b186d1d28f8ee15a5ca2df6668346291c2043d4eb3e90d"));
    ok=(ok && heddsa_test_ctx_kat("0305334e381af78f141cb666f6199f57bc3495335a256a95bd2a55bf546663f6","dfc9425e4f968f7f0c29f0259cf5f9aed6851c2bb4ad8bfb860cfee0ab248292","508e9e6882b979fea900f62adceaca35","666f6f","8b70c1cc8310e1de20ac53ce28ae6e7207f33c3295e03bb5c0732a1d20dc64908922a8b052cf99b7c4fe107a5abb5b2c4085ae75890d02df26269d8945f84b0b"));
    ok=(ok && heddsa_test_ctx_kat("ab9c2853ce297ddab85c993b3ae14bcad39b2c682beabc27d6d4eb20711d6560","0f1d1274943b91415889152e893d80e93275a1fc0b65fd71b4b0dda10ad7d772","f726936d19c800494e3fdaff20b276a8","666f6f","21655b5f1aa965996b3f97b3c849eafba922a0a62992f73b3d1b73106a84ad85e9b86a7b6005ea868337ff2d20a7f5fbd4cd10b0be49a68da2b2e0dc0ad8960f"));
    /*
     * Ed25519ctx空context固定向量（RFC 8032附录A参考实现生成）：
     * 空context仍使用dom2，签名与纯Ed25519不同。
     */
    ok=(ok && heddsa_test_ctx_kat("0305334e381af78f141cb666f6199f57bc3495335a256a95bd2a55bf546663f6","dfc9425e4f968f7f0c29f0259cf5f9aed6851c2bb4ad8bfb860cfee0ab248292","f726936d19c800494e3fdaff20b276a8","","cc5e63a27e94afd3418338d2486fa92af9917c2d989e06e50277721c343818b42196bc292e68f34d859bbead179f54542d4b04dcfbfa4a684e3950fb1ccd8d0d"));
    ok=(ok && heddsa_test_ctx_kat("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60","d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a","","","d210e902eaab7f4d503cba60ba9fd5a21ae7e9d4c569eb4d73ebceee7cd757e3d77985bb05b09a3e517f486e2a0116e1da875acc8de38719fd09061a81a1df02"));
    ok=(ok && heddsa_test_ctx_empty_context());
    ok=(ok && heddsa_test_ph_kat());
    ok=(ok && heddsa_test_ctx_ph_roundtrip());
    ok=(ok && heddsa_test_ctx_ph_parameters());
    {
        printf("hcrypto ed25519: start!\r\n");
        uint8_t message[1024];
        hgetrandom(message,sizeof(message),0);
        struct
        {
            hed25519_edsign_secret_key_t sec;
            hed25519_edsign_public_key_t pub;
            hed25519_edsign_signature_t  sig;
        }
        ed25519_test_sign[2]= {};
        for(size_t i=0; i<sizeof(ed25519_test_sign)/sizeof(ed25519_test_sign[0]); i++)
        {
            if(!hed25519_edsign_sec_generate_ex(ed25519_test_sign[i].sec))
            {
                printf("hcrypto ed25519: generate key %d failed!\r\n",(int)i);
                ok=false;
                continue;
            }
            hed25519_edsign_sec_to_pub(NULL,ed25519_test_sign[i].pub,ed25519_test_sign[i].sec);
            hed25519_edsign_sign(ed25519_test_sign[i].sig,NULL,ed25519_test_sign[i].pub,ed25519_test_sign[i].sec,message,sizeof(message));
            hed25519_edsign_verify_state_t verify= {0};
            hed25519_edsign_verify_init(&verify,NULL,ed25519_test_sign[i].sig,ed25519_test_sign[i].pub);
            hed25519_edsign_verify_add(&verify,message,sizeof(message));
            if(hed25519_edsign_verify(&verify,ed25519_test_sign[i].sig,ed25519_test_sign[i].pub))
            {
                printf("hcrypto ed25519: test %d ok!\r\n",(int)i);
            }
            else
            {
                printf("hcrypto ed25519: test %d failed!\r\n",(int)i);
                ok=false;
            }
        }
        {
            hed25519_edsign_verify_state_t verify= {0};
            hed25519_edsign_verify_init(&verify,NULL,ed25519_test_sign[0].sig,ed25519_test_sign[1].pub);
            hed25519_edsign_verify_add(&verify,message,sizeof(message));
            bool wrong_verify=hed25519_edsign_verify(&verify,ed25519_test_sign[0].sig,ed25519_test_sign[1].pub);
            printf("hcrypto ed25519: verify 0 using signature 1 ret=%d\r\n",(int)wrong_verify);
            if(wrong_verify)
            {
                ok=false;
            }
        }
        {
            hgetrandom(message,sizeof(message),0);
            hed25519_edsign_verify_state_t verify= {0};
            hed25519_edsign_verify_init(&verify,NULL,ed25519_test_sign[0].sig,ed25519_test_sign[0].pub);
            hed25519_edsign_verify_add(&verify,message,sizeof(message));
            bool changed_verify=hed25519_edsign_verify(&verify,ed25519_test_sign[0].sig,ed25519_test_sign[0].pub);
            printf("hcrypto ed25519: verify 0 when message changed ret=%d\r\n",(int)changed_verify);
            if(changed_verify)
            {
                ok=false;
            }
        }
        printf("hcrypto ed25519: end!\r\n");
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return heddsa_test(argc,argv);
}
