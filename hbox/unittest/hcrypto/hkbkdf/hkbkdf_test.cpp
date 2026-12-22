/*
 * hbox 单元测试
 * KBKDF(SP 800-108)测试，Counter模式向量来自OpenSSL evpkdf_kbkdf_counter.txt，
 * Double-Pipeline模式向量来自NIST SP 800-108 CAVP。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool kbkdf_test_from_hex(const char *hex,std::vector<uint8_t> &output)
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

static bool kbkdf_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

int hkbkdf_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    struct counter_vector_t
    {
        hhkdf_hash_t hash;
        uint32_t r_bits;
        const char *key;
        const char *context;
        const char *output;
    };
    static const counter_vector_t counter_vectors[]=
    {
        {HHKDF_HASH_SHA256,8,"3edc6b5b8f7aadbd713732b482b8f979286e1ea3b8f8f99c30c884cfe3349b83","98e9988bb4cc8b34d7922e1c68ad692ba2a1d9ae15149571675f17a77ad49e80c8d2a85e831a26445b1f0ff44d7084a17206b4896c8112daad18605a","6c037652990674a07844732d0ad985f9"},
        {HHKDF_HASH_SHA256,16,"743434c930fe923c350ec202bef28b768cd6062cf233324e21a86c31f9406583","9bdb8a454bd55ab30ced3fd420fde6d946252c875bfe986ed34927c7f7f0b106dab9cc85b4c702804965eb24c37ad883a8f695587a7b6094d3335bbc","19c8a56db1d2a9afb793dc96fbde4c31"},
        {HHKDF_HASH_SHA256,24,"388e93e0273e62f086f52f6f5369d9e4626d143dce3b6afc7caf2c6e7344276b","697bb34b3fbe6853864cac3e1bc6c8c44a4335565479403d949fcbb5e2c1795f9a3849df743389d1a99fe75ef566e6227c591104122a6477dd8e8c8e","d697442b3dd51f96cae949586357b9a6"},
        {HHKDF_HASH_SHA256,32,"dd1d91b7d90b2bd3138533ce92b272fbf8a369316aefe242e659cc0ae238afe0","01322b96b30acd197979444e468e1c5c6859bf1b1cf951b7e725303e237e46b864a145fab25e517b08f8683d0315bb2911d80a0e8aba17f3b413faac","10621342bfb0fd40046c0e29f2cfdbf0"},
        {HHKDF_HASH_SHA384,8,"0be1999848a7a14a555649048fcadf2f644304d163190dc9b23a21b80e3c8c373515d6267d9c5cfd31b560ffd6a2cd5c","11340cfbdb40f20f84cac4b8455bdd76c730adcecd0484af9011bacd46e22ff2d87755dfb4d5ba7217c37cb83259bdbe0983cc716adc2e6c826ed53c","c2ea7454de25afb27065f4676a392385"},
        {HHKDF_HASH_SHA384,16,"26ef897e4b617b597f766ec8d8ccf44c543e790a7d218f029dcb4a3695ae2caccce9d3e935f6741581f2f53e49cd46f8","bc2c728f9dc6db426dd4e85fdb493826a31fec0607644209f9bf2264b6401b5db3004c1a76aa08d93f08d3d9e2ba434b682e480004fb0d9271a8e8cd","a43d31f07f0ee484455ae11805803f60"},
        {HHKDF_HASH_SHA384,24,"4fab4f1e3512b5f443ec31d2f6425d5f0fc13a5f82c83f72788a48a1bd499495ff18fb7acc0d4c1666c99db12e28f725","f0f010f99fbd8ec1bd0f23cd12bb41b2b8acb8713bb031f927e439f616e6ae27aed3f5582f8206893deea1204df125cedce35ce2b01b32bcefb388fd","c3c263b5aa6d0cfe5304a7c9d21a44ba"},
        {HHKDF_HASH_SHA384,32,"216ed044769c4c3908188ece61601af8819c30f501d12995df608e06f5e0e607ab54f542ee2da41906dfdb4971f20f9d","638e9506a2c7be69ea346b84629a010c0e225b7548f508162c89f29c1ddbfd70472c2b58e7dc8aa6a5b06602f1c8ed4948cda79c62708218e26ac0e2","d4b144bb40c7cabed13963d7d4318e72"},
        {HHKDF_HASH_SHA512,8,"6ea2c385bb3e7bbafc2225cee1d3ee103ce300c1fdf033d0c1e99c57e6a596e037020838e857c0434040b58a5ca5410be672b888ef9955bdd54eb6a67416ff6a","be119901ed8679b243508b97663f35da322774d7d2012d6557da6657c1176a115ebc73b0f1bfa1dba6b8c3b124f0a47cff2998b230c955b0ea809784","e0755fa6f116ef7a8e8361f47fd57511"},
        {HHKDF_HASH_SHA512,16,"bb0c55c7201ceb2e1369a6c49e2cdc1ae5e4cd1d64638105072c3a9172b2fa6a127c4d6d55132585fb2644b5ae3cf9d347875e0d0bf80945eaabef3b4319605e","89bf925033f00635c100e2c88a98ad9f08cd6a002b934617d4ebfffc0fe9bca1d19bd942da3704da127c7493cc62c67f507c415e4cb67d7d0be70005","05efd62522beb9bfff6492ecd24501a7"},
        {HHKDF_HASH_SHA512,24,"d10933b0683f6787c33eccea1c311b8444270504fb3980bfd56443ba4068722184c31541d9174f71068b7789440bc34cec456e115067f9c65a5f2883c6868204","dcb2ea8d715821d6393bd49a3e35f69a6c2519edb614f80fbc3f7ae1d65ff4a04c499e75d08819a09092ddaadba510e03cb2ac898804590dbd61fb7e","876d73040d03d569e2fcae33b241d98e"},
        {HHKDF_HASH_SHA512,32,"dd5dbd45593ee2ac139748e7645b450f223d2ff297b73fd71cbcebe71d41653c950b88500de5322d99ef18dfdd30428294c4b3094f4c954334e593bd982ec614","b50b0c963c6b3034b8cf19cd3f5c4ebe4f4985af0c03e575db62e6fdf1ecfe4f28b95d7ce16df85843246e1557ce95bb26cc9a21974bbd2eb69e8355","e5993bf9bd2aa1c45746042e12598155"}
    };

    for(size_t i=0; i<sizeof(counter_vectors)/sizeof(counter_vectors[0]); i++)
    {
        std::vector<uint8_t> key,context,expected,actual;
        bool match=kbkdf_test_from_hex(counter_vectors[i].key,key)
                   &&kbkdf_test_from_hex(counter_vectors[i].context,context)
                   &&kbkdf_test_from_hex(counter_vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hkbkdf(counter_vectors[i].hash,HKBKDF_MODE_COUNTER,key.data(),key.size(),NULL,0,context.data(),context.size(),NULL,0,counter_vectors[i].r_bits,false,false,actual.data(),actual.size())==0)
              &&kbkdf_test_equal(expected,actual.data(),actual.size());
        printf("kbkdf counter vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    struct fixed_vector_t
    {
        uint32_t r_bits;
        bool include_l;
        bool include_separator;
        const char *output;
    };
    static const fixed_vector_t fixed_vectors[]=
    {
        {32,true,false,"1e77b469179306f9f394d3e25e056432149e96f3880e3b1beecffb84abb8fd3c"},
        {32,false,true,"a233c777026591cabce030beeeaca9573ec47218119bbbfa7168d96b0e3a59ed"},
        {32,true,true,"96f1e244a4fc3d6d1f720268ca947af600a3bf6f239ee5ec80aa3831c375fe3f"}
    };
    for(size_t i=0; i<sizeof(fixed_vectors)/sizeof(fixed_vectors[0]); i++)
    {
        std::vector<uint8_t> key,label,context,expected,actual;
        bool match=kbkdf_test_from_hex("dd1d91b7d90b2bd3138533ce92b272fbf8a369316aefe242e659cc0ae238afe0",key)
                   &&kbkdf_test_from_hex("4c6162656c",label)
                   &&kbkdf_test_from_hex("01322b96b30acd197979444e468e1c5c6859bf1b1cf951b7e725303e237e46b864a145fab25e517b08f8683d0315bb2911d80a0e8aba17f3b413faac",context)
                   &&kbkdf_test_from_hex(fixed_vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hkbkdf(HHKDF_HASH_SHA256,HKBKDF_MODE_COUNTER,key.data(),key.size(),label.data(),label.size(),context.data(),context.size(),NULL,0,fixed_vectors[i].r_bits,fixed_vectors[i].include_l,fixed_vectors[i].include_separator,actual.data(),actual.size())==0)
              &&kbkdf_test_equal(expected,actual.data(),actual.size());
        printf("kbkdf fixed input vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    struct feedback_vector_t
    {
        uint32_t r_bits;
        const char *iv;
        const char *output;
    };
    static const feedback_vector_t feedback_vectors[]=
    {
        {8,"000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f","232bcded851cbb3e7e378512f02117189efb546a128aa09ebfa1d93ec15ee0fd"},
        {32,"000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f","b676de8a74e6c5178f98edd79985bc8a475f8bfd1e07996737b9f944154f3ed0"}
    };
    for(size_t i=0; i<sizeof(feedback_vectors)/sizeof(feedback_vectors[0]); i++)
    {
        std::vector<uint8_t> key,context,iv,expected,actual;
        bool match=kbkdf_test_from_hex("dd1d91b7d90b2bd3138533ce92b272fbf8a369316aefe242e659cc0ae238afe0",key)
                   &&kbkdf_test_from_hex("01322b96b30acd197979444e468e1c5c6859bf1b1cf951b7e725303e237e46b864a145fab25e517b08f8683d0315bb2911d80a0e8aba17f3b413faac",context)
                   &&kbkdf_test_from_hex(feedback_vectors[i].iv,iv)
                   &&kbkdf_test_from_hex(feedback_vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hkbkdf(HHKDF_HASH_SHA256,HKBKDF_MODE_FEEDBACK,key.data(),key.size(),NULL,0,context.data(),context.size(),iv.data(),iv.size(),feedback_vectors[i].r_bits,false,false,actual.data(),actual.size())==0)
              &&kbkdf_test_equal(expected,actual.data(),actual.size());
        printf("kbkdf feedback vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    struct double_pipeline_vector_t
    {
        uint32_t r_bits;
        const char *key;
        const char *fixed;
        const char *output;
    };
    static const double_pipeline_vector_t double_pipeline_vectors[]=
    {
        {8,"abd3b2464d5312d8cb2807ef4e3bf7cf91c7e4e990adac11f29afa513934cd08","5872e2962f8467f7895189abb7d1f5f2d301498ac2f9de8faaac4a4e79b3a2b5ded58aed6d619e12045a0273df9845750a50a3","da7e3b5c5d5b3c8623ce56d855e0737dd6f086d96054ebc1a588a147e7a68a157bd2abddbe1fccadc4499782e763908a914005f2767dca36395abec5efb39cb7"},
        {16,"18d898675ddae58d5fd003129e67258416f720c469ad32a33413d1f5ec4f9659","f58829b5e94da7a8fe7f0aab6bcc7e6d5faf420d558e911a8ab8af0f30f23fdeef95dfd67b2c7bae99652bf05f7e45d75e00ba","d05c06a1b82d8fca328bbefff2ee4e6c3e5379160cfb926d25ec2a659c1e76c59b723348512da475108f843e69e7fb73092b51133ac0e51a91043256bbf88c93"},
        {24,"b9ae7bfefd01bd135efef7b58058d7a8be563b471124efa4eacca983cd56a921","d39a29c988bce8c616c9eed55d2a4b7c44337cb8afc4b72aaf0230ba9b31bbfd25bfe442ba1f1f341ab992c9db1b974efa86f4","b4f293e997de0907df297aad03693bcca7623c12446c3efb45414271fb845574eb69065b5f4f23a0d61d22d03a94d6b72e545c2fcbfd102cf4dd757d4234f895"},
        {32,"02d36fa021c20ddbdee469f0579468bae5cb13b548b6c61cdf9d3ec419111de2","85abe38bf265fbdc6445ae5c71159f1548c73b7d526a623104904a0f8792070b3df9902b9669490425a385eadb0f9c76e46f0f","d69f74f518c9f64f90a0beebab69f689b73b5c13eb0f860a95cad7d9814f8c506eb7b179a5c5b4466a9ec154c3bf1c13efd6ec0d82b02c29af2c690299edc453"},
        {8,"e392adfbcc3e166497d0a8777ac3f1c2b2e3aa2c8ab7c323cd79ac932dbb79e7","4ed2741889e9f8673db4add6e8c3f8bbea0c1c31094aadc2d9f8c9acc7131e04c6631f6c70b7b87bab74906ea9415e88418176","77d8d2de1949ba908c20ee96ee8926bd30ccd871bac7c5a179ef9ed47e199a86e1a74e33b60b7341a2596522f730a0655402138e7e24cadeb963982899d8fc16e1928237e992"},
        {32,"40da26dc85fc48a30a52fb7bc8d6db7dd18cb57eb0de5c9b210b5d574dde358b","a166a4e1b63f753ae8f6850c7cf96ff8e83b22eced5dd458af592bb26e3a1d51c85eefc39accd2805095d3288d4b0d0cb996a1","4d515afd94a115e504ed265dbbe019f1405b4b7ab351e6d496b6b9c15ae7601905eaa123b80c9855fdd458f9871f7ec2d16e05bf8991f8165c9faf916d2c62bcfb34f0638a2f8c95a5b4b720123719988c5b6fd436858f3df65c4e22fec179cd065ea5cb8551c4582f65ff4f7eae9a3fda752ae862812016aa76343c5b6040d921f14f772d2fa9dba65094b244e770965629829dd14a9af537e80ca2122eb71e9b4b1c8e25dfe3b53155d969e596095675ca8dc67c12e11e7d950f219cad5e0bef3d6668becac52140b9c153897466331ddaedac6d0ae68672e99cae96f6a021686d4fc2f1c9febacf8bc9005e4afb9a5d24a15aa2d7afe1adcad43dc346b09d"}
    };
    for(size_t i=0; i<sizeof(double_pipeline_vectors)/sizeof(double_pipeline_vectors[0]); i++)
    {
        std::vector<uint8_t> key,fixed,expected,actual;
        bool match=kbkdf_test_from_hex(double_pipeline_vectors[i].key,key)
                   &&kbkdf_test_from_hex(double_pipeline_vectors[i].fixed,fixed)
                   &&kbkdf_test_from_hex(double_pipeline_vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hkbkdf(HHKDF_HASH_SHA256,HKBKDF_MODE_DOUBLE_PIPELINE,key.data(),key.size(),NULL,0,fixed.data(),fixed.size(),NULL,0,double_pipeline_vectors[i].r_bits,false,false,actual.data(),actual.size())==0)
              &&kbkdf_test_equal(expected,actual.data(),actual.size());
        printf("kbkdf double-pipeline CAVP vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    struct double_pipeline_fixed_vector_t
    {
        uint32_t r_bits;
        const char *label;
        const char *context;
        bool include_l;
        bool include_separator;
        const char *output;
    };
    static const double_pipeline_fixed_vector_t double_pipeline_fixed_vectors[]=
    {
        {8,"4c6162656c","01322b96b30acd197979444e468e1c5c6859bf1b1cf951b7e725303e237e46b864a145fab25e517b08f8683d0315bb2911d80a0e8aba17f3b413faac",true,true,"bc60d83d868ad4053be2d0ae525127e0b63e66c6a32e2eb4c9bbc2d138ff0a67f01f04dc3f0291507543e8e86d8b5ac87bf3c2e31b4d0060f2366bd9bf383400c17c29d67ba9"},
        {16,"4c6162656c2d3136","00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff0011223344556677",true,false,"896dd8843723944d31c72b82e98c41661fd6a392c69c35e0f55610926b8ef4c58d0afcbdb47a5c217be1c997d28dc1eee81d4a9a14320786d5e46e37269669443c25eea396e69ba88c80a761793c08dcbf5eca41d6c8b63729191ee4d6e22a79"},
        {32,NULL,"cafebabef00d",false,true,"805073daf35e63acd79e6442a111f785a690b6a11334f908566e345f781e545e7ca2f1846625f22512e17b937241b1af"},
        {16,NULL,"",false,true,"83330a7904eb0cbc8a319c54c858911c4c7cd81bd81a3566b1e29b5c34aebdc2"}
    };
    for(size_t i=0; i<sizeof(double_pipeline_fixed_vectors)/sizeof(double_pipeline_fixed_vectors[0]); i++)
    {
        std::vector<uint8_t> key,label,context,expected,actual;
        bool match=kbkdf_test_from_hex("dd1d91b7d90b2bd3138533ce92b272fbf8a369316aefe242e659cc0ae238afe0",key)
                   &&(double_pipeline_fixed_vectors[i].label==NULL || kbkdf_test_from_hex(double_pipeline_fixed_vectors[i].label,label))
                   &&kbkdf_test_from_hex(double_pipeline_fixed_vectors[i].context,context)
                   &&kbkdf_test_from_hex(double_pipeline_fixed_vectors[i].output,expected);
        actual.resize(expected.size());
        const uint8_t *label_data=(double_pipeline_fixed_vectors[i].label==NULL)?NULL:label.data();
        size_t label_length=(double_pipeline_fixed_vectors[i].label==NULL)?0:label.size();
        match=match
              &&(hkbkdf(HHKDF_HASH_SHA256,HKBKDF_MODE_DOUBLE_PIPELINE,key.data(),key.size(),label_data,label_length,context.data(),context.size(),NULL,0,double_pipeline_fixed_vectors[i].r_bits,double_pipeline_fixed_vectors[i].include_l,double_pipeline_fixed_vectors[i].include_separator,actual.data(),actual.size())==0)
              &&kbkdf_test_equal(expected,actual.data(),actual.size());
        printf("kbkdf double-pipeline fixed-input vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    {
        uint8_t key[32]= {0};
        uint8_t context[32]= {0};
        uint8_t output[32];
        bool match=true;
        match=match&&(hkbkdf(HHKDF_HASH_SHA256,HKBKDF_MODE_COUNTER,NULL,0,NULL,0,context,sizeof(context),NULL,0,8,false,false,output,sizeof(output))!=0);
        match=match&&(hkbkdf((hhkdf_hash_t)0,HKBKDF_MODE_COUNTER,key,sizeof(key),NULL,0,context,sizeof(context),NULL,0,8,false,false,output,sizeof(output))!=0);
        match=match&&(hkbkdf(HHKDF_HASH_SHA256,(hkbkdf_mode_t)0,key,sizeof(key),NULL,0,context,sizeof(context),NULL,0,8,false,false,output,sizeof(output))!=0);
        match=match&&(hkbkdf(HHKDF_HASH_SHA256,HKBKDF_MODE_COUNTER,key,sizeof(key),NULL,0,context,sizeof(context),NULL,0,7,false,false,output,sizeof(output))!=0);
        match=match&&(hkbkdf(HHKDF_HASH_SHA256,HKBKDF_MODE_COUNTER,key,sizeof(key),NULL,0,context,sizeof(context),output,1,8,false,false,output,sizeof(output))!=0);
        match=match&&(hkbkdf(HHKDF_HASH_SHA256,HKBKDF_MODE_COUNTER,key,sizeof(key),NULL,0,context,sizeof(context),NULL,0,8,false,false,NULL,sizeof(output))!=0);
        match=match&&(hkbkdf(HHKDF_HASH_SHA256,HKBKDF_MODE_COUNTER,key,sizeof(key),NULL,0,context,sizeof(context),NULL,0,8,false,false,output,0)!=0);
        std::vector<uint8_t> too_many(255*32+1);
        match=match&&(hkbkdf(HHKDF_HASH_SHA256,HKBKDF_MODE_COUNTER,key,sizeof(key),NULL,0,context,sizeof(context),NULL,0,8,false,false,too_many.data(),too_many.size())!=0);
        match=match&&(hkbkdf(HHKDF_HASH_SHA256,HKBKDF_MODE_DOUBLE_PIPELINE,key,sizeof(key),NULL,0,context,sizeof(context),NULL,0,8,false,false,too_many.data(),too_many.size())!=0);
        match=match&&(hkbkdf(HHKDF_HASH_SHA256,HKBKDF_MODE_FEEDBACK,key,sizeof(key),NULL,0,context,sizeof(context),output,31,32,false,false,output,sizeof(output))!=0);
        match=match&&(hkbkdf(HHKDF_HASH_SHA256,HKBKDF_MODE_COUNTER,key,sizeof(key),NULL,0,context,sizeof(context),output,32,32,false,false,output,sizeof(output))!=0);
        printf("kbkdf error parameters: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hkbkdf_test(argc,argv);
}
