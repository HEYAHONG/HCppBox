/*
 * hbox 单元测试
 * Streamlined NTRU Prime (sntrup761/sntrup857) 标准参数集已知答案、篡改与边界测试。
 * sntrup761 KAT 来源: NTRU Prime 官方 KAT (ntruprime.cr.yp.to) 随机种子生成的 pk/sk/ct/ss,
 * 与 Nettle testsuite sntrup761-tc0/tc1 一致; sntrup857 向量由按标准独立编写的 Python
 * 参考实现生成(Base Python 整数多项式/扩展欧几里得 + cryptography AES-CTR-DRBG),
 * 该参考实现同时复现了 sntrup761 官方 KAT。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "hbox.h"

static bool hsntrup_test_hex(const char *hex,uint8_t *output,size_t output_length)
{
    if((hex==NULL) || (output==NULL) || (strlen(hex)!=output_length*2))
    {
        return false;
    }
    for(size_t i=0; i<output_length; i++)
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

static bool hsntrup_test_sha256_matches(const uint8_t *data,size_t length,const char *expected_hex)
{
    uint8_t expected[32];
    uint8_t actual[32];
    if(!hsntrup_test_hex(expected_hex,expected,sizeof(expected)))
    {
        return false;
    }
    if(hsha2_sha256(data,length,actual)!=0)
    {
        return false;
    }
    return memcmp(actual,expected,sizeof(actual))==0;
}

static bool hsntrup_test_zero(const void *data,size_t length)
{
    const uint8_t *bytes=(const uint8_t *)data;
    for(size_t i=0; i<length; i++)
    {
        if(bytes[i]!=0)
        {
            return false;
        }
    }
    return true;
}

static bool hsntrup_test_nonzero(const void *data,size_t length)
{
    return !hsntrup_test_zero(data,length);
}

typedef struct hsntrup_test_vector
{
    const char *name;
    hsntrup_algorithm_t algorithm;
    size_t public_key_bytes;
    size_t secret_key_bytes;
    size_t ciphertext_bytes;
    size_t shared_secret_bytes;
    const char *seed_hex;
    const char *pk_sha256;
    const char *sk_sha256;
    const char *ct_sha256;
    const char *ss_hex;
    const char *encaps_ct_sha256;
    const char *encaps_ss_hex;
    const char *ct_hex;
    const char *reject_ss_hex;
} hsntrup_test_vector_t;

static const hsntrup_test_vector_t hsntrup_test_vectors[]=
{
    {
        "sntrup761-kat0",HSNTRUP_761,
        HSNTRUP_761_PUBLIC_KEY_BYTES,HSNTRUP_761_SECRET_KEY_BYTES,
        HSNTRUP_761_CIPHERTEXT_BYTES,HSNTRUP_761_SHARED_SECRET_BYTES,
        "061550234D158C5EC95595FE04EF7A25767F2E24CC2BC479D09D86DC9ABCFDE7056A8C266F9EF97ED08541DBD2E1FFA1",
        "d1736cf321592955c718fa191ef5b1137dd7593ff3b18d5ed733ac96e7d65ce9",
        "8f8f45cef184cc93e387edc54720102e7f95247ec052ad8440d65c932d4f973d",
        "beec3df6e2d1d64eb7fa4c95605ff32aff38ab0e23ff79ff61bbc9832c31e885",
        "344ca5e25f6da5ea95e4a695b1c5446eca9859334532e4a9537669f012c743a2",
        "6f2f75d295fd4d670ceb143811c7120ef59fa7064748229e947e9941b962b1fd",
        "eaa3fa44ed404a5e5f98a8605697bd5a195847052d737aae6e90ce89f5d0ff4c",
        "84f327d38929039ef84366ab796a96e6cc268454d5ad8d05410d3e969b6d228b6ced2cbad7bab3b4b7ee453747d3331d43b21cd2ecc3bf557d696e81773ee69f687fe1f61e63742af913a35418575467118409d4ffdbbac5ca062dff3f04d76154d17ec34212debfca967a91e461f73786d949d6a9765140b9dc7849639a487058f45dda919576090d35e783804ba7b8b33b5c6a8c1ebb7c39f042696cf9f2b624d26ea5d6d101489e242cc35126b573928b6b8bf9945269ad22e7da70ccb7dc374f75641978d5f6d5f540a1169eb098570a7cfd65c9257c4c196f42c6da4f4466d8f11a17c6a75a9bdd45b5ac77a8367b005ed22141a81b995a19e4dc9e6743b4b45e0329e7a00d3ff90c7a917cdc9ca75a34fffdd9a321751b5c8b2ab9e1ea037cf45c04b412a97f52e7c6d66508456d9117961257b4f50bb9f500de99b6f061c377d44f495d711ab2ed3e88ccf14df10f8c60bd00e29cd83ad160faef2984fac7e897cbb8cda144d50e4c1ad20238a2617598da6efe786aa82e0931b0b5d1a7fa024b856353afaedb0a1150a42da182353ce5a00403bb6b7a13effc14b0fd97e1117302ed8a66faaed88b43b34cfc73cb33e49a4c34d0bfdee2feadc2b4c8bb1ec41215586fc66550d496373305b99cee254eac71d3cdac689a777062acae65b031b5a1a973835be6a4bb061f178531c45de3b33e7763b483621821e037fe5ef48fd971d8d2befda63250e9b1181d8b8086bed9cda8cde6644cde8ebf7c1f1038afe798a2a4c492b603b7f4f8805d0fdf19d8274888cebec3043cc9acf024bd30d8b0d28d311985930110386598775cf84e0848b11e090905a65f56142fc17d2573536fc51e7d5b2e0ff7b09471155008561156fbaec215031ed0d844eb14d6c609173355fff8ae22c6e5bccd19b2832e5fbe625c2c0e516e1369d1fcf49a5fdbaf8cf572f04317db8ed70ee1605b96d077b4f054c72b139f5bcaa5bb627e39be5bcc97af922c5e70835bd918281b95e557fc86a43c75980a0d9f0f9162f230014cd867dd07db23260934546c04499d6b8627b8d5dec73fa45327f84983529baf3aa10e885724fe76055099d136ccaacc159b4ce38784404cc9b04723910f990af77c64d42a29d784fc897955758f1d2a12bb7c6f6a8e5b94efa740f662cf0da2d099c61ee1cc6b661a64f0887b805af53c7b64c4456daf228582c1b2212a8f718e56df6b72d7efa0c5d26582ce96aefce13cb2830c3fb32e5115aacc20d3a335f7a4c12e0cd1de532d8d9d42d69bc2d0be0ac7df3b8f416b9a53db261c47272725a8a88298678351b42103219092076b6ece744d993388a8f2c475079cb8bc4dc492a4797147c01ea3508225826f7a3d32bf502b0f4552f36fc9f6fb91e82db1949338b45436ec0ff63b53f900f27f8147d420f93d33c83794980e94143fd361f944ddb56d3114ee974c96a155",
        "545d214c0a8dc700beb8ca73f6d27345f3783965a8e583a1b60286cfdb7126fd"
    },

    {
        "sntrup761-kat1",HSNTRUP_761,
        HSNTRUP_761_PUBLIC_KEY_BYTES,HSNTRUP_761_SECRET_KEY_BYTES,
        HSNTRUP_761_CIPHERTEXT_BYTES,HSNTRUP_761_SHARED_SECRET_BYTES,
        "D81C4D8D734FCBFBEADE3D3F8A039FAA2A2C9957E835AD55B22E75BF57BB556AC81ADDE6AEEB4A5A875C3BFCADFA958F",
        "0957045d6d7f8863107eaec76158bb99c9e2db4b623ca4cb8a32dc14a0abddc8",
        "243b86261ba6aca015d41da37f87efd5b94ac391ebba936c579f39cc295f7f0a",
        "033ae13a0c75c54cc47a14cbfcab8f88ab9e2995528e00a71514e5ef6e3d3bd0",
        "16c15126f734e51268ba916ce3b39a72e171ae79b8c2b6a68b34ab0dc5621b7e",
        "4ac3f2a38e57d68e0d2085f257d6ce015f61615650ca35abc30eac31ab3e40da",
        "409912093663919b2feddbc77b286f36552c9a368919a43fcecc8aed63b8a314",
        "8ce9955f6dc23a0e49d9b263c43026609612696fd84d37dfa1192ba0d9412d2125e25a7c64209a92e5f1c6f170d5c4c891d5050e336f628544620d6b0a9c5058dbbb51c4f540ae3c19bd941e7cd3105a7bcd1774ff05b0b65e310a1d6f88253cfa36c2e7f34130b14613b188d8b9d6c9be040ce2446f33f75e2a61af7d7c11fff54505f1e1eee49172234915d722599c6bd77d0bcebec69435bac571a194939861ce3ed3960c0fd0fdb8d7cbd272659bbb881c29a70ecb62388062c4abb2a565a0d9ce73e23e9ca7d589de524e8289762499f867697003dbb87e1657313d05e5e8e7c7ff407df7931eb6842c825219369e92d2e65e29cfcf31dcd0f40706af8b4f70d9e8af6147ac7d8b1900773d9ee2ce6c4eec38c4ff44f2e397d95684ce5ee6fd5fe4975216819bae496d2ce888a6f630fe448a4872bbc5164a70a33a9988a3c4aea17a8688346191cd4be2f8d021cc97d5a20bffffc628ed6f267145c41bcfb83161c23262943b530df4bd4b6bdd85d78a2daf0499b8de97afe6191afd3a35e8268a4d08ec55dba8bec15bde4f823d4b3c62f7990ef7a655d03dd4897f640abdd60d58a3244f745cea09accdd56de4d8f08f43025e084e91634e25fc7b39bcaffc1803e8d4806786548263d6bf8d8acc84fa9a01d786f438fedb811df9fc0effcf9c6a787b17228b260d6acce43075e7f80cc57c682101cd9cdf12b2d3f931aaae1a2434aae772c11ccee49e2503dae5cbc98e41f6ad6e885b1f011e9883ce078b33d99fc41471cca14fc0dc12789464ce92b93a08e8f3d25822827a08273fa2e5114909f0d4a378a482f0ebdf781991e1e28b3f72cad3886575ff7e59f2b8607ce314d8292e27c1d6187ec5c76cb1347185d760d69f91b7f455dde52257b03cbb9845b78867eabaa28535b6dea69d14693666b1e978503f65412c5aff4afec1f537c416eac390d5eea0c3b4694db4fab95cac381d12f42f176f27a4bee0c0a0a458b51e5c71d82724593014c15430becdbb472659d91b093192590a43a6e56bb6ad3c6c5baa7aa49d888e1cfa656200680a31ecdb99a4b0109133523653d9769a945adec3890734841b94acc62a8ab0805f0e9e9e3b4471552da0b5e78935c149e3d4dfcb20f75bda04a86611b4192bc6af2b5c3c1c4424e40e8af9e1a7a3e57b9aaca0b730585931386329c19846d1bf091084c12380d7b2fb3348e7bc25ef9bc39feba174b8fc9a191a11c345e0e3cb3170593928429f0729bb96d771bafcb84633b80377658ebb5866631ae2ebae05940afdba13f34a0341e923ea2c31f11e2a1a421c4522ab50153a77b7950834cbf23a16d01462a0fcd270bcf66b9f6e0a5a39f5989d75643dfc8ec4d5b051ae94c6db74d7779c54016ead109d10ac190b07816cdcd2b8ec9bc596090df00fe23b4e862fe7e0d7ebcbf6b2a1a565435da662cb34489bb570286ba114f8",
        "73cb4c640038e7931988c02caa404396a371608ba76210f9fc46bd7d880350e2"
    },

    {
        "sntrup857-kat0",HSNTRUP_857,
        HSNTRUP_857_PUBLIC_KEY_BYTES,HSNTRUP_857_SECRET_KEY_BYTES,
        HSNTRUP_857_CIPHERTEXT_BYTES,HSNTRUP_857_SHARED_SECRET_BYTES,
        "061550234D158C5EC95595FE04EF7A25767F2E24CC2BC479D09D86DC9ABCFDE7056A8C266F9EF97ED08541DBD2E1FFA1",
        "675460990039aa0f9eccf8a0dac6d1ee5955ab96f5fd6b730fc335f5de22319c",
        "fdaa7c4676a5521f52603431e4520fb611c864e4417f98eef40ab58071025e6e",
        "08a32fa6eb2d9c3a6c66b09f269ec3b97e389ee369769f2fed3a0d9f87142fbe",
        "ba921cf057ba9900bb02b2f1972635344f35d7c8847e0a21be3db87324cf1938",
        "dd5154314740d2154793e1a0a6b6b86b1527a45f7c299c80471ad653269f2019",
        "94b77585808df1724c00371230f04f550916784a029bf4b6a110ff8e86294e75",
        "a3d8e984c05de5c4a79cf942cd91c01c7dae42b3a7a8eefe8e49a446e8339b2f380a7ad85ee435e137c62143bd4e9bf2f10760804fb34d16c49d8fece7f8a1694e4bf44e2d2ac9c77f497a60c60d5bfa298be5ab85be4fe5c7e5eddca01de8513849014cf5027e73effe0ea7e5a2c258a339f89ab6e6fe606a9866bee26a2deebe7bd27de4103afbf98c6399452a1f6ac88bc7c7a498cdb3891b30d69304c87f3b662b30b4b560c6dc7fbf06c7162701882a9a4e9e2295d3a501d1b011528405907671df1c001d4de4311bf286cf6b20b41c395318baf45a301689c07fdcbc12a89cf9e600f10bdac6d3ec97e398add5e2c462f5c89a22b7f6ef7ff3502195df8c15a5e1f0a5eb8c47c1467618a6426c4d1f288c2bddf5b7de30d72a2052b48f140c41c989e1cf83a8bac3542fa1bc12e2667c661c2ce9e7178199dd3ecf33cfb1f12200cce56da90319dd4e041dc3f78cd272d9dcbcaf5f8b87f1d5a7ac138a9020c07e67ff161674e4ced4ef8e7db7eddfdbeec2d9d32fccc62bcb1527cb01b752a09e331668ef1410ebd5be0c041acae0ae69d7568cd423056a0513999596486cc9bd8f8ad20c874be58c0bead0ba8a22f898eb066b6377c51cb4d7c8d23067e13fd5f4fa5eadd8543dd7cd5db0f75051c4db07305995a8dff6f5a0799a4835682a4aa63090245f1459b66e4fbbd5507cbf2dbb37a61b4d160d6bd2d8fff06b24a1a83aa8cb98437e5793b323dc9dae9bcd0d7c093cd770738249e57ab950ec0af951db35711b4fffd0d5e15fe57ef61f2306875051628b8029d638accc502b3a1c2d0f4783dd7768d1bec2407e2b5012aeb842479100c4aec393d1ffd67b1e8c6a57347e11a82eeb01eeadbf439676a664bc7df2c0d25061b48b566a4a66260261e3873fac3143ba4628c2510c14e27f4f9b3349a0f135cb649d8661cf64a60d36d5e73b9d2c873c04352ec5aa1cf747d7648579958bfdda8d65f2f4ababcd094d155e3e800c48a07b57a6c36404fda84be742f180fe9778d1c1fd0c00db50bd597c6877cfb2e9eb1373b27a28a496cb8182b6d96e885cae6c830c6ac451209b6e4006e59441627e344e12c0fd65ef5915993f63ebc1f43d5f22430c1dee2088497bf6f833c0eef23a7f8176bb46efcb057c14921c63a083fbe0385458f35b8aa193a5f7c937bb86d3d21cf404e60650c9f42bfb802da61411f0d4f8794fdcf506d63959e5b92940d33f79036f50390786fcbe6ca758737b1da6e3ad4865ae264b7f9b25ae10909633393140bf0ffd05f20a29711c528dfd64189e0e5f84312d54bda0680cf8f18c3b6981a437153c26b411243dc9bac825915c9659d7b68c30f1524e781e7a5ed6c163c1c56f82dd0a95cd0d79b83bb6828181bb37f8a3a42769e7d4c33312d355225f9724c7933fddee105336002e854c43c28e145094e5e8b14b4c92954fe5a289c60d496ff858ddeaa080946730df6d32e9b45ed36aee2fcbe2a9529a24bbe258696eb077f0d390bc4b0badf6003fc6510251d27ffe5c77fb601f37df29f221aa840464d7e0791e060a25d143a9609f4d5a135f498c13ae098aa855ff7cfd03709bf40a3ff5e3f8ed6fc4692f9e3112337552d1391c2b8d9f80d00d0e09c05372c6cf3cc7bb527a40afc18343dbe9f15289a578832f",
        "10145e155ee47909cf40301a68f9d4ef9c97d9f09a2f4564e2d6d472e5991672"
    },

    {
        "sntrup857-kat1",HSNTRUP_857,
        HSNTRUP_857_PUBLIC_KEY_BYTES,HSNTRUP_857_SECRET_KEY_BYTES,
        HSNTRUP_857_CIPHERTEXT_BYTES,HSNTRUP_857_SHARED_SECRET_BYTES,
        "D81C4D8D734FCBFBEADE3D3F8A039FAA2A2C9957E835AD55B22E75BF57BB556AC81ADDE6AEEB4A5A875C3BFCADFA958F",
        "0bad21d1cb688819047ced83f3e76dcd58ac836bd3f879bbe9cec0591a7ba74c",
        "8885316ec9e56f91a15120157b8fa5a731f57abf8ba81d55e73250bde7df96dc",
        "d91aaa1d7f5fac8653b226077ae7f6e1a5fec4f6978bed641c024d243bfb07fd",
        "9496d01589dda3eda8f38b81e9056134593c5a70519abdd9af528d0d559d9de3",
        "64c5a8658385c2562f88047d655a1b6ab6a90866593a89959ee334986176d053",
        "b0a891c62915a448efe27202a389c975c3d86d70257ab6f1f1797aaa38eddaa8",
        "fa36dd11f24ced3801f708d8d76346955304ab450e870426b0c546eaaf81e46d42ff543bb27622ae30ccc51685a908597a73ac48a6beccc743497f856e89d29ccb3cae15582d915a57899f3303b7a01187ef738f9df4bf4ff93f7a09b4e385c4a5c8907de9171c7ac73917cf7d88af4f388c6889d6a5fd86d17f094c7a49730ae27c30e4b60f9de5dd8a958ee014b460815056738fd5c6fa0738121f45a1dc3f16fcb8c61999a6958a6d330521d391b119f94bced817b0b5c5b39f78c5e12186806115ebf3e6c2e9e879a1e484b15e052fabe863b7beb609160ab25f0cd2a50d58cf1296f6549212e00bc851c0bc6191a5f8f1d2c643605ec6d6f9d11dd7c297b452eb97fd54109c5cf951c7713c4d4921b28327c7dccdb81a6d580b41dc0ddfa34cbb196c08fc089026615d8e30e0eb12299b7c0e63fc81faa10ce9242230c9391f00b402aceba0a598e77924cb699f5890b18d60e05c8741952d698db145adb33be108a56c88980e6c591be61af4bba667e9ea55ef467d0d0210dbcce48a4be483a71c7be7553227f65dd0d943901939333c3482a72238193c553b68193b498d89bb7a89a754c05b848bd66fd8e061701317cc348f6b906e7fb83c2303247fc2c3f2f7ae37a9ef3701c1892431b992869258156c07600c5d11bc0711a73e85ea150bd692798d7ecdfe2ac3018ab296dc6d8ae2f9c9d8ffdcd1bb2403f6164ce6e647f8b62f5c8f718c67a229c07cd6e3e0d03bffe24b82a774fe23ce3cbdd0cf3230309795468308cf4b971228563277abd6d914d8a9aa379d4573dc961de0f6c024735a2994c61a64acb2145bcbb0701ec0f70e350395393efd4023716580597e331fca366e2c1d7a1d9cd2adf488a31cbc139a1c9f8eb51a1fe8f0f43884e628fbf19bd7ec37c21c0f95c9b281e20462693f5ca562f4bc979c9520199271e411a0331e532802abc77f12f0e9c54f0e9997754e6faa32ce2a5c90a34250b5f66fb3d4291de3e79792a6644b85c9c298cd4b597bd30f16f519d1926eb1bdc14500825e67a25b0e86893dfa352e07b511bfe2d782d6a22fd4d8527f8e614c1b9a54bf90265f63a19c7786fa4362afb0d6e586c296f7473cb1b00dcd1e2432c5609c654d35397bdc9b2a61f03495e97021c8631d41142e59fad7b878895fd5e1f9363c14da64e50a462c3ba01b0483c9190bc9cf755098b1d23430b1a411a01f628b3ff0f591dde1aaac8138f899f3d46318edde0295701e5fbb93b8cedb4dad333bbc01dc9df30ec9953f8ca336a86b6a0182a632cc15e6aeab3c896404ae246635657196626cecab7bcc600020020bb5436a4d65414fbcf26e740da4daf1be787269a06e2ebbecfdb7b224048bad4f8e8bff739ff07b15bae5c1175d330e2cfd2b2963d5d14133c613b2c644cf3c3f2e5fc64a7c080bca342654c4c98a922e6522dae541b9e3e9f3dcf9dd80c0b9ea9fad7517d3db64958e34e4fcba635bd6ebd333ebd9b5f75e9e6870368422fe6c8512043c21a6eb5a50d3034744e3af96b843a603504d881644114f41b7c39a3367f42d7eee2b9c0a8cdeba01baacf5e0b5116d06a0ada2dab975d85a6643104de3c584d6682d1dc28b437cb8a9dc6e08b2e1da6beda54f2e6e34404ca3d22859be524f4365b3d387de03892ec681f6e4",
        "9f10925bda14849da8d4258e24a9bfa692e50d79e31f3fb3387d923a303a471f"

    },
};

static bool hsntrup_test_sizes(const hsntrup_test_vector_t *vector)
{
    return hsntrup_public_key_size(vector->algorithm)==vector->public_key_bytes
           && hsntrup_secret_key_size(vector->algorithm)==vector->secret_key_bytes
           && hsntrup_ciphertext_size(vector->algorithm)==vector->ciphertext_bytes
           && hsntrup_shared_secret_size(vector->algorithm)==vector->shared_secret_bytes
           && hsntrup_keypair_coins_size(vector->algorithm)==48
           && hsntrup_encaps_coins_size(vector->algorithm)==48;
}

static bool hsntrup_test_kat(const hsntrup_test_vector_t *vector)
{
    bool ok=true;
    std::vector<uint8_t> seed(48);
    std::vector<uint8_t> expected_ss(vector->shared_secret_bytes);
    std::vector<uint8_t> expected_ct(vector->ciphertext_bytes);
    std::vector<uint8_t> public_key(vector->public_key_bytes);
    std::vector<uint8_t> secret_key(vector->secret_key_bytes);
    std::vector<uint8_t> ciphertext(vector->ciphertext_bytes);
    std::vector<uint8_t> shared_secret(vector->shared_secret_bytes);
    std::vector<uint8_t> decaps_ss(vector->shared_secret_bytes);
    std::vector<uint8_t> expected_enc_ss(vector->shared_secret_bytes);

    ok=ok && hsntrup_test_hex(vector->seed_hex,seed.data(),seed.size());
    ok=ok && hsntrup_test_hex(vector->ss_hex,expected_ss.data(),expected_ss.size());
    ok=ok && hsntrup_test_hex(vector->encaps_ss_hex,expected_enc_ss.data(),expected_enc_ss.size());
    ok=ok && hsntrup_test_hex(vector->ct_hex,expected_ct.data(),expected_ct.size());
    ok=ok && hsntrup_test_sha256_matches(expected_ct.data(),expected_ct.size(),vector->ct_sha256);
    ok=ok && hsntrup_keypair_derand(vector->algorithm,public_key.data(),secret_key.data(),seed.data());
    ok=ok && hsntrup_test_sha256_matches(public_key.data(),public_key.size(),vector->pk_sha256);
    ok=ok && hsntrup_test_sha256_matches(secret_key.data(),secret_key.size(),vector->sk_sha256);
    ok=ok && hsntrup_decaps(vector->algorithm,decaps_ss.data(),expected_ct.data(),secret_key.data());
    ok=ok && (memcmp(decaps_ss.data(),expected_ss.data(),expected_ss.size())==0);
    ok=ok && hsntrup_encaps_derand(vector->algorithm,ciphertext.data(),shared_secret.data(),public_key.data(),seed.data());
    ok=ok && hsntrup_test_sha256_matches(ciphertext.data(),ciphertext.size(),vector->encaps_ct_sha256);
    ok=ok && (memcmp(shared_secret.data(),expected_enc_ss.data(),expected_enc_ss.size())==0);
    ok=ok && hsntrup_decaps(vector->algorithm,decaps_ss.data(),ciphertext.data(),secret_key.data());
    ok=ok && (memcmp(decaps_ss.data(),shared_secret.data(),shared_secret.size())==0);
    printf("hcrypto sntrup kat %s: %s\r\n",vector->name,ok?"ok":"failed");
    return ok;
}

static bool hsntrup_test_tamper(const hsntrup_test_vector_t *vector)
{
    bool ok=true;
    std::vector<uint8_t> seed(48);
    std::vector<uint8_t> public_key(vector->public_key_bytes);
    std::vector<uint8_t> secret_key(vector->secret_key_bytes);
    std::vector<uint8_t> ciphertext(vector->ciphertext_bytes);
    std::vector<uint8_t> shared_secret(vector->shared_secret_bytes);
    std::vector<uint8_t> decaps_ss(vector->shared_secret_bytes);
    std::vector<uint8_t> reject_a(vector->shared_secret_bytes);
    std::vector<uint8_t> reject_b(vector->shared_secret_bytes);
    std::vector<uint8_t> tmp_ct(vector->ciphertext_bytes);
    const size_t small_bytes=(vector->algorithm==HSNTRUP_761)?191:215;

    ok=ok && hsntrup_test_hex(vector->seed_hex,seed.data(),seed.size());
    ok=ok && hsntrup_keypair_derand(vector->algorithm,public_key.data(),secret_key.data(),seed.data());
    ok=ok && hsntrup_encaps_derand(vector->algorithm,ciphertext.data(),shared_secret.data(),public_key.data(),seed.data());
    ok=ok && hsntrup_decaps(vector->algorithm,decaps_ss.data(),ciphertext.data(),secret_key.data());
    ok=ok && (memcmp(decaps_ss.data(),shared_secret.data(),shared_secret.size())==0);

    const size_t offsets[]= {0,ciphertext.size()/2,ciphertext.size()-1};
    for(size_t i=0; ok && i<(sizeof(offsets)/sizeof(offsets[0])); i++)
    {
        memcpy(tmp_ct.data(),ciphertext.data(),ciphertext.size());
        uint8_t old=tmp_ct[offsets[i]];
        tmp_ct[offsets[i]]^=0x01;
        ok=ok && hsntrup_decaps(vector->algorithm,reject_a.data(),tmp_ct.data(),secret_key.data());
        ok=ok && hsntrup_decaps(vector->algorithm,reject_b.data(),tmp_ct.data(),secret_key.data());
        ok=ok && (memcmp(reject_a.data(),reject_b.data(),reject_a.size())==0);
        ok=ok && (memcmp(reject_a.data(),shared_secret.data(),reject_a.size())!=0);
        tmp_ct[offsets[i]]=old;
    }
    ok=ok && hsntrup_decaps(vector->algorithm,decaps_ss.data(),ciphertext.data(),secret_key.data());
    ok=ok && (memcmp(decaps_ss.data(),shared_secret.data(),shared_secret.size())==0);

    memset(tmp_ct.data(),0,tmp_ct.size());
    ok=ok && hsntrup_decaps(vector->algorithm,reject_a.data(),tmp_ct.data(),secret_key.data());
    ok=ok && hsntrup_test_nonzero(reject_a.data(),reject_a.size());
    ok=ok && (memcmp(reject_a.data(),shared_secret.data(),reject_a.size())!=0);
    memset(tmp_ct.data(),0xFF,tmp_ct.size());
    ok=ok && hsntrup_decaps(vector->algorithm,reject_b.data(),tmp_ct.data(),secret_key.data());
    ok=ok && hsntrup_test_nonzero(reject_b.data(),reject_b.size());
    ok=ok && (memcmp(reject_b.data(),reject_a.data(),reject_b.size())!=0);

    {
        std::vector<uint8_t> tampered_pk(public_key);
        tampered_pk[0]^=0x01;
        ok=ok && hsntrup_encaps_derand(vector->algorithm,tmp_ct.data(),reject_a.data(),tampered_pk.data(),seed.data());
        ok=ok && hsntrup_decaps(vector->algorithm,reject_b.data(),tmp_ct.data(),secret_key.data());
        ok=ok && (memcmp(reject_b.data(),reject_a.data(),reject_b.size())!=0);
    }
    {
        std::vector<uint8_t> tampered_sk(secret_key);
        tampered_sk[0]^=0x01;
        ok=ok && hsntrup_decaps(vector->algorithm,reject_a.data(),ciphertext.data(),tampered_sk.data());
        ok=ok && (memcmp(reject_a.data(),shared_secret.data(),reject_a.size())!=0);
    }
    {
        std::vector<uint8_t> noncanonical_sk(secret_key);
        for(size_t i=0; i<2*small_bytes; i++)
        {
            uint8_t mask=0xC0;
            while(mask>0)
            {
                if((noncanonical_sk[i]&mask)==0)
                {
                    noncanonical_sk[i]|=mask;
                }
                mask>>=2;
            }
        }
        ok=ok && hsntrup_decaps(vector->algorithm,decaps_ss.data(),ciphertext.data(),noncanonical_sk.data());
        ok=ok && (memcmp(decaps_ss.data(),shared_secret.data(),shared_secret.size())==0);
    }
    {
        std::vector<uint8_t> zero_pk(vector->public_key_bytes,0);
        std::vector<uint8_t> ff_pk(vector->public_key_bytes,0xFF);
        ok=ok && hsntrup_encaps_derand(vector->algorithm,tmp_ct.data(),reject_a.data(),zero_pk.data(),seed.data());
        ok=ok && hsntrup_test_nonzero(tmp_ct.data(),tmp_ct.size());
        ok=ok && hsntrup_encaps_derand(vector->algorithm,tmp_ct.data(),reject_b.data(),ff_pk.data(),seed.data());
        ok=ok && hsntrup_test_nonzero(tmp_ct.data(),tmp_ct.size());
        std::vector<uint8_t> zero_sk(vector->secret_key_bytes,0);
        ok=ok && hsntrup_decaps(vector->algorithm,reject_a.data(),ciphertext.data(),zero_sk.data());
        ok=ok && hsntrup_test_nonzero(reject_a.data(),reject_a.size());
    }
    {
        std::vector<uint8_t> expected_reject(vector->shared_secret_bytes);
        memcpy(tmp_ct.data(),ciphertext.data(),ciphertext.size());
        tmp_ct[tmp_ct.size()-1]^=0x01;
        ok=ok && hsntrup_test_hex(vector->reject_ss_hex,expected_reject.data(),expected_reject.size());
        ok=ok && hsntrup_decaps(vector->algorithm,reject_a.data(),tmp_ct.data(),secret_key.data());
        ok=ok && (memcmp(reject_a.data(),expected_reject.data(),expected_reject.size())==0);
    }
    printf("hcrypto sntrup tamper %s: %s\r\n",vector->name,ok?"ok":"failed");
    return ok;
}

static bool hsntrup_test_roundtrip_random(const hsntrup_test_vector_t *vector)
{
    bool ok=true;
    std::vector<uint8_t> public_key(vector->public_key_bytes);
    std::vector<uint8_t> secret_key(vector->secret_key_bytes);
    std::vector<uint8_t> ciphertext(vector->ciphertext_bytes);
    std::vector<uint8_t> shared_secret(vector->shared_secret_bytes);
    std::vector<uint8_t> decaps_ss(vector->shared_secret_bytes);

    for(size_t round=0; round<3; round++)
    {
        ok=ok && hsntrup_keypair(vector->algorithm,public_key.data(),secret_key.data());
        ok=ok && hsntrup_encaps(vector->algorithm,ciphertext.data(),shared_secret.data(),public_key.data());
        ok=ok && hsntrup_decaps(vector->algorithm,decaps_ss.data(),ciphertext.data(),secret_key.data());
        ok=ok && (memcmp(shared_secret.data(),decaps_ss.data(),shared_secret.size())==0);
    }
    printf("hcrypto sntrup roundtrip %s: %s\r\n",vector->name,ok?"ok":"failed");
    return ok;
}

static bool hsntrup_test_negative(void)
{
    bool ok=true;
    const hsntrup_algorithm_t invalid=(hsntrup_algorithm_t)2;
    const size_t public_key_bytes=HSNTRUP_761_PUBLIC_KEY_BYTES;
    const size_t secret_key_bytes=HSNTRUP_761_SECRET_KEY_BYTES;
    const size_t ciphertext_bytes=HSNTRUP_761_CIPHERTEXT_BYTES;
    const size_t shared_secret_bytes=HSNTRUP_761_SHARED_SECRET_BYTES;
    std::vector<uint8_t> public_key(public_key_bytes,0xAA);
    std::vector<uint8_t> secret_key(secret_key_bytes,0xAA);
    std::vector<uint8_t> ciphertext(ciphertext_bytes,0xAA);
    std::vector<uint8_t> shared_secret(shared_secret_bytes,0xAA);
    std::vector<uint8_t> coins(48,0xAA);

    if(hsntrup_public_key_size(invalid)!=0
            || hsntrup_secret_key_size(invalid)!=0
            || hsntrup_ciphertext_size(invalid)!=0
            || hsntrup_shared_secret_size(invalid)!=0
            || hsntrup_keypair_coins_size(invalid)!=0
            || hsntrup_encaps_coins_size(invalid)!=0)
    {
        ok=false;
    }
    if(hsntrup_keypair(invalid,public_key.data(),secret_key.data())
            || hsntrup_keypair(HSNTRUP_761,NULL,secret_key.data())
            || hsntrup_keypair(HSNTRUP_761,public_key.data(),NULL)
            || hsntrup_keypair_derand(invalid,public_key.data(),secret_key.data(),coins.data())
            || hsntrup_encaps(invalid,ciphertext.data(),shared_secret.data(),public_key.data())
            || hsntrup_encaps_derand(invalid,ciphertext.data(),shared_secret.data(),public_key.data(),coins.data())
            || hsntrup_decaps(invalid,shared_secret.data(),ciphertext.data(),secret_key.data()))
    {
        ok=false;
    }

    memset(public_key.data(),0xAA,public_key.size());
    memset(secret_key.data(),0xAA,secret_key.size());
    if(hsntrup_keypair_derand(HSNTRUP_761,public_key.data(),secret_key.data(),NULL)
            || !hsntrup_test_zero(public_key.data(),public_key.size())
            || !hsntrup_test_zero(secret_key.data(),secret_key.size()))
    {
        ok=false;
    }

    memset(ciphertext.data(),0xAA,ciphertext.size());
    memset(shared_secret.data(),0xAA,shared_secret.size());
    if(hsntrup_encaps(HSNTRUP_761,ciphertext.data(),shared_secret.data(),NULL)
            || !hsntrup_test_zero(ciphertext.data(),ciphertext.size())
            || !hsntrup_test_zero(shared_secret.data(),shared_secret.size()))
    {
        ok=false;
    }
    memset(ciphertext.data(),0xAA,ciphertext.size());
    memset(shared_secret.data(),0xAA,shared_secret.size());
    if(hsntrup_encaps_derand(HSNTRUP_761,ciphertext.data(),shared_secret.data(),NULL,coins.data())
            || hsntrup_encaps_derand(HSNTRUP_761,ciphertext.data(),shared_secret.data(),public_key.data(),NULL)
            || !hsntrup_test_zero(ciphertext.data(),ciphertext.size())
            || !hsntrup_test_zero(shared_secret.data(),shared_secret.size()))
    {
        ok=false;
    }

    memset(shared_secret.data(),0xAA,shared_secret.size());
    if(hsntrup_decaps(HSNTRUP_761,shared_secret.data(),NULL,secret_key.data())
            || hsntrup_decaps(HSNTRUP_761,shared_secret.data(),ciphertext.data(),NULL)
            || !hsntrup_test_zero(shared_secret.data(),shared_secret.size())
            || hsntrup_decaps(HSNTRUP_761,NULL,ciphertext.data(),secret_key.data()))
    {
        ok=false;
    }
    printf("hcrypto sntrup negative: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hsntrup_test_null_outputs(void)
{
    bool ok=true;
    for(size_t i=0; i<(sizeof(hsntrup_test_vectors)/sizeof(hsntrup_test_vectors[0])); i++)
    {
        const hsntrup_test_vector_t *vector=&hsntrup_test_vectors[i];
        std::vector<uint8_t> public_key(vector->public_key_bytes,0xAA);
        std::vector<uint8_t> secret_key(vector->secret_key_bytes,0xAA);
        std::vector<uint8_t> ciphertext(vector->ciphertext_bytes,0xAA);
        std::vector<uint8_t> shared_secret(vector->shared_secret_bytes,0xAA);
        std::vector<uint8_t> keypair_coins(hsntrup_keypair_coins_size(vector->algorithm),0x11);
        std::vector<uint8_t> encaps_coins(hsntrup_encaps_coins_size(vector->algorithm),0x22);
        memset(secret_key.data(),0xAA,secret_key.size());
        ok=ok && !hsntrup_keypair(vector->algorithm,NULL,secret_key.data())
               && hsntrup_test_zero(secret_key.data(),secret_key.size());
        memset(public_key.data(),0xAA,public_key.size());
        ok=ok && !hsntrup_keypair(vector->algorithm,public_key.data(),NULL)
               && hsntrup_test_zero(public_key.data(),public_key.size());
        ok=ok && !hsntrup_keypair(vector->algorithm,NULL,NULL);
        memset(secret_key.data(),0xAA,secret_key.size());
        ok=ok && !hsntrup_keypair_derand(vector->algorithm,NULL,secret_key.data(),keypair_coins.data())
               && hsntrup_test_zero(secret_key.data(),secret_key.size());
        memset(public_key.data(),0xAA,public_key.size());
        ok=ok && !hsntrup_keypair_derand(vector->algorithm,public_key.data(),NULL,keypair_coins.data())
               && hsntrup_test_zero(public_key.data(),public_key.size());
        ok=ok && !hsntrup_keypair_derand(vector->algorithm,NULL,NULL,keypair_coins.data());
        memset(shared_secret.data(),0xAA,shared_secret.size());
        ok=ok && !hsntrup_encaps(vector->algorithm,NULL,shared_secret.data(),public_key.data())
               && hsntrup_test_zero(shared_secret.data(),shared_secret.size());
        memset(ciphertext.data(),0xAA,ciphertext.size());
        ok=ok && !hsntrup_encaps(vector->algorithm,ciphertext.data(),NULL,public_key.data())
               && hsntrup_test_zero(ciphertext.data(),ciphertext.size());
        ok=ok && !hsntrup_encaps(vector->algorithm,NULL,NULL,public_key.data());
        memset(shared_secret.data(),0xAA,shared_secret.size());
        ok=ok && !hsntrup_encaps_derand(vector->algorithm,NULL,shared_secret.data(),public_key.data(),encaps_coins.data())
               && hsntrup_test_zero(shared_secret.data(),shared_secret.size());
        memset(ciphertext.data(),0xAA,ciphertext.size());
        ok=ok && !hsntrup_encaps_derand(vector->algorithm,ciphertext.data(),NULL,public_key.data(),encaps_coins.data())
               && hsntrup_test_zero(ciphertext.data(),ciphertext.size());
        ok=ok && !hsntrup_encaps_derand(vector->algorithm,NULL,NULL,public_key.data(),encaps_coins.data());
    }
    printf("hcrypto sntrup null outputs: %s\r\n",ok?"ok":"failed");
    return ok;
}

int hsntrup_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    for(size_t i=0; i<(sizeof(hsntrup_test_vectors)/sizeof(hsntrup_test_vectors[0])); i++)
    {
        const hsntrup_test_vector_t *vector=&hsntrup_test_vectors[i];
        bool sizes_ok=hsntrup_test_sizes(vector);
        printf("hcrypto sntrup sizes %s: %s\r\n",vector->name,sizes_ok?"ok":"failed");
        ok=sizes_ok && ok;
        ok=hsntrup_test_kat(vector) && ok;
        ok=hsntrup_test_tamper(vector) && ok;
        ok=hsntrup_test_roundtrip_random(vector) && ok;
    }
    ok=hsntrup_test_negative() && ok;
    ok=hsntrup_test_null_outputs() && ok;
    printf("hcrypto sntrup: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hsntrup_test(argc,argv);
}
