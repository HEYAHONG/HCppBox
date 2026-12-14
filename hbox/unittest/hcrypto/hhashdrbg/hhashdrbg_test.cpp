/*
 * hbox 单元测试
 * Hash-DRBG(SP 800-90A)测试。
 * 固定输出向量来自NIST CAVP(Hash_DRBG.rsp)。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "hbox.h"

static bool hashdrbg_test_from_hex(const char *hex,std::vector<uint8_t> &output)
{
    size_t length=strlen(hex);
    if((length%2)!=0)
    {
        return false;
    }
    output.resize(length/2);
    for(size_t i=0; i<output.size(); i++)
    {
        unsigned int value=0;
        if(sscanf(&hex[i*2],"%02x",&value)!=1)
        {
            return false;
        }
        output[i]=(uint8_t)value;
    }
    return true;
}

static bool hashdrbg_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

static bool hashdrbg_test_state_equal(const hhash_drbg_context_t &first,const hhash_drbg_context_t &second)
{
    return (first.initialized==second.initialized)
           &&(first.hash==second.hash)
           &&(first.hash_length==second.hash_length)
           &&(first.seed_length==second.seed_length)
           &&(first.reseed_counter==second.reseed_counter)
           &&(first.reseed_interval==second.reseed_interval)
           &&(memcmp(first.v,second.v,sizeof(first.v))==0)
           &&(memcmp(first.c,second.c,sizeof(first.c))==0);
}

static bool hashdrbg_test_is_zero(const hhash_drbg_context_t &ctx)
{
    const uint8_t *data=(const uint8_t *)&ctx;
    for(size_t i=0; i<sizeof(ctx); i++)
    {
        if(data[i]!=0)
        {
            return false;
        }
    }
    return true;
}

struct hashdrbg_test_vector_t
{
    hhkdf_hash_t hash;
    const char *entropy;
    const char *nonce;
    const char *personalization;
    const char *additional_a;
    const char *additional_b;
    const char *output;
};

int hhashdrbg_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    static const hashdrbg_test_vector_t vectors[]=
    {
        {HHKDF_HASH_SHA1,"136cf1c174e5a09f66b962d994396525","fff1c6645f19231f","","","","0e28130fa5ca11edd3293ca26fdb8ae1810611f78715082ed3841e7486f16677b28e33ffe0b93d98ba57ba358c1343ab2a26b4eb7940f5bc639384641ee80a25140331076268bd1ce702ad534dda0ed8"},
        {HHKDF_HASH_SHA224,"39af3b5438eef3242073aa3aa7a3cf1b713cd38e230fc782","45fadab7fd239df2b9a4783f","","","","d86792dca80f167184fad6eba188a08160b14c324c5e279d98e5de1047402e3de71fe92aefdfe5c8aecb416757a67dcce3d0523a50ecdc381a98da93a511ac95f4a6b7a9c3192ebe21bbc27fe005bc413c1c10a1995b24078dd05727d55da602ba93a392769349993552a157f5699f16"},
        {HHKDF_HASH_SHA256,"a65ad0f345db4e0effe875c3a2e71f42c7129d620ff5c119a9ef55f05185e0fb","8581f9317517276e06e9607ddbcbcc2e","","","","d3e160c35b99f340b2628264d1751060e0045da383ff57a57d73a673d2b8d80daaf6a6c35a91bb4579d73fd0c8fed111b0391306828adfed528f018121b3febdc343e797b87dbb63db1333ded9d1ece177cfa6b71fe8ab1da46624ed6415e51ccde2c7ca86e283990eeaeb91120415528b2295910281b02dd431f4c9f70427df"},
        {HHKDF_HASH_SHA384,"9ef0b00381d6c8c54d08fcadc6f5ef331134bb986373f65c6a14f553bcb6c55d","9fce26ada7b1de39590312bd9d81c4f5","","","","663ffb625e62c4eb67d7177a6abb808a9f68c2d5840f19992c11ea3a635d05b537fae1f1746c1314e1a75e141c2e094187d17b9daae1442e41d3a0d1fea94d8ef9d840111379a52e6c7ffafa7ee83b244ced129613d5b8bb089e7ea25de1c29897735cf95695043a648a2ef6fd4aa74ce8328a5550da8ddb51f98adcdc108e455603f6f18f5a50016f3e8ebcb244a16bc6b6e554a7546153c12f522c75ca5f1017e01da36650e6203f30ed5c3da3b6078736465eecb400eeaaa2c876e37564d8"},
        {HHKDF_HASH_SHA512,"6b50a7d8f8a55d7a3df8bb40bcc3b722d8708de67fda010b03c4c84d72096f8c","3ec649cc6256d9fa31db7a2904aaf025","","","","95b7f17e9802d3577392c6a9c08083b67dd1292265b5f42d237f1c55bb9b10bfcfd82c77a378b8266a0099143b3c2d64611eeeb69acdc055957c139e8b190c7a06955f2c797c2778de940396a501f40e91396acf8d7e45ebdbb53bbf8c975230d2f0ff9106c76119ae498e7fbc03d90f8e4c51627aed5c8d4263d5d2b978873a0de596ee6dc7f7c29e37eee8b34c90dd1cf6a9ddb22b4cbd086b14b35de93da2d5cb1806698cbd7bbb67bfe3d31fd2d1dbd2a1e058a3eb99d7e51f1a938eed5e1c1de23a6b4345d3191409f92f39b3670d8dbfb635d8e6a36932d81033d1448d63b403ddf88e121b6e819ac381226c1321e4b08644f6727c368c5a9f7a4b3ee2"},
        {HHKDF_HASH_SHA256,"68c43a008fe46a823d260a9d7fa388fb9e401f0197e7e758a744b4babb3f4651","eb6825777856331884aaf3751b3e4006","23ce0d32cbf2d26467f0d62acff1a3acbaa6d2746dc3ee7aa9d32c880788afc8","a31b9f13b58d4fa2f8d8ac42b62a207ff647339a146bd8b268b33d4aff57adbd","d34fc6504eca4b568193c75357b0d3821a48c77ff80d6dbd21c6cf045ff489cf","abb4ecbacd4e8fa943c7221aed433861c3b203232657ec4c417d021f905d911db1058ff1e11e272232482ec96bae7cb4efc135502dbe41724077077f6de79b713670c385d04644e1281c3e582e0016255abbe5f8c06d0de57160559f0c08f7fb5be3563c649966190f8d3261364447537de2c7371c6e8c308933d27145bf90ab"},
        {HHKDF_HASH_SHA512,"31e8d6fbdc9026b0708405c20b558fcc0a107f3fdc836fe056f020df30d9dc57","2b8bbab9b486abb659c4ae8ff5978e22","949eb753762869aa5ea0ce725523595f9bc9b219735113e71feab228d0872c38","88f1180d4ef564315280a9692f107ed9c0639d79bb7040dfc3b7d58bf24ef8f5","f4fc8a26e0ad181838f1399fe5b8a4b86670e92ab92b2c4daf3913470724d3f2","10509641332a4d72a3c5936512c37cb9ab9874693902ee4c76e963675627ef86aa2e7d7029a152b800072fc53eeb6b41d12f481cde99b467dac3486836f6e146e9a79d3fb90d9b26f213ddbfac590ca083ed83fde4924395d25b645b96a6983e65fd662cae66112ebfa990f09b86b01270b7f0ef35f183eb01ffcbd7d5ec6adc4839cf3814dac858e013c6d79528ef273dd83724ccdc82b73dc63698fcf8ef0924f27b6a49d6d38f0ce261aa5a0a88779e47a413c29e1d7d20e4ab914bbabd5e6e0241cf53263a8efa321b4a632eb062b255c0ce5a0833114161dd073dd037967a1f03daf2dd7e927b801b40e62f26c0872ea100132807650232126aa8f29d70"},
        {HHKDF_HASH_SHA256,"dfeabab904bfe93a37bb5b1ea4a696f881ab5ab4be87ffbf2d4e8cdfaabb37fd","a2d458b475053a0346b57fc518849ba1","d15d5d9a4a3a41877b4ea98dbda5079ee393f6ab24105dbd70f5bf145772b15c","","","86d8c63ed4a8a19f3429b4dd57ede5ca573e861712e631400645ceee763c37cf950bdcc4d9c886ead3f0f1bf46a63bf22bd2eb39b2dac61d2e8c8f29e26045b3db56b2265adc8152d4f736c09ee90364a1e265eb5e77b0c5988c8fa52717fd33b6da760e78f2a7c27065227c47ac2134b95b7dadbf96e4ea2dad78ef200e174b"}
    };

    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        std::vector<uint8_t> entropy,nonce,personalization,additional_a,additional_b,expected,actual_a,actual_b;
        bool match=hashdrbg_test_from_hex(vectors[i].entropy,entropy)
                   &&hashdrbg_test_from_hex(vectors[i].nonce,nonce)
                   &&hashdrbg_test_from_hex(vectors[i].personalization,personalization)
                   &&hashdrbg_test_from_hex(vectors[i].additional_a,additional_a)
                   &&hashdrbg_test_from_hex(vectors[i].additional_b,additional_b)
                   &&hashdrbg_test_from_hex(vectors[i].output,expected);
        hhash_drbg_context_t ctx;
        memset(&ctx,0,sizeof(ctx));
        actual_a.resize(expected.size());
        actual_b.resize(expected.size());
        match=match
              &&(hhash_drbg_instantiate(&ctx,vectors[i].hash,entropy.data(),entropy.size(),nonce.data(),nonce.size(),personalization.data(),personalization.size())==0)
              &&(hhash_drbg_generate(&ctx,actual_a.data(),actual_a.size(),additional_a.data(),additional_a.size())==0)
              &&(hhash_drbg_generate(&ctx,actual_b.data(),actual_b.size(),additional_b.data(),additional_b.size())==0)
              &&hashdrbg_test_equal(expected,actual_b.data(),actual_b.size());
        printf("hash_drbg vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
        hhash_drbg_cleanup(&ctx);
    }

    {
        std::vector<uint8_t> entropy,nonce,expected_a,expected_b,actual_a,actual_b;
        hhash_drbg_context_t first,second;
        memset(&first,0,sizeof(first));
        memset(&second,0,sizeof(second));
        bool match=hashdrbg_test_from_hex("a65ad0f345db4e0effe875c3a2e71f42c7129d620ff5c119a9ef55f05185e0fb",entropy)
                   &&hashdrbg_test_from_hex("8581f9317517276e06e9607ddbcbcc2e",nonce);
        expected_a.resize(32);
        expected_b.resize(32);
        actual_a.resize(32);
        actual_b.resize(32);
        match=match
              &&(hhash_drbg_instantiate(&first,HHKDF_HASH_SHA256,entropy.data(),entropy.size(),nonce.data(),nonce.size(),NULL,0)==0)
              &&(hhash_drbg_instantiate(&second,HHKDF_HASH_SHA256,entropy.data(),entropy.size(),nonce.data(),nonce.size(),NULL,0)==0)
              &&(hhash_drbg_generate(&first,expected_a.data(),expected_a.size(),NULL,0)==0)
              &&(hhash_drbg_generate(&second,actual_a.data(),actual_a.size(),NULL,0)==0)
              &&(hhash_drbg_generate(&first,expected_b.data(),expected_b.size(),NULL,0)==0)
              &&(hhash_drbg_generate(&second,actual_b.data(),actual_b.size(),NULL,0)==0)
              &&(memcmp(expected_a.data(),actual_a.data(),actual_a.size())==0)
              &&(memcmp(expected_b.data(),actual_b.data(),actual_b.size())==0)
              &&(memcmp(expected_a.data(),expected_b.data(),expected_a.size())!=0);
        printf("hash_drbg repeatability and state update: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
        hhash_drbg_cleanup(&first);
        hhash_drbg_cleanup(&second);
    }

    {
        std::vector<uint8_t> entropy,additional,first_output,second_output,reseeded_output;
        hhash_drbg_context_t ctx;
        memset(&ctx,0,sizeof(ctx));
        bool match=hashdrbg_test_from_hex("a65ad0f345db4e0effe875c3a2e71f42c7129d620ff5c119a9ef55f05185e0fb",entropy)
                   &&hashdrbg_test_from_hex("0102030405060708",additional);
        first_output.resize(32);
        second_output.resize(32);
        reseeded_output.resize(32);
        match=match
              &&(hhash_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,entropy.data(),entropy.size(),NULL,0,NULL,0)==0)
              &&(hhash_drbg_generate(&ctx,first_output.data(),first_output.size(),NULL,0)==0)
              &&(hhash_drbg_reseed(&ctx,entropy.data(),entropy.size(),additional.data(),additional.size())==0)
              &&(hhash_drbg_generate(&ctx,second_output.data(),second_output.size(),NULL,0)==0)
              &&(hhash_drbg_generate(&ctx,reseeded_output.data(),reseeded_output.size(),NULL,0)==0)
              &&(memcmp(first_output.data(),second_output.data(),first_output.size())!=0)
              &&(memcmp(second_output.data(),reseeded_output.data(),second_output.size())!=0);
        printf("hash_drbg reseed state transition: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
        hhash_drbg_cleanup(&ctx);
    }

    {
        hhash_drbg_context_t ctx;
        hhash_drbg_context_t saved;
        uint8_t entropy[32]= {0};
        uint8_t nonce[16]= {0};
        uint8_t output[32];
        bool match=true;
        memset(&ctx,0,sizeof(ctx));
        memset(&saved,0,sizeof(saved));
        match=match&&(hhash_drbg_generate(&ctx,output,sizeof(output),NULL,0)!=0);
        match=match&&(hhash_drbg_instantiate(NULL,HHKDF_HASH_SHA256,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hhash_drbg_instantiate(&ctx,(hhkdf_hash_t)0,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hhash_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,NULL,sizeof(entropy),nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hhash_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,entropy,0,nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hhash_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,entropy,sizeof(entropy),NULL,1,NULL,0)!=0);
        match=match&&(hhash_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,1)!=0);
        match=match&&(hhash_drbg_reseed(&ctx,entropy,sizeof(entropy),NULL,0)!=0);
        match=match&&(hhash_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0)==0);
        match=match&&(hhash_drbg_generate(&ctx,NULL,0,NULL,0)!=0);
        match=match&&(hhash_drbg_generate(&ctx,output,0,NULL,0)!=0);
        match=match&&(hhash_drbg_generate(&ctx,output,sizeof(output),NULL,1)!=0);
        match=match&&(hhash_drbg_set_reseed_interval(&ctx,0)!=0);
        match=match&&(hhash_drbg_set_reseed_interval(&ctx,HHASH_DRBG_RESEED_INTERVAL)==0);
        match=match&&(hhash_drbg_set_reseed_interval(&ctx,HHASH_DRBG_RESEED_INTERVAL+1)!=0);
        match=match&&(hhash_drbg_reseed(&ctx,NULL,sizeof(entropy),NULL,0)!=0);
        match=match&&(hhash_drbg_reseed(&ctx,entropy,0,NULL,0)!=0);
        match=match&&(hhash_drbg_reseed(&ctx,entropy,15,NULL,0)!=0);
        match=match&&(hhash_drbg_reseed(&ctx,entropy,sizeof(entropy),NULL,1)!=0);
        /* 熵输入不得低于安全强度(hash_length/2)。 */
        match=match&&(hhash_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,entropy,15,nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hhash_drbg_instantiate(&ctx,HHKDF_HASH_SHA512,entropy,31,nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hhash_drbg_instantiate(&ctx,HHKDF_HASH_SHA512,entropy,32,nonce,sizeof(nonce),NULL,0)==0);
        std::vector<uint8_t> too_long(HHASH_DRBG_MAX_OUTPUT_LENGTH+1);
        saved=ctx;
        match=match&&(hhash_drbg_generate(&ctx,too_long.data(),too_long.size(),NULL,0)!=0);
        match=match&&hashdrbg_test_state_equal(ctx,saved);
        printf("hash_drbg error parameters and state preservation: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
        hhash_drbg_cleanup(&ctx);
    }

    {
        hhash_drbg_context_t ctx;
        uint8_t entropy[32]= {0};
        uint8_t nonce[16]= {0};
        uint8_t output[32];
        bool match=true;
        memset(&ctx,0,sizeof(ctx));
        match=match&&(hhash_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0)==0);
        match=match&&(hhash_drbg_set_reseed_interval(&ctx,1)==0);
        match=match&&(hhash_drbg_generate(&ctx,output,sizeof(output),NULL,0)==0);
        match=match&&(hhash_drbg_generate(&ctx,output,sizeof(output),NULL,0)==-2);
        match=match&&(hhash_drbg_reseed(&ctx,entropy,sizeof(entropy),NULL,0)==0);
        match=match&&(hhash_drbg_generate(&ctx,output,sizeof(output),NULL,0)==0);
        printf("hash_drbg reseed interval: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
        hhash_drbg_cleanup(&ctx);
    }

    {
        hhash_drbg_context_t ctx;
        uint8_t entropy[32]= {0};
        uint8_t nonce[16]= {0};
        uint8_t output[32];
        bool match=true;
        memset(&ctx,0,sizeof(ctx));
        match=match&&(hhash_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0)==0);
        hhash_drbg_cleanup(&ctx);
        match=match&&hashdrbg_test_is_zero(ctx);
        match=match&&(hhash_drbg_generate(&ctx,output,sizeof(output),NULL,0)!=0);
        printf("hash_drbg cleanup: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hhashdrbg_test(argc,argv);
}
