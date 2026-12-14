/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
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

static bool hecdsa_test_hex(const char *hex,uint8_t *value,size_t value_length)
{
    if(strlen(hex) != value_length*2)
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

#define HECDSA_TEST_POINT(name,bytes,non_residue) \
do \
{ \
    hecdsa##name##_public_key_t pub; \
    hecdsa##name##_private_key_t priv; \
    hecdsa##name##_public_decompress_key_t decomp; \
    hecdsa##name##_shared_key_t shared; \
    uint8_t bad[HECDSA##name##_PUBLIC_KEY_SIZE]; \
    memset(pub,0,sizeof(pub)); \
    memset(priv,0,sizeof(priv)); \
    memset(decomp,0,sizeof(decomp)); \
    priv[bytes-1]=1; \
    bool gen_ok=hecdsa##name##_public_key_from_private(NULL,pub,priv); \
    bool decompress_ok=gen_ok && hecdsa##name##_public_key_decompress(NULL,pub,decomp); \
    memcpy(bad,pub,sizeof(bad)); \
    bad[0]=0x04; \
    bool prefix_ok=(hecdsa##name##_public_key_decompress(NULL,bad,decomp)==0); \
    memset(bad,0,sizeof(bad)); \
    bad[0]=0x02; \
    bad[bytes]=non_residue; \
    bool residue_ok=(hecdsa##name##_public_key_decompress(NULL,bad,decomp)==0); \
    bool ecdh_ok=(hecdsa##name##_ecdh256_keygen(NULL,bad,priv,shared)==0); \
    bool curve_ok=gen_ok && decompress_ok && prefix_ok && residue_ok && ecdh_ok; \
    printf("hcrypto ecdsa" #name " point validation: %s\r\n",curve_ok?"ok":"failed"); \
    ok=(ok && curve_ok); \
} while(0)

static bool hecdsa_test_point_validation(void)
{
    bool ok=true;
    HECDSA_TEST_POINT(224,28,1);
    HECDSA_TEST_POINT(256,32,1);
    HECDSA_TEST_POINT(384,48,1);
    HECDSA_TEST_POINT(512,64,2);
    HECDSA_TEST_POINT(521,66,3);

    {
        uint8_t p256[32];
        hecdsa256_public_key_t bad_pub;
        hecdsa256_public_decompress_key_t decomp;
        bool data_ok=hecdsa_test_hex("ffffffff00000001000000000000000000000000ffffffffffffffffffffffff",p256,sizeof(p256));
        memset(bad_pub,0,sizeof(bad_pub));
        bad_pub[0]=0x02;
        memcpy(bad_pub+1,p256,sizeof(p256));
        bool x_equal_p=data_ok && (hecdsa256_public_key_decompress(NULL,bad_pub,decomp)==0);
        printf("hcrypto ecdsa256 x=p: %s\r\n",x_equal_p?"ok":"failed");
        ok=(ok && x_equal_p);
    }
    {
        hecdsa256_public_key_t public_key;
        hecdsa256_hash_t hash;
        hecdsa256_signature_t signature;
        bool data_ok=hecdsa_test_hex("032C150F429CE70F216C252CF5E062CE1F639CD5D165C7F89424072C27197D78B3",public_key,sizeof(public_key))
                     && hecdsa_test_hex("A591A6D40BF420404A011733CFB7B190D62C65BF0BCDA32B57B277D9AD9F146E",hash,sizeof(hash))
                     && hecdsa_test_hex("E7515177EC3817B77A4A94066AB3070817B7AA9D44A8A09F040DA250116E8972BA59B0F631258E59A9026BE5D84F60685F4CF22B9165A0C2736D5C21C8EC1862",signature,sizeof(signature));
        public_key[0]=0x04;
        bool prefix_reject=data_ok && !hecdsa256_verify(NULL,public_key,hash,signature);
        printf("hcrypto ecdsa256 verify malformed prefix: %s\r\n",prefix_reject?"ok":"failed");
        ok=(ok && prefix_reject);
    }
    return ok;
}

static void hecdsa_test_curve_order_bytes(const uint64_t *order,size_t digits,uint8_t *output,size_t output_length)
{
    memset(output,0,output_length);
    for(size_t i=0; (i<digits) && ((i*sizeof(uint64_t))<output_length); i++)
    {
        for(size_t j=0; (j<sizeof(uint64_t)) && (((i*sizeof(uint64_t))+j)<output_length); j++)
        {
            /*
             * 曲线参数以64位小端字存储,转换为大端字节串。
             */
            output[output_length-1-((i*sizeof(uint64_t))+j)]=(uint8_t)(order[i]>>(8*j));
        }
    }
}

#define HECDSA_TEST_PRIVATE_RANGE(NAME,BYTES,CURVE) \
do \
{ \
    hecdsa##NAME##_private_key_t private_a,private_b,private_zero,private_order,private_over; \
    hecdsa##NAME##_public_key_t public_a,public_b; \
    hecdsa##NAME##_shared_key_t shared_a,shared_b; \
    memset(private_a,0,sizeof(private_a)); \
    private_a[BYTES-1]=1; \
    memset(private_b,0,sizeof(private_b)); \
    private_b[BYTES-1]=2; \
    memset(private_zero,0,sizeof(private_zero)); \
    memset(private_over,0xFF,sizeof(private_over)); \
    hecdsa_test_curve_order_bytes((CURVE)->n,sizeof((CURVE)->n)/sizeof((CURVE)->n[0]),private_order,sizeof(private_order)); \
    bool base_ok=hecdsa##NAME##_public_key_from_private((CURVE),public_a,private_a) \
                 && hecdsa##NAME##_public_key_from_private((CURVE),public_b,private_b); \
    bool ecdh_ok=base_ok \
                 && hecdsa##NAME##_ecdh256_keygen((CURVE),public_b,private_a,shared_a) \
                 && hecdsa##NAME##_ecdh256_keygen((CURVE),public_a,private_b,shared_b) \
                 && (memcmp(shared_a,shared_b,sizeof(shared_a))==0); \
    bool zero_ok=!hecdsa##NAME##_ecdh256_keygen((CURVE),public_b,private_zero,shared_a); \
    bool order_ok=!hecdsa##NAME##_ecdh256_keygen((CURVE),public_b,private_order,shared_a); \
    bool over_ok=!hecdsa##NAME##_ecdh256_keygen((CURVE),public_b,private_over,shared_a); \
    bool range_ok=base_ok && ecdh_ok && zero_ok && order_ok && over_ok; \
    printf("hcrypto ecdsa" #NAME " private range " #CURVE ": %s\r\n",range_ok?"ok":"failed"); \
    ok=(ok && range_ok); \
} while(0)

static bool hecdsa_test_private_range(void)
{
    bool ok=true;
    HECDSA_TEST_PRIVATE_RANGE(256,32,&hecdsa256_curve_secp256r1);
    HECDSA_TEST_PRIVATE_RANGE(384,48,&hecdsa384_curve_secp384r1);
    HECDSA_TEST_PRIVATE_RANGE(512,64,&hecdsa512_curve_brainpoolP512r1);
    HECDSA_TEST_PRIVATE_RANGE(521,66,&hecdsa521_curve_secp521r1);
    return ok;
}

int hecdsa_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        printf("hcrypto ecdsa256: start!\r\n");
        hecdsa256_hash_t hash= {0};
        //使用随机数填充hash
        hgetrandom(hash,sizeof(hecdsa256_hash_t),0);
        struct
        {
            hecdsa256_public_key_t pub_key;
            hecdsa256_private_key_t pri_key;
            hecdsa256_signature_t signature;
        } ecdsa_test_sign[2]= {};
        for(size_t i=0; i<sizeof(ecdsa_test_sign)/sizeof(ecdsa_test_sign[0]); i++)
        {
            printf("hcrypto ecdsa256: keygen %i!\r\n",(int)i);
            hecdsa256_keygen(NULL,ecdsa_test_sign[i].pub_key,ecdsa_test_sign[i].pri_key);
            printf("hcrypto ecdsa256: sign %i!\r\n",(int)i);
            hecdsa256_sign(NULL,ecdsa_test_sign[i].pri_key,hash,ecdsa_test_sign[i].signature);
            printf("hcrypto ecdsa256: verify %i!\r\n",(int)i);
            if(hecdsa256_verify(NULL,ecdsa_test_sign[i].pub_key,hash,ecdsa_test_sign[i].signature))
            {
                printf("hcrypto ecdsa256: test %d ok!\r\n",(int)i);
            }
            else
            {
                printf("hcrypto ecdsa256: test %d failed!\r\n",(int)i);
                ok=false;
            }
        }
        bool wrong_verify=hecdsa256_verify(NULL,ecdsa_test_sign[1].pub_key,hash,ecdsa_test_sign[0].signature);
        printf("hcrypto ecdsa256: verify 1 using signature 0 ret=%d\r\n",wrong_verify);
        if(wrong_verify)
        {
            ok=false;
        }
        hecdsa256_shared_key_t shared_key[2]= {};
        hecdsa256_ecdh256_keygen(NULL,ecdsa_test_sign[0].pub_key,ecdsa_test_sign[1].pri_key,shared_key[0]);
        hecdsa256_ecdh256_keygen(NULL,ecdsa_test_sign[1].pub_key,ecdsa_test_sign[0].pri_key,shared_key[1]);
        bool shared_same=(memcmp(shared_key[0],shared_key[1],sizeof(hecdsa256_shared_key_t))==0);
        printf("hcrypto ecdsa256: shared_key %s\r\n",shared_same?"ok":"failed");
        if(!shared_same)
        {
            ok=false;
        }
        printf("hcrypto ecdsa256: end!\r\n");
    }

    {
        /*
         * P-256 SHA256 验签向量。
         */
        hecdsa256_public_key_t public_key;
        hecdsa256_hash_t hash;
        hecdsa256_signature_t signature;
        bool data_ok=hecdsa_test_hex("032C150F429CE70F216C252CF5E062CE1F639CD5D165C7F89424072C27197D78B3",public_key,sizeof(public_key))
                     && hecdsa_test_hex("A591A6D40BF420404A011733CFB7B190D62C65BF0BCDA32B57B277D9AD9F146E",hash,sizeof(hash))
                     && hecdsa_test_hex("E7515177EC3817B77A4A94066AB3070817B7AA9D44A8A09F040DA250116E8972BA59B0F631258E59A9026BE5D84F60685F4CF22B9165A0C2736D5C21C8EC1862",signature,sizeof(signature));
        bool verify_ok=data_ok && hecdsa256_verify(NULL,public_key,hash,signature);
        hash[0]^=0x01;
        bool verify_changed=data_ok && hecdsa256_verify(NULL,public_key,hash,signature);
        printf("hcrypto ecdsa256: openssl P-256 verify test: %s,tamper: %s\r\n",verify_ok?"ok":"failed",(!verify_changed)?"ok":"failed");
        ok=(ok && verify_ok && !verify_changed);
    }

    {
        /*
         * secp256k1 密钥对与ECDH向量。
         */
        hecdsa256_private_key_t alice_private;
        hecdsa256_public_key_t alice_public;
        hecdsa256_public_key_t alice_public_expected;
        hecdsa256_private_key_t bob_private;
        hecdsa256_public_key_t bob_public;
        hecdsa256_public_key_t bob_public_expected;
        hecdsa256_shared_key_t shared_key[2]= {};
        hecdsa256_shared_key_t shared_key_expected;
        bool data_ok=hecdsa_test_hex("D5F23319FDA25F88C1245BB1EC62A6D3E7B63BBE6BE6E4A37F4045EAB0D092A7",alice_private,sizeof(alice_private))
                     && hecdsa_test_hex("03972B596591DCF427A51B3664346A7363608743EDF3EAD5277EC431526B626675",alice_public_expected,sizeof(alice_public_expected))
                     && hecdsa_test_hex("61EDAC05C8F7B2FF0E29281C9CA40961BD3E0394B42C8B54D307124F1EB023AC",bob_private,sizeof(bob_private))
                     && hecdsa_test_hex("03D8141E48939AEE424042C00F51B2EC7878C784C7B7B543809776EAA03AADADF3",bob_public_expected,sizeof(bob_public_expected))
                     && hecdsa_test_hex("A4745CC4D19CABB9E5CB0ABDD5C604CAB2846A4638AD844ED9175F3CADDA2DA1",shared_key_expected,sizeof(shared_key_expected));
        bool public_ok=data_ok
                       && hecdsa256_public_key_from_private(&hecdsa256_curve_secp256k1,alice_public,alice_private)
                       && hecdsa256_public_key_from_private(&hecdsa256_curve_secp256k1,bob_public,bob_private)
                       && (memcmp(alice_public,alice_public_expected,sizeof(alice_public))==0)
                       && (memcmp(bob_public,bob_public_expected,sizeof(bob_public))==0);
        bool ecdh_ok=public_ok
                     && hecdsa256_ecdh256_keygen(&hecdsa256_curve_secp256k1,bob_public,alice_private,shared_key[0])
                     && hecdsa256_ecdh256_keygen(&hecdsa256_curve_secp256k1,alice_public,bob_private,shared_key[1])
                     && (memcmp(shared_key[0],shared_key_expected,sizeof(shared_key_expected))==0)
                     && (memcmp(shared_key[1],shared_key_expected,sizeof(shared_key_expected))==0);
        printf("hcrypto ecdsa256: openssl secp256k1 keypair/ecdh test: %s\r\n",(public_ok && ecdh_ok)?"ok":"failed");
        ok=(ok && public_ok && ecdh_ok);
    }

    {
        /*
         * Additional curve sign/verify coverage.
         */
        const hecdsa256_curve_t *curves[]= {&hecdsa256_curve_secp256k1,&hecdsa256_curve_brainpoolP256r1};
        const char *names[]= {"secp256k1","brainpoolP256r1"};
        for(size_t i=0; i<sizeof(curves)/sizeof(curves[0]); i++)
        {
            hecdsa256_public_key_t public_key;
            hecdsa256_private_key_t private_key;
            hecdsa256_signature_t signature;
            hecdsa256_hash_t hash;
            memset(public_key,0,sizeof(public_key));
            memset(private_key,0,sizeof(private_key));
            memset(signature,0,sizeof(signature));
            hgetrandom(hash,sizeof(hash),0);
            bool keygen_ok=hecdsa256_keygen(curves[i],public_key,private_key);
            bool sign_ok=keygen_ok && hecdsa256_sign(curves[i],private_key,hash,signature);
            bool verify_ok=sign_ok && hecdsa256_verify(curves[i],public_key,hash,signature);
            printf("hcrypto ecdsa256: %s sign/verify test: %s\r\n",names[i],verify_ok?"ok":"failed");
            ok=(ok && verify_ok);
        }
    }

    {
        hecdsa224_private_key_t private_key;
        hecdsa224_public_key_t public_key;
        hecdsa224_public_key_t expected_public_key;
        hecdsa224_shared_key_t shared_key;
        hecdsa224_shared_key_t expected_shared_key;
        hecdsa224_public_key_t bob_public;
        bool bob_ok=hecdsa_test_hex("03EF5121EA1C13294AE6CA5D8F76463BF3B1B0C62A2121C6AA07878AD8",bob_public,sizeof(bob_public));
        bool data_ok=hecdsa_test_hex("DEA3B6341CC7EB22A28D9B7AFDF7B8DC7D501AE28B1AD00476240DBC",private_key,sizeof(private_key))
                     && hecdsa_test_hex("03C5973AA3CE178C118B3A8B068F6B7441CB608B2CC5DCD715832F8379",expected_public_key,sizeof(expected_public_key))
                     && hecdsa_test_hex("29D8B75934D74D5153BBB94E0370437C63ECC30BF3D2800ED1CB7EB5",expected_shared_key,sizeof(expected_shared_key));
        bool public_ok=data_ok && bob_ok && hecdsa224_public_key_from_private(&hecdsa224_curve_secp224r1,public_key,private_key)
                       && (memcmp(public_key,expected_public_key,sizeof(public_key))==0);
        bool ecdh_ok=public_ok
                     && hecdsa224_ecdh256_keygen(&hecdsa224_curve_secp224r1,bob_public,private_key,shared_key)
                     && (memcmp(shared_key,expected_shared_key,sizeof(shared_key))==0);
        printf("hcrypto ecdsa224: secp224r1 keypair/ecdh test: %s\r\n",(public_ok && ecdh_ok)?"ok":"failed");
        ok=(ok && public_ok && ecdh_ok);
    }

    {
        hecdsa384_private_key_t private_key;
        hecdsa384_public_key_t public_key;
        hecdsa384_public_key_t expected_public_key;
        hecdsa384_shared_key_t shared_key;
        hecdsa384_shared_key_t expected_shared_key;
        hecdsa384_public_key_t bob_public;
        bool bob_ok=hecdsa_test_hex("02F895015D14878B11F44EB72F62F2337A9EFEFD636912159D08FB0B332822816E63A733F7D0C178D469D06207C9BB9C08",bob_public,sizeof(bob_public));
        bool data_ok=hecdsa_test_hex("29D44AC6EB0563B89B3DD2A55B501C4DA502B5C2D57889E5F56C853FE07B2C64AE968CE393C9882EC8404239FFEB527C",private_key,sizeof(private_key))
                     && hecdsa_test_hex("03C79AEDFB2BA322E3E8217A471A61312928BF3FEE7CB06628AA076974E2545F39F645CE1A942A52C5525E0B9E71BF0685",expected_public_key,sizeof(expected_public_key))
                     && hecdsa_test_hex("B3CFE488126E2731FB7C19F82E94FCC05E1DD303649A9257E858030B795C2D344A054B0C44A24FD7F5821F531A9B8CFB",expected_shared_key,sizeof(expected_shared_key));
        bool public_ok=data_ok && bob_ok && hecdsa384_public_key_from_private(&hecdsa384_curve_secp384r1,public_key,private_key)
                       && (memcmp(public_key,expected_public_key,sizeof(public_key))==0);
        bool ecdh_ok=public_ok
                     && hecdsa384_ecdh256_keygen(&hecdsa384_curve_secp384r1,bob_public,private_key,shared_key)
                     && (memcmp(shared_key,expected_shared_key,sizeof(shared_key))==0);
        bool verify_ok=false;
        {
            hecdsa384_public_key_t verify_public_key;
            hecdsa384_hash_t hash;
            hecdsa384_signature_t signature;
            bool verify_data=hecdsa_test_hex("024BF4E52F958427EBB5915FB8C9595551B4D3A3FDAB67BADD9D6C3093F425BA43630DF71F42F0EB7CEAA94D9F6448A85D",verify_public_key,sizeof(verify_public_key))
                             && hecdsa_test_hex("F9B127F0D81EBCD17B7BA0EA131C660D340B05CE557C82160E0F793DE07D38179023942871ACB7002DFAFDFFFC8DEACE",hash,sizeof(hash));
            memset(signature,0,sizeof(signature));
            uint8_t r[24];
            uint8_t s[48];
            verify_data=verify_data && hecdsa_test_hex("389CB27E0BC8D21FA7E5F24CB74F58851313E696333AD68B",r,sizeof(r))
                        && hecdsa_test_hex("FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFC7634D81F4372DDF581A0DB248B0A77AECEC196ACCC52970",s,sizeof(s));
            if(verify_data)
            {
                memcpy(&signature[sizeof(signature)/2-sizeof(r)],r,sizeof(r));
                memcpy(&signature[sizeof(signature)/2],s,sizeof(s));
                verify_ok=hecdsa384_verify(&hecdsa384_curve_secp384r1,verify_public_key,hash,signature);
            }
        }
        printf("hcrypto ecdsa384: keypair/ecdh test: %s,openssl verify: %s\r\n",(public_ok && ecdh_ok)?"ok":"failed",verify_ok?"ok":"failed");
        ok=(ok && public_ok && ecdh_ok && verify_ok);
    }

    {
        hecdsa521_private_key_t private_key;
        hecdsa521_public_key_t public_key;
        hecdsa521_public_key_t expected_public_key;
        hecdsa521_shared_key_t shared_key;
        hecdsa521_shared_key_t expected_shared_key;
        hecdsa521_public_key_t bob_public;
        bool bob_ok=hecdsa_test_hex("02012EAD9F8F209A967BEBDB8B636B3F3B8A321694B328087EC79B2AB5B7697C3C56F204865B9E00C2D20C05339648E7CD90496956EFD1B772524FF55C6524EB26B39D",bob_public,sizeof(bob_public));
        bool data_ok=hecdsa_test_hex("01B1821C50A78DD9EBC1EB6E8B09D6161FFC7352210309D44FAC410DB02F3FFDDA302A7382B652ED6B08740D74C867F1E1A54444B9AA1F7DDB2661BEBE3AAD534637",private_key,sizeof(private_key))
                     && hecdsa_test_hex("0301B9F63125FFF80ECEA0ECB9454554BADA58E6DF10295764FBF617D61FC2EF8ABA086821632C121F3950C5F23BE3D8F3B56ABDF208B8920364622D9CF563EB6FFED7",expected_public_key,sizeof(expected_public_key))
                     && hecdsa_test_hex("01DD4AA9037BB4AD298B420998DCD32B3A9AF1CDA8B7919E372AEB4E54CCFB4D2409A340ED896BFBC5DD462F8D96B8784BC17B29DB3CA04700E6EC752F9BEC777695",expected_shared_key,sizeof(expected_shared_key));
        bool public_ok=data_ok && bob_ok && hecdsa521_public_key_from_private(&hecdsa521_curve_secp521r1,public_key,private_key)
                       && (memcmp(public_key,expected_public_key,sizeof(public_key))==0);
        bool ecdh_ok=public_ok
                     && hecdsa521_ecdh256_keygen(&hecdsa521_curve_secp521r1,bob_public,private_key,shared_key)
                     && (memcmp(shared_key,expected_shared_key,sizeof(shared_key))==0);
        printf("hcrypto ecdsa521: secp521r1 keypair/ecdh test: %s\r\n",(public_ok && ecdh_ok)?"ok":"failed");
        ok=(ok && public_ok && ecdh_ok);
    }

    ok=(ok && hecdsa_test_point_validation());
    ok=(ok && hecdsa_test_private_range());

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hecdsa_test(argc,argv);
}
