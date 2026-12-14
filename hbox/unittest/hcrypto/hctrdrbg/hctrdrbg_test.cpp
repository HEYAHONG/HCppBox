/*
 * hbox 单元测试
 * CTR-DRBG(SP 800-90A)测试。
 * 固定输出向量来自NIST CAVP(CTR_DRBG.rsp)与OpenSSL evprand.txt。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool ctrdrbg_test_from_hex(const char *hex,std::vector<uint8_t> &output)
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

static bool ctrdrbg_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

static bool ctrdrbg_test_state_equal(const hctr_drbg_context_t &first,const hctr_drbg_context_t &second)
{
    return (first.initialized==second.initialized)
           &&(first.use_df==second.use_df)
           &&(first.key_bits==second.key_bits)
           &&(first.key_length==second.key_length)
           &&(first.seed_length==second.seed_length)
           &&(first.reseed_counter==second.reseed_counter)
           &&(first.reseed_interval==second.reseed_interval)
           &&(memcmp(first.key,second.key,sizeof(first.key))==0)
           &&(memcmp(first.v,second.v,sizeof(first.v))==0);
}

static bool ctrdrbg_test_is_zero(const hctr_drbg_context_t &ctx)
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

struct ctrdrbg_test_vector_t
{
    int key_bits;
    bool use_df;
    const char *entropy;
    const char *nonce;
    const char *personalization;
    const char *additional_a;
    const char *additional_b;
    const char *output;
};

struct ctrdrbg_test_reseed_vector_t
{
    int key_bits;
    const char *entropy;
    const char *nonce;
    const char *reseed_entropy;
    const char *reseed_additional;
    const char *additional_a;
    const char *additional_b;
    const char *output;
};

int hctrdrbg_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    static const ctrdrbg_test_vector_t vectors[]=
    {
        {128,true,"890eb067acf7382eff80b0c73bc872c6","aad471ef3ef1d203","","","","a5514ed7095f64f3d0d3a5760394ab42062f373a25072a6ea6bcfd8489e94af6cf18659fea22ed1ca0a9e33f718b115ee536b12809c31b72b08ddd8be1910fa3"},
        {128,true,"cae48dd80d298103ef1ec0bf1bb96270","d827f91613e0b47f","cc928f3d2df31a29f4e444f3df08be21","7eaa1bbec79393a7f4a8227b691ecb68","6869c6c7b9e6653b3977f0789e94478a","920132cd284695b868b5bc4b703afea4d996624a8f57e9fbf5e793b509cb15b4beaf702dac28712d249ae75090a91fd35775294bf24ddebfd24e45d13f4a1748"},
        {192,true,"c35c2fa2a89d52a11fa32aa96c95b8f1c9a8f9cb245a8b40","f3a6e5a7fbd9d3c68e277ba9ac9bbb00","","","","8c2e72abfd9bb8284db79e17a43a3146cd7694e35249fc3383914a7117f41368e6d4f148ff49bf29076b5015c59f457945662e3d3503843f4aa5a3df9a9df10d"},
        {192,true,"d5973b5c9105cbf67e978f419924790d83023e86a8b5dd6b","358af1ae9a842c6e03f88dfa2a311161","294d7d35f53a5d7ddef5ca4100f3547112c93e41251257dc0a19b6dfaa4a60a4","0805f31446c51d5d9d27b7cbb16e840b9e8b0dfe6fb4b69792bc8de9e3bd6d92","934d7fd5e716376342607123ea113d6b20170ccda53fc86541407a156cd94904","cb95459d1735cb9bce8a75bf097a099c9f7c70bad43e3e431f2d3829d7ca9d0617b9a99337af5248d4741cb5a60dff6f8c5221e23f3cb524a94ffdd2190bfb3b"},
        {256,true,"36401940fa8b1fba91a1661f211d78a0b9389a74e5bccfece8d766af1a6d3b14","496f25b0f1301b4f501be30380a137eb","","","","5862eb38bd558dd978a696e6df164782ddd887e7e9a6c9f3f1fbafb78941b535a64912dfd224c6dc7454e5250b3d97165e16260c2faf1cc7735cb75fb4f07e1d"},
        {256,true,"87b56e964eba227154724bb9484b812d3e2c0c43b3d17f6098d9526e16e6d0ef","9bea6a7ff2358df142e6c23e2157fb83","9860b432edd58d1ccbfeecbce99ffaee7d935a614860d4e965bd67041403096b","99a5cc87924e8ea65a596f81fd17d63f5b4542fe6e8e1511b5d35c835dfadb0b","9a8dec54734a34582a2332f3452e82313524c3e0dfb485faeac6ca5fc0ff504d","dbc6a2330b19b5cddd8cd6392ec1fb508678c805e87d1aca07ac265007632503044a00610c79d98375afa7ab4cca1a90989cbfe7c674af5d823ced11c47e9af6"},
        {128,false,"ce50f33da5d4c1d3d4004eb35244b7f2cd7f2e5076fbf6780a7ff634b249a5fc","","","","","6545c0529d372443b392ceb3ae3a99a30f963eaf313280f1d1a1e87f9db373d361e75d18018266499cccd64d9bbb8de0185f213383080faddec46bae1f784e5a"},
        {128,false,"50b96542a1f2b8b05074051fe8fb0e45adbbd5560e3594e12d485fe1bfcb741f","","820c3030f97b3ead81a93b88b871937278fd3d711d2085d9280cba394673b17e","1f1632058806d6d8e231288f3b15a3c324e90ccef4891bd595f09c3e80e27469","5cadc8bfd86d2a5d44f921f64c7d153001b9bdd7caa6618639b948ebfad5cb8a","02b76a66f103e98d450e25e09c35337747d987471d2b3d81e03be24c7e985417a32acd72bc0a6eddd9871410dacb921c659249b4e2b368c4ac8580fb5db559bc"},
        {192,false,"f1ef7eb311c850e189be229df7e6d68f1795aa8e21d93504e75abe78f041395873540386812a9a2a","","","","","6bb0aa5b4b97ee83765736ad0e9068dfef0ccfc93b71c1d3425302ef7ba4635ffc09981d262177e208a7ec90a557b6d76112d56c40893892c3034835036d7a69"},
        {256,false,"df5d73faa468649edda33b5cca79b0b05600419ccb7a879ddfec9db32ee494e5531b51de16a30f769262474c73bec010","","","","","d1c07cd95af8a7f11012c84ce48bb8cb87189e99d40fccb1771c619bdf82ab2280b1dc2f2581f39164f7ac0c510494b3a43c41b7db17514c87b107ae793e01c5"}
    };

    static const ctrdrbg_test_reseed_vector_t reseed_vectors[]=
    {
        {128,"285da6cf762552634636bfee3400b156","8f8bada74820cb43","b4699b33354a83bfed115f770f32db0b","38bfec9a10e6e40c106841dae48dc3b8","629ead5bacfac8235711ffeb22f57558","dd8a02ee668ca3e03949b38cb6e6b4df","e555aa4432bde04dcf0f0b03ead187b31df06653d444234b5c1bfc11b224285f2fb2b6cdd5a9ae6f13d99bd02c3c9fe9c3c1be46a600f5f757ab4574af893501"}
    };

    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        std::vector<uint8_t> entropy,nonce,personalization,additional_a,additional_b,expected,actual_a,actual_b;
        bool match=ctrdrbg_test_from_hex(vectors[i].entropy,entropy)
                   &&ctrdrbg_test_from_hex(vectors[i].nonce,nonce)
                   &&ctrdrbg_test_from_hex(vectors[i].personalization,personalization)
                   &&ctrdrbg_test_from_hex(vectors[i].additional_a,additional_a)
                   &&ctrdrbg_test_from_hex(vectors[i].additional_b,additional_b)
                   &&ctrdrbg_test_from_hex(vectors[i].output,expected);
        hctr_drbg_context_t ctx;
        memset(&ctx,0,sizeof(ctx));
        actual_a.resize(expected.size());
        actual_b.resize(expected.size());
        match=match
              &&(hctr_drbg_instantiate(&ctx,vectors[i].key_bits,vectors[i].use_df,entropy.data(),entropy.size(),nonce.data(),nonce.size(),personalization.data(),personalization.size())==0)
              &&(hctr_drbg_generate(&ctx,actual_a.data(),actual_a.size(),additional_a.data(),additional_a.size())==0)
              &&(hctr_drbg_generate(&ctx,actual_b.data(),actual_b.size(),additional_b.data(),additional_b.size())==0)
              &&ctrdrbg_test_equal(expected,actual_b.data(),actual_b.size());
        printf("ctr_drbg vector %zu(AES-%d,%s): %s\r\n",i,vectors[i].key_bits,vectors[i].use_df?"df":"no df",match?"ok":"failed");
        ok=ok&&match;
        hctr_drbg_cleanup(&ctx);
    }

    for(size_t i=0; i<sizeof(reseed_vectors)/sizeof(reseed_vectors[0]); i++)
    {
        std::vector<uint8_t> entropy,nonce,reseed_entropy,reseed_additional,additional_a,additional_b,expected,actual_a,actual_b;
        bool match=ctrdrbg_test_from_hex(reseed_vectors[i].entropy,entropy)
                   &&ctrdrbg_test_from_hex(reseed_vectors[i].nonce,nonce)
                   &&ctrdrbg_test_from_hex(reseed_vectors[i].reseed_entropy,reseed_entropy)
                   &&ctrdrbg_test_from_hex(reseed_vectors[i].reseed_additional,reseed_additional)
                   &&ctrdrbg_test_from_hex(reseed_vectors[i].additional_a,additional_a)
                   &&ctrdrbg_test_from_hex(reseed_vectors[i].additional_b,additional_b)
                   &&ctrdrbg_test_from_hex(reseed_vectors[i].output,expected);
        hctr_drbg_context_t ctx;
        memset(&ctx,0,sizeof(ctx));
        actual_a.resize(expected.size());
        actual_b.resize(expected.size());
        match=match
              &&(hctr_drbg_instantiate(&ctx,reseed_vectors[i].key_bits,true,entropy.data(),entropy.size(),nonce.data(),nonce.size(),NULL,0)==0)
              &&(hctr_drbg_reseed(&ctx,reseed_entropy.data(),reseed_entropy.size(),reseed_additional.data(),reseed_additional.size())==0)
              &&(hctr_drbg_generate(&ctx,actual_a.data(),actual_a.size(),additional_a.data(),additional_a.size())==0)
              &&(hctr_drbg_generate(&ctx,actual_b.data(),actual_b.size(),additional_b.data(),additional_b.size())==0)
              &&ctrdrbg_test_equal(expected,actual_b.data(),actual_b.size());
        printf("ctr_drbg reseed vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
        hctr_drbg_cleanup(&ctx);
    }

    {
        std::vector<uint8_t> entropy,nonce,expected_a,expected_b,actual_a,actual_b;
        hctr_drbg_context_t first,second;
        memset(&first,0,sizeof(first));
        memset(&second,0,sizeof(second));
        bool match=ctrdrbg_test_from_hex("890eb067acf7382eff80b0c73bc872c6",entropy)
                   &&ctrdrbg_test_from_hex("aad471ef3ef1d203",nonce);
        expected_a.resize(16);
        expected_b.resize(16);
        actual_a.resize(16);
        actual_b.resize(16);
        match=match
              &&(hctr_drbg_instantiate(&first,128,true,entropy.data(),entropy.size(),nonce.data(),nonce.size(),NULL,0)==0)
              &&(hctr_drbg_instantiate(&second,128,true,entropy.data(),entropy.size(),nonce.data(),nonce.size(),NULL,0)==0)
              &&(hctr_drbg_generate(&first,expected_a.data(),expected_a.size(),NULL,0)==0)
              &&(hctr_drbg_generate(&second,actual_a.data(),actual_a.size(),NULL,0)==0)
              &&(hctr_drbg_generate(&first,expected_b.data(),expected_b.size(),NULL,0)==0)
              &&(hctr_drbg_generate(&second,actual_b.data(),actual_b.size(),NULL,0)==0)
              &&(memcmp(expected_a.data(),actual_a.data(),actual_a.size())==0)
              &&(memcmp(expected_b.data(),actual_b.data(),actual_b.size())==0)
              &&(memcmp(expected_a.data(),expected_b.data(),expected_a.size())!=0);
        printf("ctr_drbg repeatability and state update: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
        hctr_drbg_cleanup(&first);
        hctr_drbg_cleanup(&second);
    }

    {
        hctr_drbg_context_t ctx;
        hctr_drbg_context_t saved;
        uint8_t entropy[16]= {0};
        uint8_t entropy_long[32]= {0};
        uint8_t nonce[8]= {0};
        uint8_t output[16];
        bool match=true;
        memset(&ctx,0,sizeof(ctx));
        memset(&saved,0,sizeof(saved));
        match=match&&(hctr_drbg_generate(&ctx,output,sizeof(output),NULL,0)!=0);
        match=match&&(hctr_drbg_instantiate(NULL,128,true,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hctr_drbg_instantiate(&ctx,0,true,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hctr_drbg_instantiate(&ctx,128,true,NULL,sizeof(entropy),nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hctr_drbg_instantiate(&ctx,128,true,entropy,0,nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hctr_drbg_instantiate(&ctx,128,true,entropy,sizeof(entropy),NULL,1,NULL,0)!=0);
        match=match&&(hctr_drbg_instantiate(&ctx,128,true,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,1)!=0);
        match=match&&(hctr_drbg_instantiate(&ctx,128,false,entropy,sizeof(entropy),NULL,0,NULL,0)!=0);
        match=match&&(hctr_drbg_reseed(&ctx,entropy,sizeof(entropy),NULL,0)!=0);
        match=match&&(hctr_drbg_instantiate(&ctx,128,true,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0)==0);
        match=match&&(hctr_drbg_generate(&ctx,NULL,0,NULL,0)!=0);
        match=match&&(hctr_drbg_generate(&ctx,output,0,NULL,0)!=0);
        match=match&&(hctr_drbg_generate(&ctx,output,sizeof(output),NULL,1)!=0);
        match=match&&(hctr_drbg_set_reseed_interval(&ctx,0)!=0);
        match=match&&(hctr_drbg_set_reseed_interval(&ctx,HCTR_DRBG_RESEED_INTERVAL)==0);
        match=match&&(hctr_drbg_set_reseed_interval(&ctx,HCTR_DRBG_RESEED_INTERVAL+1)!=0);
        match=match&&(hctr_drbg_reseed(&ctx,NULL,sizeof(entropy),NULL,0)!=0);
        match=match&&(hctr_drbg_reseed(&ctx,entropy,0,NULL,0)!=0);
        match=match&&(hctr_drbg_reseed(&ctx,entropy,sizeof(entropy)-1,NULL,0)!=0);
        match=match&&(hctr_drbg_reseed(&ctx,entropy,sizeof(entropy),NULL,1)!=0);
        /* 熵输入不得低于安全强度(key_bits/8)。 */
        match=match&&(hctr_drbg_instantiate(&ctx,128,true,entropy,15,nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hctr_drbg_instantiate(&ctx,192,true,entropy_long,23,nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hctr_drbg_instantiate(&ctx,256,true,entropy_long,31,nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hctr_drbg_instantiate(&ctx,128,true,entropy,16,nonce,sizeof(nonce),NULL,0)==0);
        std::vector<uint8_t> too_long(HCTR_DRBG_MAX_OUTPUT_LENGTH+1);
        saved=ctx;
        match=match&&(hctr_drbg_generate(&ctx,too_long.data(),too_long.size(),NULL,0)!=0);
        match=match&&ctrdrbg_test_state_equal(ctx,saved);
        printf("ctr_drbg error parameters and state preservation: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
        hctr_drbg_cleanup(&ctx);
    }

    {
        hctr_drbg_context_t ctx;
        uint8_t entropy[16]= {0};
        uint8_t nonce[8]= {0};
        uint8_t output[16];
        bool match=true;
        memset(&ctx,0,sizeof(ctx));
        match=match&&(hctr_drbg_instantiate(&ctx,128,true,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0)==0);
        match=match&&(hctr_drbg_set_reseed_interval(&ctx,1)==0);
        match=match&&(hctr_drbg_generate(&ctx,output,sizeof(output),NULL,0)==0);
        match=match&&(hctr_drbg_generate(&ctx,output,sizeof(output),NULL,0)==-2);
        match=match&&(hctr_drbg_reseed(&ctx,entropy,sizeof(entropy),NULL,0)==0);
        match=match&&(hctr_drbg_generate(&ctx,output,sizeof(output),NULL,0)==0);
        printf("ctr_drbg reseed interval: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
        hctr_drbg_cleanup(&ctx);
    }

    {
        hctr_drbg_context_t ctx;
        uint8_t entropy[16]= {0};
        uint8_t nonce[8]= {0};
        uint8_t output[16];
        bool match=true;
        memset(&ctx,0,sizeof(ctx));
        match=match&&(hctr_drbg_instantiate(&ctx,128,true,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0)==0);
        hctr_drbg_cleanup(&ctx);
        match=match&&ctrdrbg_test_is_zero(ctx);
        match=match&&(hctr_drbg_generate(&ctx,output,sizeof(output),NULL,0)!=0);
        printf("ctr_drbg cleanup: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hctrdrbg_test(argc,argv);
}
