/*
 * hbox 单元测试
 * HMAC-DRBG(SP 800-90A)测试。
 * 固定输出向量来自NIST CAVP(HMAC_DRBG.rsp)。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "hbox.h"

static bool hmacdrbg_test_from_hex(const char *hex,std::vector<uint8_t> &output)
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

static bool hmacdrbg_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

static bool hmacdrbg_test_state_equal(const hhmac_drbg_context_t &first,const hhmac_drbg_context_t &second)
{
    return (first.initialized==second.initialized)
           &&(first.hash==second.hash)
           &&(first.hash_length==second.hash_length)
           &&(first.reseed_counter==second.reseed_counter)
           &&(first.reseed_interval==second.reseed_interval)
           &&(memcmp(first.k,second.k,sizeof(first.k))==0)
           &&(memcmp(first.v,second.v,sizeof(first.v))==0);
}

static bool hmacdrbg_test_is_zero(const hhmac_drbg_context_t &ctx)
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

struct hmacdrbg_test_vector_t
{
    hhkdf_hash_t hash;
    const char *entropy;
    const char *nonce;
    const char *personalization;
    const char *additional_a;
    const char *additional_b;
    const char *output;
};

int hhmacdrbg_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    static const hmacdrbg_test_vector_t vectors[]=
    {
        {HHKDF_HASH_SHA1,"e91b63309e93d1d08e30e8d556906875","f59747c468b0d0da","","","","b7928f9503a417110788f9d0c2585f8aee6fb73b220a626b3ab9825b7a9facc79723d7e1ba9255e40e65c249b6082a7bc5e3f129d3d8f69b04ed1183419d6c4f2a13b304d2c5743f41c8b0ee73225347"},
        {HHKDF_HASH_SHA224,"a76e77a969ab92645181f0157802523746c34bf321867641","051ed6ba39368033adc93d4e","","","","8925987db5566e60520f09bdddab488292bed92cd385e5b6fc223e1919640b4e34e34575033e56c0a8f608be21d3d221c67d39abec98d81312f3a2653d55ffbf44c337c82bed314c211be23ec394399ba351c4687dce649e7c2a1ba7b0b5dab125671b1bcf9008da65cad612d95ddc92"},
        {HHKDF_HASH_SHA256,"ca851911349384bffe89de1cbdc46e6831e44d34a4fb935ee285dd14b71a7488","659ba96c601dc69fc902940805ec0ca8","","","","e528e9abf2dece54d47c7e75e5fe302149f817ea9fb4bee6f4199697d04d5b89d54fbb978a15b5c443c9ec21036d2460b6f73ebad0dc2aba6e624abf07745bc107694bb7547bb0995f70de25d6b29e2d3011bb19d27676c07162c8b5ccde0668961df86803482cb37ed6d5c0bb8d50cf1f50d476aa0458bdaba806f48be9dcb8"},
        {HHKDF_HASH_SHA384,"a1dc2dfeda4f3a1124e0e75ebfbe5f98cac11018221dda3fdcf8f9125d68447a","bae5ea27166540515268a493a96b5187","","","","228293e59b1e4545a4ff9f232616fc5108a1128debd0f7c20ace837ca105cbf24c0dac1f9847dafd0d0500721ffad3c684a992d110a549a264d14a8911c50be8cd6a7e8fac783ad95b24f64fd8cc4c8b649eac2b15b363e30df79541a6b8a1caac238949b46643694c85e1d5fcbcd9aaae6260acee660b8a79bea48e079ceb6a5eaf4993a82c3f1b758d7c53e3094eeac63dc255be6dcdcc2b51e5ca45d2b20684a5a8fa5806b96f8461ebf51bc515a7dd8c5475c0e70f2fd0faf7869a99ab6c"},
        {HHKDF_HASH_SHA512,"35049f389a33c0ecb1293238fd951f8ffd517dfde06041d32945b3e26914ba15","f7328760be6168e6aa9fb54784989a11","","","","e76491b0260aacfded01ad39fbf1a66a88284caa5123368a2ad9330ee48335e3c9c9ba90e6cbc9429962d60c1a6661edcfaa31d972b8264b9d4562cf18494128a092c17a8da6f3113e8a7edfcd4427082bd390675e9662408144971717303d8dc352c9e8b95e7f35fa2ac9f549b292bc7c4bc7f01ee0a577859ef6e82d79ef23892d167c140d22aac32b64ccdfeee2730528a38763b24227f91ac3ffe47fb11538e435307e77481802b0f613f370ffb0dbeab774fe1efbb1a80d01154a9459e73ad361108bbc86b0914f095136cbe634555ce0bb263618dc5c367291ce0825518987154fe9ecb052b3f0a256fcc30cc14572531c9628973639beda456f2bddf6"},
        {HHKDF_HASH_SHA256,"5d3286bc53a258a53ba781e2c4dcd79a790e43bbe0e89fb3eed39086be34174b","c5422294b7318952ace7055ab7570abf","2dba094d008e150d51c4135bb2f03dcde9cbf3468a12908a1b025c120c985b9d","793a7ef8f6f0482beac542bb785c10f8b7b406a4de92667ab168ecc2cf7573c6","2238cdb4e23d629fe0c2a83dd8d5144ce1a6229ef41dabe2a99ff722e510b530","d04678198ae7e1aeb435b45291458ffde0891560748b43330eaf866b5a6385e74c6fa5a5a44bdb284d436e98d244018d6acedcdfa2e9f499d8089e4db86ae89a6ab2d19cb705e2f048f97fb597f04106a1fa6a1416ad3d859118e079a0c319eb95686f4cbcce3b5101c7a0b010ef029c4ef6d06cdfac97efb9773891688c37cf"},
        {HHKDF_HASH_SHA512,"e97a4631d0a08d549cde8af9a1aae058e3e9585575a726c76a27bc62bed18a4b","227221d5fe5a5db9810f9afe56a3ee78","94084b11d55e0f9c2ef577741753af66ad7a25b28524b50ea970105c3545e97d","24c81d4773938371b906cf4801957ac22f87432b9c8a84bc5ac04ad5b1cc3f57","c8c878451e2b76577c36393ca253888c1038885bbfdacd8539615a611e2ac00b","761422dea283262998c0ffffefc77de2d395c818b9cf1ac2bcd1153235e0d8b63199c51e195135a75f1f87b454484ecc560c532c7ba5923c9490a423c177453459d81efc38ce2939226043cb733062eae303a009b48ee0cf3c7e40abe2b57a70a6062c669a9fbff20b4c94b4ecbc5f744a80d7be8134359581d441da921737b1329470b214f3e679fb7ad48baf046bac59a36b5770806cdef28cc4a8fd0e049b924c3c9216e00ba63c2ff771d66b7520dd33a85382a84b622717e594e447c919926a5b2e94d490ee626da9df587fed674067917963fd51d383e55730c17a124555e2e46e1395c9920d07dae4d67ffee5c759b6a326eec6d7b3ba6dee012e4807"},
        {HHKDF_HASH_SHA256,"5cacc68165a2e2ee20812f35ec73a79dbf30fd475476ac0c44fc6174cdac2b55","6f885496c1e63af620becd9e71ecb824","e72dd8590d4ed5295515c35ed6199e9d211b8f069b3058caa6670b96ef1208d0","","","f1012cf543f94533df27fedfbf58e5b79a3dc517a9c402bdbfc9a0c0f721f9d53faf4aafdc4b8f7a1b580fcaa52338d4bd95f58966a243cdcd3f446ed4bc546d9f607b190dd69954450d16cd0e2d6437067d8b44d19a6af7a7cfa8794e5fbd728e8fb2f2e8db5dd4ff1aa275f35886098e80ff844886060da8b1e7137846b23b"}
    };

    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        std::vector<uint8_t> entropy,nonce,personalization,additional_a,additional_b,expected,actual_a,actual_b;
        bool match=hmacdrbg_test_from_hex(vectors[i].entropy,entropy)
                   &&hmacdrbg_test_from_hex(vectors[i].nonce,nonce)
                   &&hmacdrbg_test_from_hex(vectors[i].personalization,personalization)
                   &&hmacdrbg_test_from_hex(vectors[i].additional_a,additional_a)
                   &&hmacdrbg_test_from_hex(vectors[i].additional_b,additional_b)
                   &&hmacdrbg_test_from_hex(vectors[i].output,expected);
        hhmac_drbg_context_t ctx;
        memset(&ctx,0,sizeof(ctx));
        actual_a.resize(expected.size());
        actual_b.resize(expected.size());
        match=match
              &&(hhmac_drbg_instantiate(&ctx,vectors[i].hash,entropy.data(),entropy.size(),nonce.data(),nonce.size(),personalization.data(),personalization.size())==0)
              &&(hhmac_drbg_generate(&ctx,actual_a.data(),actual_a.size(),additional_a.data(),additional_a.size())==0)
              &&(hhmac_drbg_generate(&ctx,actual_b.data(),actual_b.size(),additional_b.data(),additional_b.size())==0)
              &&hmacdrbg_test_equal(expected,actual_b.data(),actual_b.size());
        printf("hmac_drbg vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
        hhmac_drbg_cleanup(&ctx);
    }

    {
        std::vector<uint8_t> entropy,nonce,expected_a,expected_b,actual_a,actual_b;
        hhmac_drbg_context_t first,second;
        memset(&first,0,sizeof(first));
        memset(&second,0,sizeof(second));
        bool match=hmacdrbg_test_from_hex("ca851911349384bffe89de1cbdc46e6831e44d34a4fb935ee285dd14b71a7488",entropy)
                   &&hmacdrbg_test_from_hex("659ba96c601dc69fc902940805ec0ca8",nonce);
        expected_a.resize(32);
        expected_b.resize(32);
        actual_a.resize(32);
        actual_b.resize(32);
        match=match
              &&(hhmac_drbg_instantiate(&first,HHKDF_HASH_SHA256,entropy.data(),entropy.size(),nonce.data(),nonce.size(),NULL,0)==0)
              &&(hhmac_drbg_instantiate(&second,HHKDF_HASH_SHA256,entropy.data(),entropy.size(),nonce.data(),nonce.size(),NULL,0)==0)
              &&(hhmac_drbg_generate(&first,expected_a.data(),expected_a.size(),NULL,0)==0)
              &&(hhmac_drbg_generate(&second,actual_a.data(),actual_a.size(),NULL,0)==0)
              &&(hhmac_drbg_generate(&first,expected_b.data(),expected_b.size(),NULL,0)==0)
              &&(hhmac_drbg_generate(&second,actual_b.data(),actual_b.size(),NULL,0)==0)
              &&(memcmp(expected_a.data(),actual_a.data(),actual_a.size())==0)
              &&(memcmp(expected_b.data(),actual_b.data(),actual_b.size())==0)
              &&(memcmp(expected_a.data(),expected_b.data(),expected_a.size())!=0);
        printf("hmac_drbg repeatability and state update: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
        hhmac_drbg_cleanup(&first);
        hhmac_drbg_cleanup(&second);
    }

    {
        std::vector<uint8_t> entropy,additional,first_output,second_output,reseeded_output;
        hhmac_drbg_context_t ctx;
        memset(&ctx,0,sizeof(ctx));
        bool match=hmacdrbg_test_from_hex("ca851911349384bffe89de1cbdc46e6831e44d34a4fb935ee285dd14b71a7488",entropy)
                   &&hmacdrbg_test_from_hex("0102030405060708",additional);
        first_output.resize(32);
        second_output.resize(32);
        reseeded_output.resize(32);
        match=match
              &&(hhmac_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,entropy.data(),entropy.size(),NULL,0,NULL,0)==0)
              &&(hhmac_drbg_generate(&ctx,first_output.data(),first_output.size(),NULL,0)==0)
              &&(hhmac_drbg_reseed(&ctx,entropy.data(),entropy.size(),additional.data(),additional.size())==0)
              &&(hhmac_drbg_generate(&ctx,second_output.data(),second_output.size(),NULL,0)==0)
              &&(hhmac_drbg_generate(&ctx,reseeded_output.data(),reseeded_output.size(),NULL,0)==0)
              &&(memcmp(first_output.data(),second_output.data(),first_output.size())!=0)
              &&(memcmp(second_output.data(),reseeded_output.data(),second_output.size())!=0);
        printf("hmac_drbg reseed state transition: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
        hhmac_drbg_cleanup(&ctx);
    }

    {
        hhmac_drbg_context_t ctx;
        hhmac_drbg_context_t saved;
        uint8_t entropy[32]= {0};
        uint8_t nonce[16]= {0};
        uint8_t output[32];
        bool match=true;
        memset(&ctx,0,sizeof(ctx));
        memset(&saved,0,sizeof(saved));
        match=match&&(hhmac_drbg_generate(&ctx,output,sizeof(output),NULL,0)!=0);
        match=match&&(hhmac_drbg_instantiate(NULL,HHKDF_HASH_SHA256,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hhmac_drbg_instantiate(&ctx,(hhkdf_hash_t)0,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hhmac_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,NULL,sizeof(entropy),nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hhmac_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,entropy,0,nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hhmac_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,entropy,sizeof(entropy),NULL,1,NULL,0)!=0);
        match=match&&(hhmac_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,1)!=0);
        match=match&&(hhmac_drbg_reseed(&ctx,entropy,sizeof(entropy),NULL,0)!=0);
        match=match&&(hhmac_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0)==0);
        match=match&&(hhmac_drbg_generate(&ctx,NULL,0,NULL,0)!=0);
        match=match&&(hhmac_drbg_generate(&ctx,output,0,NULL,0)!=0);
        match=match&&(hhmac_drbg_generate(&ctx,output,sizeof(output),NULL,1)!=0);
        match=match&&(hhmac_drbg_set_reseed_interval(&ctx,0)!=0);
        match=match&&(hhmac_drbg_set_reseed_interval(&ctx,HHMAC_DRBG_RESEED_INTERVAL)==0);
        match=match&&(hhmac_drbg_set_reseed_interval(&ctx,HHMAC_DRBG_RESEED_INTERVAL+1)!=0);
        match=match&&(hhmac_drbg_reseed(&ctx,NULL,sizeof(entropy),NULL,0)!=0);
        match=match&&(hhmac_drbg_reseed(&ctx,entropy,0,NULL,0)!=0);
        match=match&&(hhmac_drbg_reseed(&ctx,entropy,15,NULL,0)!=0);
        match=match&&(hhmac_drbg_reseed(&ctx,entropy,sizeof(entropy),NULL,1)!=0);
        /* 熵输入不得低于安全强度(hash_length/2)。 */
        match=match&&(hhmac_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,entropy,15,nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hhmac_drbg_instantiate(&ctx,HHKDF_HASH_SHA512,entropy,31,nonce,sizeof(nonce),NULL,0)!=0);
        match=match&&(hhmac_drbg_instantiate(&ctx,HHKDF_HASH_SHA512,entropy,32,nonce,sizeof(nonce),NULL,0)==0);
        std::vector<uint8_t> too_long(HHMAC_DRBG_MAX_OUTPUT_LENGTH+1);
        saved=ctx;
        match=match&&(hhmac_drbg_generate(&ctx,too_long.data(),too_long.size(),NULL,0)!=0);
        match=match&&hmacdrbg_test_state_equal(ctx,saved);
        printf("hmac_drbg error parameters and state preservation: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
        hhmac_drbg_cleanup(&ctx);
    }

    {
        hhmac_drbg_context_t ctx;
        uint8_t entropy[32]= {0};
        uint8_t nonce[16]= {0};
        uint8_t output[32];
        bool match=true;
        memset(&ctx,0,sizeof(ctx));
        match=match&&(hhmac_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0)==0);
        match=match&&(hhmac_drbg_set_reseed_interval(&ctx,1)==0);
        match=match&&(hhmac_drbg_generate(&ctx,output,sizeof(output),NULL,0)==0);
        match=match&&(hhmac_drbg_generate(&ctx,output,sizeof(output),NULL,0)==-2);
        match=match&&(hhmac_drbg_reseed(&ctx,entropy,sizeof(entropy),NULL,0)==0);
        match=match&&(hhmac_drbg_generate(&ctx,output,sizeof(output),NULL,0)==0);
        printf("hmac_drbg reseed interval: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
        hhmac_drbg_cleanup(&ctx);
    }

    {
        hhmac_drbg_context_t ctx;
        uint8_t entropy[32]= {0};
        uint8_t nonce[16]= {0};
        uint8_t output[32];
        bool match=true;
        memset(&ctx,0,sizeof(ctx));
        match=match&&(hhmac_drbg_instantiate(&ctx,HHKDF_HASH_SHA256,entropy,sizeof(entropy),nonce,sizeof(nonce),NULL,0)==0);
        hhmac_drbg_cleanup(&ctx);
        match=match&&hmacdrbg_test_is_zero(ctx);
        match=match&&(hhmac_drbg_generate(&ctx,output,sizeof(output),NULL,0)!=0);
        printf("hmac_drbg cleanup: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hhmacdrbg_test(argc,argv);
}
