/*
 * hbox 单元测试
 * FrodoKEM (Standard FrodoKEM) 标准参数集已知答案、篡改与边界测试。
 * KAT向量来源: microsoft/PQCrypto-LWEKE FrodoKEM/KAT/PQCkemKAT_*.rsp count=0,
 * 确定性随机种子来源: FrodoKEM/python3/nist_kat.py 中NIST KAT RNG输出。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "hbox.h"

static bool hfrodokem_test_hex(const char *hex,uint8_t *output,size_t output_length)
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

static bool hfrodokem_test_sha256_matches(const uint8_t *data,size_t length,const char *expected_hex)
{
    uint8_t expected[32];
    uint8_t actual[32];
    if(!hfrodokem_test_hex(expected_hex,expected,sizeof(expected)))
    {
        return false;
    }
    if(hsha2_sha256(data,length,actual)!=0)
    {
        return false;
    }
    return memcmp(actual,expected,sizeof(actual))==0;
}

static uint8_t hfrodokem_test_flip_byte(uint8_t *data,size_t offset)
{
    uint8_t old=data[offset];
    data[offset]^=0x01;
    return old;
}

static bool hfrodokem_test_zero(const void *data,size_t length)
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

typedef struct hfrodokem_test_vector
{
    const char *name;
    hfrodokem_algorithm_t algorithm;
    size_t public_key_bytes;
    size_t secret_key_bytes;
    size_t ciphertext_bytes;
    size_t shared_secret_bytes;
    size_t keypair_coins_bytes;
    size_t encaps_coins_bytes;
    const char *keypair_coins_hex;
    const char *encaps_coins_hex;
    const char *pk_sha256;
    const char *sk_sha256;
    const char *ct_sha256;
    const char *ss_hex;
} hfrodokem_test_vector_t;

static const hfrodokem_test_vector_t hfrodokem_test_vectors[]=
{
    {
        "FrodoKEM-640-AES",HFRODOKEM_640_AES,
        9616,19888,9752,16,64,48,
        "7c9935a0b07694aa0c6d10e4db6b1add2fd81a25ccb148032dcd739936737f2db505d7cfad1b497499323c8686325e4792f267aafa3f87ca60d01cb54f29202a",
        "eb4a7c66ef4eba2ddb38c88d8bc706b1d639002198172a7b1942eca8f6c001ba26202bee59ac275484ea767d41d8d357",
        "4419f4f14c3363551186b99382bf3e62ac2382b7b5d4ca70392dda5869c8bda1",
        "1efb89e5fc52d2bbab4adbbb65dafb4973d8bf097f867ef86dbea2fd51e5e3ea",
        "56d2bdd0c6e92bc365f286be757e46a0e040c875ef5020bbbfabee002852e7e4",
        "ee5ba8cebb0b41e9030ca1fbc3beadb9"
    },
    {
        "FrodoKEM-640-SHAKE",HFRODOKEM_640_SHAKE,
        9616,19888,9752,16,64,48,
        "7c9935a0b07694aa0c6d10e4db6b1add2fd81a25ccb148032dcd739936737f2db505d7cfad1b497499323c8686325e4792f267aafa3f87ca60d01cb54f29202a",
        "eb4a7c66ef4eba2ddb38c88d8bc706b1d639002198172a7b1942eca8f6c001ba26202bee59ac275484ea767d41d8d357",
        "10e63efe340a73d46d78f768cfea235d0d7da1e9c636d6edc32d2a4ed4b13cdc",
        "233a52e73bf5f16daad003dd15cea28e30dbe6426158be4867956aff03d12691",
        "2711c7e863c9d81c08182b3ee1e1c953cbffb15dd50bff8825c6c2a71a4fd01d",
        "2ed42ce7d5dbfb115f2e2bdcb650b3fa"
    },
    {
        "FrodoKEM-976-AES",HFRODOKEM_976_AES,
        15632,31296,15792,24,88,72,
        "7c9935a0b07694aa0c6d10e4db6b1add2fd81a25ccb148032dcd739936737f2db505d7cfad1b497499323c8686325e4792f267aafa3f87ca60d01cb54f29202a3e784ccb7ebcdcfd45542b7f6af778742e0f4479175084aa",
        "ee716762c15e3b72aa7650a63b9a510040b03c0fe70475c0463bbc45a0ba5b7980dd46eef82fb062035077d042f306bb6391040e0dd965f1fda9d183ca9fccb48fc010b184ab0033",
        "477d38490e9cf967dd038af6b934d075127c0d05159de04fc937b6165b3df21d",
        "016ebc6e61cdcf75acf217e37bc92cb5577f61d14f2c838bd1a2675a4d3426e8",
        "641fa30089d397828ca9d1c0f2807bebe870a3bdc7dc5ba8866c543ebf47bc98",
        "d9388d1b0f97c5db5f9b4a7e99427cfe90e3e10c5c569d02"
    },
    {
        "FrodoKEM-976-SHAKE",HFRODOKEM_976_SHAKE,
        15632,31296,15792,24,88,72,
        "7c9935a0b07694aa0c6d10e4db6b1add2fd81a25ccb148032dcd739936737f2db505d7cfad1b497499323c8686325e4792f267aafa3f87ca60d01cb54f29202a3e784ccb7ebcdcfd45542b7f6af778742e0f4479175084aa",
        "ee716762c15e3b72aa7650a63b9a510040b03c0fe70475c0463bbc45a0ba5b7980dd46eef82fb062035077d042f306bb6391040e0dd965f1fda9d183ca9fccb48fc010b184ab0033",
        "75ed58dd9cb2501af13e56bbd8579b7317998d828ca293e39809f4004404e789",
        "2e794764c6a3e7c1a16f00a3c345591fea977c213c8732ad371ab9603e5d63a9",
        "6e358f98cf02ecbf38b8df5061491dec1eae052ea6806561c3a4aa5ed215f7a3",
        "5b6e5a69a3d5f8e75eea3a6e95595ed0278da55b8b373142"
    },
    {
        "FrodoKEM-1344-AES",HFRODOKEM_1344_AES,
        21520,43088,21696,32,112,96,
        "7c9935a0b07694aa0c6d10e4db6b1add2fd81a25ccb148032dcd739936737f2db505d7cfad1b497499323c8686325e4792f267aafa3f87ca60d01cb54f29202a3e784ccb7ebcdcfd45542b7f6af778742e0f4479175084aa488b3b74340678aa38e22e9628b0a161fdeb0bd252173b9c",
        "9f08587687ff66765c671de73e918d2823ca573ff4e7a31a9160324026e540eacb3a04e0d54c75deb9705bfdfbdf935a7528802ee6e5b0c6a73b2b761d9bd0848a6e4cf3fc4ca84f14e0331af35bfef41e42b13a6dae6df937f738c1857ba1ca",
        "e283bfd59bcca4da5380bca9e43c0dfcc3b3b2b4d3f3a02c642e0d439203ee81",
        "ee4a3360945b718fb10474e9c664e2c39bd77dfd6bfeba733c10d26950f462ce",
        "4a377dba12e378eb9a82320281c9e86108d831b2debae1e19cc5195fe86d7320",
        "376955161273fc667f3feae5ec98681820dbd759971bb0a2d2bec4510f557e83"
    },
    {
        "FrodoKEM-1344-SHAKE",HFRODOKEM_1344_SHAKE,
        21520,43088,21696,32,112,96,
        "7c9935a0b07694aa0c6d10e4db6b1add2fd81a25ccb148032dcd739936737f2db505d7cfad1b497499323c8686325e4792f267aafa3f87ca60d01cb54f29202a3e784ccb7ebcdcfd45542b7f6af778742e0f4479175084aa488b3b74340678aa38e22e9628b0a161fdeb0bd252173b9c",
        "9f08587687ff66765c671de73e918d2823ca573ff4e7a31a9160324026e540eacb3a04e0d54c75deb9705bfdfbdf935a7528802ee6e5b0c6a73b2b761d9bd0848a6e4cf3fc4ca84f14e0331af35bfef41e42b13a6dae6df937f738c1857ba1ca",
        "974d5514fb13114bb667527e84090b6de0dfeea01435c60a3edc570d331a5bd6",
        "02d4f71096b36f46a903f77fcc9b7764366d9a8f84f06c9f86c464cf69526d8f",
        "aa07799759e87ad1d080b2d1eb31d11e3ef93e665df9a8bae5027f4e40fc7a46",
        "8d20f971464df19e0561bdd385afd0e2ef0ce212efd45a632f5d2c64f3d66aac"
    },
};

static bool hfrodokem_test_sizes(const hfrodokem_test_vector_t *vector)
{
    return hfrodokem_public_key_size(vector->algorithm)==vector->public_key_bytes
           && hfrodokem_secret_key_size(vector->algorithm)==vector->secret_key_bytes
           && hfrodokem_ciphertext_size(vector->algorithm)==vector->ciphertext_bytes
           && hfrodokem_shared_secret_size(vector->algorithm)==vector->shared_secret_bytes
           && hfrodokem_keypair_coins_size(vector->algorithm)==vector->keypair_coins_bytes
           && hfrodokem_encaps_coins_size(vector->algorithm)==vector->encaps_coins_bytes;
}

static bool hfrodokem_test_kat(const hfrodokem_test_vector_t *vector)
{
    bool ok=true;
    std::vector<uint8_t> keypair_coins(vector->keypair_coins_bytes);
    std::vector<uint8_t> encaps_coins(vector->encaps_coins_bytes);
    std::vector<uint8_t> public_key(vector->public_key_bytes);
    std::vector<uint8_t> secret_key(vector->secret_key_bytes);
    std::vector<uint8_t> ciphertext(vector->ciphertext_bytes);
    std::vector<uint8_t> shared_secret(vector->shared_secret_bytes);
    std::vector<uint8_t> expected_ss(vector->shared_secret_bytes);
    std::vector<uint8_t> decaps_ss(vector->shared_secret_bytes);
    std::vector<uint8_t> tampered_ct(vector->ciphertext_bytes);
    std::vector<uint8_t> tampered_ss(vector->shared_secret_bytes);

    ok=ok && hfrodokem_test_hex(vector->keypair_coins_hex,keypair_coins.data(),keypair_coins.size());
    ok=ok && hfrodokem_test_hex(vector->encaps_coins_hex,encaps_coins.data(),encaps_coins.size());
    ok=ok && hfrodokem_test_hex(vector->ss_hex,expected_ss.data(),expected_ss.size());
    ok=ok && hfrodokem_keypair_derand(vector->algorithm,public_key.data(),secret_key.data(),keypair_coins.data());
    ok=ok && hfrodokem_test_sha256_matches(public_key.data(),public_key.size(),vector->pk_sha256);
    ok=ok && hfrodokem_test_sha256_matches(secret_key.data(),secret_key.size(),vector->sk_sha256);
    ok=ok && hfrodokem_encaps_derand(vector->algorithm,ciphertext.data(),shared_secret.data(),public_key.data(),encaps_coins.data());
    ok=ok && hfrodokem_test_sha256_matches(ciphertext.data(),ciphertext.size(),vector->ct_sha256);
    ok=ok && (memcmp(shared_secret.data(),expected_ss.data(),expected_ss.size())==0);
    ok=ok && hfrodokem_decaps(vector->algorithm,decaps_ss.data(),ciphertext.data(),secret_key.data());
    ok=ok && (memcmp(decaps_ss.data(),expected_ss.data(),expected_ss.size())==0);

    memcpy(tampered_ct.data(),ciphertext.data(),ciphertext.size());
    tampered_ct[tampered_ct.size()-1]^=0x80;
    ok=ok && hfrodokem_decaps(vector->algorithm,tampered_ss.data(),tampered_ct.data(),secret_key.data());
    ok=ok && (memcmp(tampered_ss.data(),expected_ss.data(),expected_ss.size())!=0);
    printf("hcrypto frodokem kat %s: %s\r\n",vector->name,ok?"ok":"failed");
    return ok;
}

static bool hfrodokem_test_tamper_640(const hfrodokem_test_vector_t *vector)
{
    bool ok=true;
    std::vector<uint8_t> keypair_coins(vector->keypair_coins_bytes);
    std::vector<uint8_t> encaps_coins(vector->encaps_coins_bytes);
    std::vector<uint8_t> public_key(vector->public_key_bytes);
    std::vector<uint8_t> secret_key(vector->secret_key_bytes);
    std::vector<uint8_t> ciphertext(vector->ciphertext_bytes);
    std::vector<uint8_t> shared_secret(vector->shared_secret_bytes);
    std::vector<uint8_t> decaps_ss(vector->shared_secret_bytes);
    std::vector<uint8_t> tmp_ct(vector->ciphertext_bytes);
    std::vector<uint8_t> tmp_ss(vector->shared_secret_bytes);

    ok=ok && hfrodokem_test_hex(vector->keypair_coins_hex,keypair_coins.data(),keypair_coins.size());
    ok=ok && hfrodokem_test_hex(vector->encaps_coins_hex,encaps_coins.data(),encaps_coins.size());
    ok=ok && hfrodokem_keypair_derand(vector->algorithm,public_key.data(),secret_key.data(),keypair_coins.data());
    ok=ok && hfrodokem_encaps_derand(vector->algorithm,ciphertext.data(),shared_secret.data(),public_key.data(),encaps_coins.data());
    ok=ok && hfrodokem_decaps(vector->algorithm,decaps_ss.data(),ciphertext.data(),secret_key.data());
    ok=ok && (memcmp(decaps_ss.data(),shared_secret.data(),shared_secret.size())==0);

    const size_t c1_bytes=vector->public_key_bytes-16;
    const size_t offsets[]= {0,c1_bytes,ciphertext.size()-1};
    for(size_t i=0; ok && i<(sizeof(offsets)/sizeof(offsets[0])); i++)
    {
        memcpy(tmp_ct.data(),ciphertext.data(),ciphertext.size());
        uint8_t old=hfrodokem_test_flip_byte(tmp_ct.data(),offsets[i]);
        ok=ok && hfrodokem_decaps(vector->algorithm,tmp_ss.data(),tmp_ct.data(),secret_key.data());
        ok=ok && (memcmp(tmp_ss.data(),shared_secret.data(),shared_secret.size())!=0);
        tmp_ct[offsets[i]]=old;
    }
    printf("hcrypto frodokem tamper %s: %s\r\n",vector->name,ok?"ok":"failed");
    return ok;
}

static bool hfrodokem_test_roundtrip_random(const hfrodokem_test_vector_t *vector)
{
    bool ok=true;
    std::vector<uint8_t> public_key(vector->public_key_bytes);
    std::vector<uint8_t> secret_key(vector->secret_key_bytes);
    std::vector<uint8_t> ciphertext(vector->ciphertext_bytes);
    std::vector<uint8_t> shared_secret(vector->shared_secret_bytes);
    std::vector<uint8_t> decaps_ss(vector->shared_secret_bytes);

    ok=ok && hfrodokem_keypair(vector->algorithm,public_key.data(),secret_key.data());
    ok=ok && hfrodokem_encaps(vector->algorithm,ciphertext.data(),shared_secret.data(),public_key.data());
    ok=ok && hfrodokem_decaps(vector->algorithm,decaps_ss.data(),ciphertext.data(),secret_key.data());
    ok=ok && (memcmp(shared_secret.data(),decaps_ss.data(),shared_secret.size())==0);
    printf("hcrypto frodokem roundtrip %s: %s\r\n",vector->name,ok?"ok":"failed");
    return ok;
}

static bool hfrodokem_test_negative(void)
{
    bool ok=true;
    const size_t c1_bytes=HFRODOKEM_640_PUBLIC_KEY_BYTES-16;
    std::vector<uint8_t> public_key(HFRODOKEM_640_PUBLIC_KEY_BYTES,0xAA);
    std::vector<uint8_t> secret_key(HFRODOKEM_640_SECRET_KEY_BYTES,0xAA);
    std::vector<uint8_t> ciphertext(HFRODOKEM_640_CIPHERTEXT_BYTES,0xAA);
    std::vector<uint8_t> shared_secret(HFRODOKEM_640_SHARED_SECRET_BYTES,0xAA);

    if(hfrodokem_public_key_size((hfrodokem_algorithm_t)6)!=0
            || hfrodokem_secret_key_size((hfrodokem_algorithm_t)6)!=0
            || hfrodokem_ciphertext_size((hfrodokem_algorithm_t)6)!=0
            || hfrodokem_shared_secret_size((hfrodokem_algorithm_t)6)!=0
            || hfrodokem_keypair_coins_size((hfrodokem_algorithm_t)6)!=0
            || hfrodokem_encaps_coins_size((hfrodokem_algorithm_t)6)!=0)
    {
        ok=false;
    }
    if(hfrodokem_keypair((hfrodokem_algorithm_t)6,public_key.data(),secret_key.data())
            || hfrodokem_keypair(HFRODOKEM_640_AES,NULL,secret_key.data())
            || hfrodokem_keypair(HFRODOKEM_640_AES,public_key.data(),NULL))
    {
        ok=false;
    }

    memset(public_key.data(),0xAA,public_key.size());
    memset(secret_key.data(),0xAA,secret_key.size());
    if(hfrodokem_keypair_derand(HFRODOKEM_640_AES,public_key.data(),secret_key.data(),NULL)
            || !hfrodokem_test_zero(public_key.data(),public_key.size())
            || !hfrodokem_test_zero(secret_key.data(),secret_key.size()))
    {
        ok=false;
    }

    memset(ciphertext.data(),0xAA,ciphertext.size());
    memset(shared_secret.data(),0xAA,shared_secret.size());
    if(hfrodokem_encaps_derand(HFRODOKEM_640_AES,ciphertext.data(),shared_secret.data(),NULL,NULL)
            || !hfrodokem_test_zero(ciphertext.data(),ciphertext.size())
            || !hfrodokem_test_zero(shared_secret.data(),shared_secret.size()))
    {
        ok=false;
    }

    memset(shared_secret.data(),0xAA,shared_secret.size());
    if(hfrodokem_decaps(HFRODOKEM_640_AES,shared_secret.data(),NULL,secret_key.data())
            || !hfrodokem_test_zero(shared_secret.data(),shared_secret.size()))
    {
        ok=false;
    }

    /*
     * 全零密文按标准隐式拒绝,返回成功但共享密钥不应为全零。
     */
    {
        std::vector<uint8_t> zero_coins(HFRODOKEM_640_KEYPAIR_COINS_BYTES,0);
        ok=ok && hfrodokem_keypair_derand(HFRODOKEM_640_AES,public_key.data(),secret_key.data(),zero_coins.data());
    }
    memset(ciphertext.data(),0,HFRODOKEM_640_CIPHERTEXT_BYTES);
    if(!hfrodokem_decaps(HFRODOKEM_640_AES,shared_secret.data(),ciphertext.data(),secret_key.data())
            || hfrodokem_test_zero(shared_secret.data(),shared_secret.size()))
    {
        ok=false;
    }

    /*
     * 确定性篡改应产生相同但错误的共享密钥;篡改私钥应得到不同共享密钥。
     */
    {
        std::vector<uint8_t> keypair_coins(HFRODOKEM_640_KEYPAIR_COINS_BYTES);
        std::vector<uint8_t> encaps_coins(HFRODOKEM_640_ENCAPS_COINS_BYTES);
        std::vector<uint8_t> decaps_a(HFRODOKEM_640_SHARED_SECRET_BYTES);
        std::vector<uint8_t> decaps_b(HFRODOKEM_640_SHARED_SECRET_BYTES);
        hfrodokem_test_hex(hfrodokem_test_vectors[0].keypair_coins_hex,keypair_coins.data(),keypair_coins.size());
        hfrodokem_test_hex(hfrodokem_test_vectors[0].encaps_coins_hex,encaps_coins.data(),encaps_coins.size());
        ok=ok && hfrodokem_keypair_derand(HFRODOKEM_640_AES,public_key.data(),secret_key.data(),keypair_coins.data());
        ok=ok && hfrodokem_encaps_derand(HFRODOKEM_640_AES,ciphertext.data(),shared_secret.data(),public_key.data(),encaps_coins.data());
        ciphertext[c1_bytes]^=0x01;
        ok=ok && hfrodokem_decaps(HFRODOKEM_640_AES,decaps_a.data(),ciphertext.data(),secret_key.data());
        ok=ok && hfrodokem_decaps(HFRODOKEM_640_AES,decaps_b.data(),ciphertext.data(),secret_key.data());
        ok=ok && (memcmp(decaps_a.data(),decaps_b.data(),decaps_a.size())==0);
        ok=ok && (memcmp(decaps_a.data(),shared_secret.data(),decaps_a.size())!=0);
        ciphertext[c1_bytes]^=0x01;
        secret_key[HFRODOKEM_640_SHARED_SECRET_BYTES+HFRODOKEM_640_PUBLIC_KEY_BYTES]^=0x01;
        ok=ok && hfrodokem_decaps(HFRODOKEM_640_AES,decaps_a.data(),ciphertext.data(),secret_key.data());
        ok=ok && (memcmp(decaps_a.data(),shared_secret.data(),decaps_a.size())!=0);
    }

    /*
     * 篡改公钥后封装与原始私钥解封装应得到不同共享密钥。
     */
    {
        std::vector<uint8_t> keypair_coins(HFRODOKEM_640_KEYPAIR_COINS_BYTES);
        std::vector<uint8_t> encaps_coins(HFRODOKEM_640_ENCAPS_COINS_BYTES);
        std::vector<uint8_t> tampered_ct(HFRODOKEM_640_CIPHERTEXT_BYTES);
        std::vector<uint8_t> tampered_ss(HFRODOKEM_640_SHARED_SECRET_BYTES);
        std::vector<uint8_t> decaps_ss(HFRODOKEM_640_SHARED_SECRET_BYTES);
        hfrodokem_test_hex(hfrodokem_test_vectors[0].keypair_coins_hex,keypair_coins.data(),keypair_coins.size());
        hfrodokem_test_hex(hfrodokem_test_vectors[0].encaps_coins_hex,encaps_coins.data(),encaps_coins.size());
        ok=ok && hfrodokem_keypair_derand(HFRODOKEM_640_AES,public_key.data(),secret_key.data(),keypair_coins.data());
        public_key[16]^=0x01;
        ok=ok && hfrodokem_encaps_derand(HFRODOKEM_640_AES,tampered_ct.data(),tampered_ss.data(),public_key.data(),encaps_coins.data());
        ok=ok && hfrodokem_decaps(HFRODOKEM_640_AES,decaps_ss.data(),tampered_ct.data(),secret_key.data());
        ok=ok && (memcmp(decaps_ss.data(),tampered_ss.data(),decaps_ss.size())!=0);
    }

    printf("hcrypto frodokem negative: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hfrodokem_test_null_outputs(void)
{
    bool ok=true;
    for(size_t i=0; i<(sizeof(hfrodokem_test_vectors)/sizeof(hfrodokem_test_vectors[0])); i++)
    {
        const hfrodokem_test_vector_t *vector=&hfrodokem_test_vectors[i];
        std::vector<uint8_t> public_key(vector->public_key_bytes,0xAA);
        std::vector<uint8_t> secret_key(vector->secret_key_bytes,0xAA);
        std::vector<uint8_t> ciphertext(vector->ciphertext_bytes,0xAA);
        std::vector<uint8_t> shared_secret(vector->shared_secret_bytes,0xAA);
        std::vector<uint8_t> keypair_coins(vector->keypair_coins_bytes,0x11);
        std::vector<uint8_t> encaps_coins(vector->encaps_coins_bytes,0x22);
        memset(secret_key.data(),0xAA,secret_key.size());
        ok=ok && !hfrodokem_keypair(vector->algorithm,NULL,secret_key.data())
               && hfrodokem_test_zero(secret_key.data(),secret_key.size());
        memset(public_key.data(),0xAA,public_key.size());
        ok=ok && !hfrodokem_keypair(vector->algorithm,public_key.data(),NULL)
               && hfrodokem_test_zero(public_key.data(),public_key.size());
        ok=ok && !hfrodokem_keypair(vector->algorithm,NULL,NULL);
        memset(secret_key.data(),0xAA,secret_key.size());
        ok=ok && !hfrodokem_keypair_derand(vector->algorithm,NULL,secret_key.data(),keypair_coins.data())
               && hfrodokem_test_zero(secret_key.data(),secret_key.size());
        memset(public_key.data(),0xAA,public_key.size());
        ok=ok && !hfrodokem_keypair_derand(vector->algorithm,public_key.data(),NULL,keypair_coins.data())
               && hfrodokem_test_zero(public_key.data(),public_key.size());
        ok=ok && !hfrodokem_keypair_derand(vector->algorithm,NULL,NULL,keypair_coins.data());
        memset(shared_secret.data(),0xAA,shared_secret.size());
        ok=ok && !hfrodokem_encaps(vector->algorithm,NULL,shared_secret.data(),public_key.data())
               && hfrodokem_test_zero(shared_secret.data(),shared_secret.size());
        memset(ciphertext.data(),0xAA,ciphertext.size());
        ok=ok && !hfrodokem_encaps(vector->algorithm,ciphertext.data(),NULL,public_key.data())
               && hfrodokem_test_zero(ciphertext.data(),ciphertext.size());
        ok=ok && !hfrodokem_encaps(vector->algorithm,NULL,NULL,public_key.data());
        memset(shared_secret.data(),0xAA,shared_secret.size());
        ok=ok && !hfrodokem_encaps_derand(vector->algorithm,NULL,shared_secret.data(),public_key.data(),encaps_coins.data())
               && hfrodokem_test_zero(shared_secret.data(),shared_secret.size());
        memset(ciphertext.data(),0xAA,ciphertext.size());
        ok=ok && !hfrodokem_encaps_derand(vector->algorithm,ciphertext.data(),NULL,public_key.data(),encaps_coins.data())
               && hfrodokem_test_zero(ciphertext.data(),ciphertext.size());
        ok=ok && !hfrodokem_encaps_derand(vector->algorithm,NULL,NULL,public_key.data(),encaps_coins.data());
    }
    printf("hcrypto frodokem null outputs: %s\r\n",ok?"ok":"failed");
    return ok;
}

int hfrodokem_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    for(size_t i=0; i<(sizeof(hfrodokem_test_vectors)/sizeof(hfrodokem_test_vectors[0])); i++)
    {
        const hfrodokem_test_vector_t *vector=&hfrodokem_test_vectors[i];
        bool sizes_ok=hfrodokem_test_sizes(vector);
        printf("hcrypto frodokem sizes %s: %s\r\n",vector->name,sizes_ok?"ok":"failed");
        ok=sizes_ok && ok;
        ok=hfrodokem_test_kat(vector) && ok;
    }
    ok=hfrodokem_test_tamper_640(&hfrodokem_test_vectors[0]) && ok;
    ok=hfrodokem_test_tamper_640(&hfrodokem_test_vectors[1]) && ok;
    for(size_t i=0; i<(sizeof(hfrodokem_test_vectors)/sizeof(hfrodokem_test_vectors[0])); i++)
    {
        ok=hfrodokem_test_roundtrip_random(&hfrodokem_test_vectors[i]) && ok;
    }
    ok=hfrodokem_test_negative() && ok;
    ok=hfrodokem_test_null_outputs() && ok;
    printf("hcrypto frodokem: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hfrodokem_test(argc,argv);
}
