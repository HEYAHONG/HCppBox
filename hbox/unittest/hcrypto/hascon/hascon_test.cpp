/*
 * hbox 单元测试
 * ASCON-AEAD128与ASCON-HASH256已知答案、篡改、原地与参数校验测试。
 * AEAD向量来源: OpenSSL test/recipes/30-test_evp_data/evpciph_ascon_aead128.txt
 * （LWC_AEAD_KAT_128_128_random.txt）。
 * HASH向量来源: NIST LWC KAT crypto_hash/asconhash256/LWC_HASH_KAT_128_256.txt。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hascon_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hascon_test_kat(const char *key_hex,const char *nonce_hex,const char *aad_hex,const char *plain_hex,const char *tag_hex,const char *cipher_hex)
{
    uint8_t key[HASCON_AEAD128_KEY_SIZE];
    uint8_t nonce[HASCON_AEAD128_NONCE_SIZE];
    uint8_t aad[64];
    uint8_t plain[64];
    uint8_t expected_tag[HASCON_AEAD128_TAG_SIZE];
    uint8_t expected_cipher[64];
    uint8_t cipher[64]= {0};
    uint8_t tag[HASCON_AEAD128_TAG_SIZE]= {0};
    uint8_t roundtrip[64]= {0};
    size_t aad_length=strlen(aad_hex)/2;
    size_t plain_length=strlen(plain_hex)/2;
    size_t cipher_length=strlen(cipher_hex)/2;
    hascon_aead128_context_t ctx;
    bool match=(aad_length<=sizeof(aad))
               && (plain_length<=sizeof(plain))
               && (cipher_length<=sizeof(expected_cipher))
               && (cipher_length==plain_length)
               && hascon_test_hex(key_hex,key,sizeof(key))
               && hascon_test_hex(nonce_hex,nonce,sizeof(nonce))
               && hascon_test_hex(aad_hex,aad,aad_length)
               && hascon_test_hex(plain_hex,plain,plain_length)
               && hascon_test_hex(tag_hex,expected_tag,sizeof(expected_tag))
               && hascon_test_hex(cipher_hex,expected_cipher,cipher_length)
               && (hascon_aead128_set_key(&ctx,key)==0);
    if(match)
    {
        match=hascon_aead128_encrypt(&ctx,nonce,aad,aad_length,plain,plain_length,cipher,tag)
              && (memcmp(cipher,expected_cipher,cipher_length)==0)
              && (memcmp(tag,expected_tag,sizeof(expected_tag))==0)
              && hascon_aead128_decrypt(&ctx,nonce,aad,aad_length,cipher,cipher_length,expected_tag,roundtrip)
              && (memcmp(roundtrip,plain,plain_length)==0);
    }
    printf("hcrypto ascon aead128 kat (%d/%d): %s\r\n",(int)plain_length,(int)aad_length,match?"ok":"failed");
    return match;
}

static bool hascon_test_tamper(void)
{
    static const char key_hex[]="0265C9E36A9B492D2255CED710372C14";
    static const char nonce_hex[]="9F77155CCEB090CAAFA56D925328BEA1";
    static const char aad_hex[]="9541B5B7E0A8FD977DD11E07BE521221";
    static const char plain_hex[]="BF062E78572CE9F3660D58EFA8C937A4";
    uint8_t key[HASCON_AEAD128_KEY_SIZE];
    uint8_t nonce[HASCON_AEAD128_NONCE_SIZE];
    uint8_t aad[16];
    uint8_t plain[16];
    uint8_t cipher[16];
    uint8_t tag[HASCON_AEAD128_TAG_SIZE];
    uint8_t tampered_tag[HASCON_AEAD128_TAG_SIZE];
    uint8_t tampered_cipher[16];
    uint8_t tampered_aad[16];
    uint8_t output[16];
    hascon_aead128_context_t ctx;
    bool match=hascon_test_hex(key_hex,key,sizeof(key))
               && hascon_test_hex(nonce_hex,nonce,sizeof(nonce))
               && hascon_test_hex(aad_hex,aad,sizeof(aad))
               && hascon_test_hex(plain_hex,plain,sizeof(plain))
               && (hascon_aead128_set_key(&ctx,key)==0)
               && hascon_aead128_encrypt(&ctx,nonce,aad,sizeof(aad),plain,sizeof(plain),cipher,tag);
    if(match)
    {
        memcpy(tampered_tag,tag,sizeof(tampered_tag));
        tampered_tag[0]^=0x80;
        memset(output,0xA5,sizeof(output));
        bool rejected=!hascon_aead128_decrypt(&ctx,nonce,aad,sizeof(aad),cipher,sizeof(cipher),tampered_tag,output);
        bool zeroed=true;
        for(size_t i=0; i<sizeof(output); i++)
        {
            if(output[i]!=0)
            {
                zeroed=false;
            }
        }
        match=rejected && zeroed;
    }
    if(match)
    {
        memcpy(tampered_cipher,cipher,sizeof(tampered_cipher));
        tampered_cipher[sizeof(tampered_cipher)-1]^=0x01;
        match=!hascon_aead128_decrypt(&ctx,nonce,aad,sizeof(aad),tampered_cipher,sizeof(tampered_cipher),tag,output);
    }
    if(match)
    {
        memcpy(tampered_aad,aad,sizeof(tampered_aad));
        tampered_aad[0]^=0x01;
        match=!hascon_aead128_decrypt(&ctx,nonce,tampered_aad,sizeof(tampered_aad),cipher,sizeof(cipher),tag,output);
    }
    printf("hcrypto ascon aead128 tamper: %s\r\n",match?"ok":"failed");
    return match;
}

static bool hascon_test_in_place(void)
{
    static const char key_hex[]="6325318772DB69F0E2208F1F6BC8D58D";
    static const char nonce_hex[]="6AB5D9FD6F37C0B3875DC69BA48FAE22";
    static const char plain_hex[]="820753D335519EACBBFA39BA43AD9F6AA1CF082987DF52A3760C8B965542E92F";
    static const char cipher_hex[]="74D98BCA4586E5D772D04DAB4C00F09B33D6FD6373C608CCBDA34B10BD20C46E";
    static const char tag_hex[]="818485D362583CBF840A76FE660A80BD";
    uint8_t key[HASCON_AEAD128_KEY_SIZE];
    uint8_t nonce[HASCON_AEAD128_NONCE_SIZE];
    uint8_t plain[32];
    uint8_t expected_cipher[32];
    uint8_t expected_tag[HASCON_AEAD128_TAG_SIZE];
    uint8_t buffer[32];
    uint8_t tag[HASCON_AEAD128_TAG_SIZE];
    hascon_aead128_context_t ctx;
    bool match=hascon_test_hex(key_hex,key,sizeof(key))
               && hascon_test_hex(nonce_hex,nonce,sizeof(nonce))
               && hascon_test_hex(plain_hex,plain,sizeof(plain))
               && hascon_test_hex(cipher_hex,expected_cipher,sizeof(expected_cipher))
               && hascon_test_hex(tag_hex,expected_tag,sizeof(expected_tag))
               && (hascon_aead128_set_key(&ctx,key)==0);
    if(match)
    {
        memcpy(buffer,plain,sizeof(buffer));
        match=hascon_aead128_encrypt(&ctx,nonce,NULL,0,buffer,sizeof(buffer),buffer,tag)
              && (memcmp(buffer,expected_cipher,sizeof(buffer))==0)
              && (memcmp(tag,expected_tag,sizeof(expected_tag))==0)
              && hascon_aead128_decrypt(&ctx,nonce,NULL,0,buffer,sizeof(buffer),tag,buffer)
              && (memcmp(buffer,plain,sizeof(plain))==0);
    }
    printf("hcrypto ascon aead128 in-place: %s\r\n",match?"ok":"failed");
    return match;
}

static bool hascon_test_parameters(void)
{
    uint8_t key[HASCON_AEAD128_KEY_SIZE]= {0};
    uint8_t nonce[HASCON_AEAD128_NONCE_SIZE]= {0};
    uint8_t aad[1]= {0};
    uint8_t input[16]= {0};
    uint8_t output[16]= {0};
    uint8_t tag[HASCON_AEAD128_TAG_SIZE]= {0};
    hascon_aead128_context_t ctx;
    bool ok=true;
    bool reject=(hascon_aead128_set_key(NULL,key)!=0)
                && (hascon_aead128_set_key(&ctx,NULL)!=0)
                && (hascon_aead128_set_key(&ctx,key)==0);
    if(reject)
    {
        if(hascon_aead128_encrypt(NULL,nonce,aad,sizeof(aad),input,sizeof(input),output,tag)
           || hascon_aead128_encrypt(&ctx,NULL,aad,sizeof(aad),input,sizeof(input),output,tag)
           || hascon_aead128_encrypt(&ctx,nonce,NULL,sizeof(aad),input,sizeof(input),output,tag)
           || hascon_aead128_encrypt(&ctx,nonce,aad,sizeof(aad),NULL,sizeof(input),output,tag)
           || hascon_aead128_encrypt(&ctx,nonce,aad,sizeof(aad),input,sizeof(input),NULL,tag)
           || hascon_aead128_encrypt(&ctx,nonce,aad,sizeof(aad),input,sizeof(input),output,NULL)
           || hascon_aead128_decrypt(&ctx,nonce,aad,sizeof(aad),input,sizeof(input),NULL,output)
           || hascon_aead128_decrypt(&ctx,nonce,aad,sizeof(aad),NULL,sizeof(input),tag,output)
           || hascon_aead128_decrypt(&ctx,nonce,aad,sizeof(aad),input,sizeof(input),tag,NULL))
        {
            printf("hcrypto ascon aead128 null parameters: failed\r\n");
            ok=false;
        }
        if(!hascon_aead128_encrypt(&ctx,nonce,NULL,0,NULL,0,NULL,tag))
        {
            printf("hcrypto ascon aead128 empty message: failed\r\n");
            ok=false;
        }
        if(!hascon_aead128_decrypt(&ctx,nonce,NULL,0,NULL,0,tag,NULL))
        {
            printf("hcrypto ascon aead128 empty tag: failed\r\n");
            ok=false;
        }
    }
    printf("hcrypto ascon aead128 parameters: %s\r\n",(ok&&reject)?"ok":"failed");
    return ok && reject;
}

/*
 * ASCON-HASH256已知答案。
 * 向量来源: NIST LWC KAT crypto_hash/asconhash256/LWC_HASH_KAT_128_256.txt
 * （Count = length + 1，消息为00 01 02 ...）。
 */
static bool hascon_test_hash256_kat(size_t length,const char *expected_hex)
{
    uint8_t message[128];
    uint8_t expected[HASCON_HASH256_SIZE];
    uint8_t digest[HASCON_HASH256_SIZE];
    bool match=(length<=sizeof(message))
               && hascon_test_hex(expected_hex,expected,sizeof(expected));
    for(size_t i=0; i<length; i++)
    {
        message[i]=(uint8_t)i;
    }
    if(match)
    {
        match=(hascon_hash256(message,length,digest)==0)
              && (memcmp(digest,expected,sizeof(expected))==0);
    }
    if(match)
    {
        hascon_hash256_context_t ctx;
        size_t offset=0;
        size_t step=1;
        match=(hascon_hash256_starts(&ctx)==0);
        while(match && (offset<length))
        {
            size_t chunk=step;
            if(chunk>(length-offset))
            {
                chunk=length-offset;
            }
            match=(hascon_hash256_update(&ctx,&message[offset],chunk)==0);
            offset+=chunk;
            step=(step%5)+1;
        }
        if(match)
        {
            match=(hascon_hash256_finish(&ctx,digest)==0)
                  && (memcmp(digest,expected,sizeof(expected))==0);
        }
    }
    printf("hcrypto ascon hash256 kat (%d bytes): %s\r\n",(int)length,match?"ok":"failed");
    return match;
}

static bool hascon_test_hash256_parameters(void)
{
    hascon_hash256_context_t ctx;
    uint8_t digest[HASCON_HASH256_SIZE]= {0};
    uint8_t input[16]= {0};
    bool ok=true;
    bool reject=(hascon_hash256_starts(NULL)!=0)
                && (hascon_hash256_starts(&ctx)==0)
                && (hascon_hash256_update(NULL,input,sizeof(input))!=0)
                && (hascon_hash256_update(&ctx,NULL,sizeof(input))!=0)
                && (hascon_hash256_update(&ctx,NULL,0)==0)
                && (hascon_hash256_finish(NULL,digest)!=0)
                && (hascon_hash256_finish(&ctx,NULL)!=0)
                && (hascon_hash256(NULL,1,digest)!=0)
                && (hascon_hash256(input,1,NULL)!=0)
                && (hascon_hash256(NULL,0,digest)==0);
    if(!reject)
    {
        printf("hcrypto ascon hash256 null parameters: failed\r\n");
        ok=false;
    }
    printf("hcrypto ascon hash256 parameters: %s\r\n",ok?"ok":"failed");
    return ok && reject;
}

/*
 * hascon_hash256_finish后上下文进入已完成状态：update/finish均返回-1，
 * 重新starts后可复用并得到相同摘要。
 */
static bool hascon_test_hash256_lifecycle(void)
{
    hascon_hash256_context_t ctx;
    uint8_t first[HASCON_HASH256_SIZE]= {0};
    uint8_t second[HASCON_HASH256_SIZE]= {0};
    static const uint8_t data[]="ascon lifecycle";
    bool ok=(hascon_hash256_starts(&ctx)==0)
            && (hascon_hash256_update(&ctx,data,sizeof(data)-1)==0)
            && (hascon_hash256_finish(&ctx,first)==0);
    bool reject=(hascon_hash256_update(&ctx,data,sizeof(data)-1)!=0)
                && (hascon_hash256_update(&ctx,NULL,0)!=0)
                && (hascon_hash256_finish(&ctx,second)!=0);
    bool reuse=(hascon_hash256_starts(&ctx)==0)
               && (hascon_hash256_update(&ctx,data,sizeof(data)-1)==0)
               && (hascon_hash256_finish(&ctx,second)==0)
               && (memcmp(first,second,sizeof(first))==0);
    bool result=ok && reject && reuse;
    printf("hcrypto ascon hash256 lifecycle: %s\r\n",result?"ok":"failed");
    return result;
}

static bool hascon_test_zero(const void *buffer,size_t length)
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

static bool hascon_test_key_state(void)
{
    uint8_t key[HASCON_AEAD128_KEY_SIZE]= {0};
    uint8_t nonce[HASCON_AEAD128_NONCE_SIZE]= {0};
    uint8_t aad[8]= {0};
    uint8_t input[16],output[16],tag[HASCON_AEAD128_TAG_SIZE];
    for(size_t i=0; i<sizeof(input); i++) input[i]=(uint8_t)(i*5+1);
    bool ok=true;
    hascon_aead128_context_t zero_ctx;
    memset(&zero_ctx,0,sizeof(zero_ctx));
    memset(output,0xAA,sizeof(output));
    memset(tag,0xAA,sizeof(tag));
    ok=ok && !hascon_aead128_encrypt(&zero_ctx,nonce,aad,sizeof(aad),input,sizeof(input),output,tag)
         && hascon_test_zero(output,sizeof(output))
         && hascon_test_zero(tag,sizeof(tag));
    memset(output,0xAA,sizeof(output));
    ok=ok && !hascon_aead128_decrypt(&zero_ctx,nonce,aad,sizeof(aad),input,sizeof(input),tag,output)
         && hascon_test_zero(output,sizeof(output));
    hascon_aead128_context_t bad;
    memset(&bad,0xAA,sizeof(bad));
    ok=ok && (hascon_aead128_set_key(&bad,NULL)!=0)
         && hascon_test_zero(&bad,sizeof(bad));
    /* 全零密钥本身合法，但必须通过set_key设置后才可使用。 */
    ok=ok && (hascon_aead128_set_key(&bad,key)==0)
         && hascon_aead128_encrypt(&bad,nonce,aad,sizeof(aad),input,sizeof(input),output,tag)
         && hascon_aead128_decrypt(&bad,nonce,aad,sizeof(aad),output,sizeof(output),tag,output);
    printf("hcrypto ascon aead128 key state: %s\r\n",ok?"ok":"failed");
    return ok;
}

int hascon_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && hascon_test_kat("68143878109DE6D99EB51700335475DA","57254555E1B4B4EF38E895E37A88A8A3","","","F341833ACC65733F95A3E5E64B20BB0F",""));
    ok=(ok && hascon_test_kat("0FB064F2CA971A182E5DB3BF78F3AB9E","E12515ACF6D0AB4BA60F7086D07D9743","8D","","871CE66DC7D530DCC6ECA4DEA54C7404",""));
    ok=(ok && hascon_test_kat("DA851E9442E87CA4527DF7F58EB3CB97","E48C7951F862549AF8A93E96303176EE","","2A","8530EF6B9B28597124CC370F4D795E27","7F"));
    ok=(ok && hascon_test_kat("40D63777EA2AB592073C86E2386799A9","DB9985D4F8BC0026DAAE60079C30E5CC","8DDC316F36A42AD77674FD9B22F0D0","1C466AF24F41E7F0ED993DAB65A150","9CE3E0E70110685DC8745BDC5ECA5954","A6D750A2EB14E97AD21C6102701992"));
    ok=(ok && hascon_test_kat("0265C9E36A9B492D2255CED710372C14","9F77155CCEB090CAAFA56D925328BEA1","9541B5B7E0A8FD977DD11E07BE521221","BF062E78572CE9F3660D58EFA8C937A4","240E1EDBD61DB3ABC421BC8E65C408F0","9518908A6FD3F885A6AC75F1F54D9E29"));
    ok=(ok && hascon_test_kat("30D0CEAF3C2A202226BF6D981DA35E70","03C0A6DBDE2116EEC49357D6209F610E","","E37491E09FC7F482E200F9ED111DFE21B0","1D8922DA6820E38200DBCF80F7F3DB45","0DC7C9955D44EB7F3CB465D78AF159BE26"));
    ok=(ok && hascon_test_kat("0D980D912A639B0279B4691DB9451F16","A590985A8D990ECCA5ACD794AEAC8377","46E78BAEB31379A6A4656BF1DB112DB6","F07A4C8A62AF579AB634AD242C0E31FA58E52811690D2CA998024EFC06C01311","C47EEA51F081B153AB06E13F618765AC","78E4037AD4BB5C54F29E2EFD52468B7C41260D6D1DF0B7FBBB67D5521214B8CD"));
    ok=(ok && hascon_test_tamper());
    ok=(ok && hascon_test_in_place());
    ok=(ok && hascon_test_parameters());
    ok=(ok && hascon_test_key_state());
    ok=(ok && hascon_test_hash256_kat(0,"0B3BE5850F2F6B98CAF29F8FDEA89B64A1FA70AA249B8F839BD53BAA304D92B2"));
    ok=(ok && hascon_test_hash256_kat(1,"0728621035AF3ED2BCA03BF6FDE900F9456F5330E4B5EE23E7F6A1E70291BC80"));
    ok=(ok && hascon_test_hash256_kat(8,"B88E497AE8E6FB641B87EF622EB8F2FCA0ED95383F7FFEBE167ACF1099BA764F"));
    ok=(ok && hascon_test_hash256_kat(9,"94269C30E0296E1EC86655041841823EFA1927F520FD58C8E9BCE6197878C1A6"));
    ok=(ok && hascon_test_hash256_kat(16,"3158C1940A2FBADBD68AB661777859B94A689E4EFC375911467ADDD641835C38"));
    ok=(ok && hascon_test_hash256_kat(17,"F149E99DD0F429599BB89B8079BF3F4DCA3F298EFEFCF9B1EA16FE84F9B8B6E2"));
    ok=(ok && hascon_test_hash256_kat(31,"B900CD3F06F1618B68C16665807206DBE273DF40135361F449847D573903FABD"));
    ok=(ok && hascon_test_hash256_kat(32,"BD9D3D60A66B53868EAB2A5C74539A518A1F60F01EB176C60E43DEE81680B33E"));
    ok=(ok && hascon_test_hash256_kat(100,"A4BC453C84F824F10092E8E9031799957E984A29BBAE5E84345E82F48DD71192"));
    ok=(ok && hascon_test_hash256_parameters());
    ok=(ok && hascon_test_hash256_lifecycle());
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hascon_test(argc,argv);
}
