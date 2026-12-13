/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hecdsa_prime_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hecdsa_prime_test_is_zero(const uint8_t *value,size_t value_length)
{
    for(size_t i=0; i<value_length; i++)
    {
        if(value[i]!=0)
        {
            return false;
        }
    }
    return true;
}

static void hecdsa_prime_test_report(const char *curve,const char *item,bool pass,bool *ok)
{
    printf("hcrypto ecdsa prime %s %s: %s\r\n",curve,item,pass?"ok":"failed");
    *ok=(*ok && pass);
}

/*
 * OpenSSL 向量说明：
 * - 私钥、公钥与共享密钥来自 OpenSSL test/recipes/30-test_evp_data/evppkey_brainpool.txt
 *   以及 test/recipes/30-test_evp_data/evppkey_ecdh.txt(prime192v1)。
 * - 公钥为压缩形式(0x02/0x03 || x)，由向量中的未压缩公钥转换得到。
 * - 签名由 OpenSSL pkeyutl 对固定摘要生成，签名按 r || s 定长编码。
 */
#define HECDSA_PRIME_CURVE_TEST(SIZE,CURVE,BYTES,PRIVA_HEX,PUBA_HEX,PRIVB_HEX,PUBB_HEX,SHARED_HEX,HASH_HEX,SIG_HEX,BADPUB_HEX,P_HEX,N_HEX) \
do \
{ \
    const char *curve_name=#CURVE; \
    const hecdsa##SIZE##_curve_t *curve=&hecdsa##SIZE##_curve_##CURVE; \
    hecdsa##SIZE##_private_key_t priv_a,priv_b,priv_edge; \
    hecdsa##SIZE##_public_key_t pub_a,pub_b,pub_check,pub_bad; \
    hecdsa##SIZE##_public_decompress_key_t decomp; \
    hecdsa##SIZE##_shared_key_t shared_ab,shared_ba,shared_expected,shared_bad; \
    hecdsa##SIZE##_hash_t hash,hash_bad; \
    hecdsa##SIZE##_signature_t signature,signature_bad; \
    bool data_ok=hecdsa_prime_test_hex(PRIVA_HEX,priv_a,sizeof(priv_a)) \
                 && hecdsa_prime_test_hex(PUBA_HEX,pub_a,sizeof(pub_a)) \
                 && hecdsa_prime_test_hex(PRIVB_HEX,priv_b,sizeof(priv_b)) \
                 && hecdsa_prime_test_hex(PUBB_HEX,pub_b,sizeof(pub_b)) \
                 && hecdsa_prime_test_hex(SHARED_HEX,shared_expected,sizeof(shared_expected)) \
                 && hecdsa_prime_test_hex(HASH_HEX,hash,sizeof(hash)) \
                 && hecdsa_prime_test_hex(SIG_HEX,signature,sizeof(signature)) \
                 && hecdsa_prime_test_hex(BADPUB_HEX,pub_bad,sizeof(pub_bad)) \
                 && hecdsa_prime_test_hex(P_HEX,priv_edge,sizeof(priv_edge)); \
    hecdsa_prime_test_report(curve_name,"vector",data_ok,&ok); \
    if(!data_ok) \
    { \
        break; \
    } \
    { \
        bool pk_ok=hecdsa##SIZE##_public_key_from_private(curve,pub_check,priv_a) \
                   && (memcmp(pub_check,pub_a,sizeof(pub_a))==0); \
        hecdsa_prime_test_report(curve_name,"public key",pk_ok,&ok); \
    } \
    { \
        hecdsa##SIZE##_public_key_t pub_b_check; \
        bool decomp_ok=hecdsa##SIZE##_public_key_decompress(curve,pub_a,decomp) \
                       && hecdsa##SIZE##_public_key_from_private(curve,pub_b_check,priv_b) \
                       && (memcmp(pub_b_check,pub_b,sizeof(pub_b))==0) \
                       && (memcmp(decomp,pub_a+1,BYTES)==0); \
        hecdsa_prime_test_report(curve_name,"decompress",decomp_ok,&ok); \
    } \
    { \
        bool ecdh_ab=hecdsa##SIZE##_ecdh256_keygen(curve,pub_b,priv_a,shared_ab); \
        bool ecdh_ba=hecdsa##SIZE##_ecdh256_keygen(curve,pub_a,priv_b,shared_ba); \
        bool ecdh_ok=ecdh_ab && ecdh_ba \
                     && (memcmp(shared_ab,shared_expected,sizeof(shared_expected))==0) \
                     && (memcmp(shared_ba,shared_expected,sizeof(shared_expected))==0); \
        hecdsa_prime_test_report(curve_name,"ecdh",ecdh_ok,&ok); \
    } \
    { \
        memset(shared_bad,0xA5,sizeof(shared_bad)); \
        bool bad_peer=(hecdsa##SIZE##_ecdh256_keygen(curve,pub_bad,priv_a,shared_bad)==0) \
                      && hecdsa_prime_test_is_zero(shared_bad,sizeof(shared_bad)); \
        memset(priv_edge,0,sizeof(priv_edge)); \
        bool zero_private=(hecdsa##SIZE##_ecdh256_keygen(curve,pub_b,priv_edge,shared_bad)==0) \
                          && hecdsa_prime_test_is_zero(shared_bad,sizeof(shared_bad)); \
        hecdsa_prime_test_report(curve_name,"ecdh negative",bad_peer && zero_private,&ok); \
    } \
    { \
        bool n_decoded=hecdsa_prime_test_hex(N_HEX,priv_edge,sizeof(priv_edge)); \
        bool n_private=n_decoded \
                        && (hecdsa##SIZE##_ecdh256_keygen(curve,pub_b,priv_edge,shared_bad)==0) \
                        && hecdsa_prime_test_is_zero(shared_bad,sizeof(shared_bad)) \
                        && (hecdsa##SIZE##_public_key_from_private(curve,pub_check,priv_edge)==0); \
        memset(priv_edge,0xFF,sizeof(priv_edge)); \
        bool ff_private=(hecdsa##SIZE##_public_key_from_private(curve,pub_check,priv_edge)==0); \
        memset(priv_edge,0,sizeof(priv_edge)); \
        bool zero_public=(hecdsa##SIZE##_public_key_from_private(curve,pub_check,priv_edge)==0); \
        hecdsa_prime_test_report(curve_name,"private boundary",n_private && ff_private && zero_public,&ok); \
    } \
    { \
        bool verify_ok=hecdsa##SIZE##_verify(curve,pub_a,hash,signature); \
        memcpy(hash_bad,hash,sizeof(hash)); \
        hash_bad[0]^=0x01; \
        bool hash_rejected=(hecdsa##SIZE##_verify(curve,pub_a,hash_bad,signature)==0); \
        memcpy(signature_bad,signature,sizeof(signature)); \
        signature_bad[0]^=0x01; \
        bool signature_rejected=(hecdsa##SIZE##_verify(curve,pub_a,hash,signature_bad)==0); \
        hecdsa_prime_test_report(curve_name,"verify kat",verify_ok && hash_rejected && signature_rejected,&ok); \
    } \
    { \
        bool sign_ok=hecdsa##SIZE##_sign(curve,priv_a,hash,signature_bad) \
                     && hecdsa##SIZE##_verify(curve,pub_a,hash,signature_bad); \
        hecdsa_prime_test_report(curve_name,"sign",sign_ok,&ok); \
    } \
    { \
        memset(priv_edge,0,sizeof(priv_edge)); \
        bool zero_sign=(hecdsa##SIZE##_sign(curve,priv_edge,hash,signature_bad)==0); \
        memset(priv_edge,0xFF,sizeof(priv_edge)); \
        bool ff_sign=(hecdsa##SIZE##_sign(curve,priv_edge,hash,signature_bad)==0); \
        bool n_sign=hecdsa_prime_test_hex(N_HEX,priv_edge,sizeof(priv_edge)) \
                    && (hecdsa##SIZE##_sign(curve,priv_edge,hash,signature_bad)==0); \
        hecdsa_prime_test_report(curve_name,"sign private boundary",zero_sign && ff_sign && n_sign,&ok); \
    } \
    { \
        bool keygen_ok=true; \
        for(size_t i=0; i<4; i++) \
        { \
            hecdsa##SIZE##_public_key_t gen_pub; \
            hecdsa##SIZE##_private_key_t gen_priv; \
            bool gen=hecdsa##SIZE##_keygen(curve,gen_pub,gen_priv); \
            bool gen_decomp=gen && hecdsa##SIZE##_public_key_decompress(curve,gen_pub,decomp); \
            bool gen_derive=gen && hecdsa##SIZE##_public_key_from_private(curve,pub_check,gen_priv) \
                            && (memcmp(pub_check,gen_pub,sizeof(gen_pub))==0); \
            keygen_ok=keygen_ok && gen && gen_decomp && gen_derive; \
        } \
        hecdsa_prime_test_report(curve_name,"keygen",keygen_ok,&ok); \
    } \
    { \
        memcpy(pub_bad,pub_a,sizeof(pub_bad)); \
        pub_bad[0]=0x04; \
        bool prefix_rejected=(hecdsa##SIZE##_public_key_decompress(curve,pub_bad,decomp)==0) \
                             && (hecdsa##SIZE##_ecdh256_keygen(curve,pub_bad,priv_a,shared_bad)==0); \
        memset(pub_bad,0,sizeof(pub_bad)); \
        bool zero_rejected=(hecdsa##SIZE##_public_key_decompress(curve,pub_bad,decomp)==0) \
                           && (hecdsa##SIZE##_ecdh256_keygen(curve,pub_bad,priv_a,shared_bad)==0); \
        memset(pub_bad,0xFF,sizeof(pub_bad)); \
        bool ff_rejected=(hecdsa##SIZE##_public_key_decompress(curve,pub_bad,decomp)==0) \
                         && (hecdsa##SIZE##_ecdh256_keygen(curve,pub_bad,priv_a,shared_bad)==0); \
        memset(pub_bad,0,sizeof(pub_bad)); \
        pub_bad[0]=0x02; \
        hecdsa_prime_test_hex(P_HEX,priv_edge,sizeof(priv_edge)); \
        memcpy(pub_bad+1,priv_edge,sizeof(priv_edge)); \
        bool x_p_rejected=(hecdsa##SIZE##_public_key_decompress(curve,pub_bad,decomp)==0); \
        hecdsa_prime_test_hex(BADPUB_HEX,pub_bad,sizeof(pub_bad)); \
        memset(shared_bad,0xA5,sizeof(shared_bad)); \
        bool wrong_curve_rejected=(hecdsa##SIZE##_public_key_decompress(curve,pub_bad,decomp)==0) \
                                  && (hecdsa##SIZE##_ecdh256_keygen(curve,pub_bad,priv_a,shared_bad)==0) \
                                  && hecdsa_prime_test_is_zero(shared_bad,sizeof(shared_bad)); \
        hecdsa_prime_test_report(curve_name,"point negative",prefix_rejected && zero_rejected && ff_rejected && x_p_rejected && wrong_curve_rejected,&ok); \
    } \
    { \
        hecdsa##SIZE##_curve_t tampered; \
        memcpy(&tampered,curve,sizeof(tampered)); \
        tampered.b[0]^=0x01; \
        bool tampered_b=(hecdsa##SIZE##_verify(&tampered,pub_a,hash,signature)==0); \
        memcpy(&tampered,curve,sizeof(tampered)); \
        tampered.n[0]^=0x01; \
        bool tampered_n=(hecdsa##SIZE##_verify(&tampered,pub_a,hash,signature)==0); \
        hecdsa_prime_test_report(curve_name,"tamper",tampered_b && tampered_n,&ok); \
    } \
} while(0)

static bool hecdsa_prime_test_curve_192_alias(void)
{
    bool ok=true;
    const hecdsa192_curve_t *aliases[]= {&hecdsa192_curve_secp192r1,&hecdsa192_curve_prime192v1};
    bool same=memcmp(aliases[0],aliases[1],sizeof(hecdsa192_curve_t))==0;
    hecdsa_prime_test_report("secp192r1/prime192v1","same params",same,&ok);
    {
        hecdsa192_private_key_t private_key;
        hecdsa192_public_key_t public_key,public_key_alias;
        hecdsa192_hash_t hash;
        hecdsa192_signature_t signature;
        bool data_ok=hecdsa_prime_test_hex("f17d7bd214da83d94cc554dd4b6d0acf973a29eddc50abf7",private_key,sizeof(private_key))
                     && hecdsa_prime_test_hex("02E26E91AE6330A3913D6D58B604A20A4ACFBE16AA1BDB42D6",public_key,sizeof(public_key))
                     && hecdsa_prime_test_hex("A1B2C3D4E5F60718293A4B5C6D7E8F90A1B2C3D4E5F60718",hash,sizeof(hash));
        bool derive_ok=data_ok
                       && hecdsa192_public_key_from_private(aliases[0],public_key_alias,private_key)
                       && (memcmp(public_key_alias,public_key,sizeof(public_key))==0)
                       && hecdsa192_public_key_from_private(aliases[1],public_key_alias,private_key)
                       && (memcmp(public_key_alias,public_key,sizeof(public_key))==0);
        bool sign_ok=derive_ok
                     && hecdsa192_sign(aliases[0],private_key,hash,signature)
                     && hecdsa192_verify(aliases[1],public_key,hash,signature)
                     && hecdsa192_sign(aliases[1],private_key,hash,signature)
                     && hecdsa192_verify(aliases[0],public_key,hash,signature);
        hecdsa_prime_test_report("secp192r1/prime192v1","cross verify",derive_ok && sign_ok,&ok);
    }
    {
        hecdsa192_private_key_t private_a,private_b;
        hecdsa192_public_key_t public_a,public_b;
        hecdsa192_shared_key_t shared[4];
        bool data_ok=hecdsa_prime_test_hex("945e49c7357d0e87b39f784ba2289dbf2e539c803b691fa3",private_a,sizeof(private_a))
                     && hecdsa_prime_test_hex("8ddbbde422f50d0306a6c3a6b1f60e023179716f7d6d089e",private_b,sizeof(private_b));
        bool derive_ok=data_ok
                       && hecdsa192_public_key_from_private(aliases[0],public_a,private_a)
                       && hecdsa192_public_key_from_private(aliases[1],public_b,private_b);
        bool ecdh_ok=derive_ok
                     && hecdsa192_ecdh256_keygen(aliases[0],public_b,private_a,shared[0])
                     && hecdsa192_ecdh256_keygen(aliases[1],public_a,private_b,shared[1])
                     && hecdsa192_ecdh256_keygen(aliases[0],public_a,private_b,shared[2])
                     && hecdsa192_ecdh256_keygen(aliases[1],public_b,private_a,shared[3])
                     && (memcmp(shared[0],shared[1],sizeof(hecdsa192_shared_key_t))==0)
                     && (memcmp(shared[0],shared[2],sizeof(hecdsa192_shared_key_t))==0)
                     && (memcmp(shared[0],shared[3],sizeof(hecdsa192_shared_key_t))==0);
        hecdsa_prime_test_report("secp192r1/prime192v1","cross ecdh",derive_ok && ecdh_ok,&ok);
    }
    return ok;
}

static bool hecdsa_prime_test(void)
{
    bool ok=true;
    HECDSA_PRIME_CURVE_TEST(160,brainpoolP160r1,20,
                            "a3452233ce79d76b87b2bd83908398832c524319",
                            "028ECE6612EAAFEF1CDC3F539FAFBE0AA42D73D8C6",
                            "9abd15ab767f7de5eaf6d83db3c7712579ded5d5",
                            "030BBEA2F05704542EC3746DF6A788993EA62E1F6B",
                            "2e75cb6a8f13951b437e04a0ed1d714a610036cc",
                            "A1B2C3D4E5F60718293A4B5C6D7E8F90A1B2C3D4",
                            "0B62E0D8DDC65E4FF8BA286AFD647C6D8DBA41584A2BE0DE50A042CA94B1EECFAEA45DE6A8479793",
                            "020000000000000000000000000000000000000001",
                            "E95E4A5F737059DC60DFC7AD95B3D8139515620F",
                            "E95E4A5F737059DC60DF5991D45029409E60FC09");
    HECDSA_PRIME_CURVE_TEST(192,brainpoolP192r1,24,
                            "945e49c7357d0e87b39f784ba2289dbf2e539c803b691fa3",
                            "0242D432A059AC7EBA0C82756B76B8DA4F3A4C7747D437AF8A",
                            "8ddbbde422f50d0306a6c3a6b1f60e023179716f7d6d089e",
                            "0389EAC82D6601FC85ECB539B57FDD445E52FD2F6E3E542334",
                            "2b34396d02a40df0b9f8f9c0b8623be05b41249fbd69e02a",
                            "A1B2C3D4E5F60718293A4B5C6D7E8F90A1B2C3D4E5F60718",
                            "5DEDBFC3A072F3E45BCA5105C94A9B6F70B50234E841CEDB9C3706DEFBB84E4E36170233BA26434862AA46C6D0018E8F",
                            "02000000000000000000000000000000000000000000000001",
                            "C302F41D932A36CDA7A3463093D18DB78FCE476DE1A86297",
                            "C302F41D932A36CDA7A3462F9E9E916B5BE8F1029AC4ACC1");
    HECDSA_PRIME_CURVE_TEST(192,secp192r1,24,
                            "f17d7bd214da83d94cc554dd4b6d0acf973a29eddc50abf7",
                            "02E26E91AE6330A3913D6D58B604A20A4ACFBE16AA1BDB42D6",
                            "5ec1aa97359958caa9e6b8410463fa145dedff8e9ce19b21",
                            "02A4A7034910FFF516EB962820C3526DBA8B2AABB3ECCAC1AC",
                            "be2a779b587f8f5d7c9d8f006e0a6d0e996c9c63c255f861",
                            "A1B2C3D4E5F60718293A4B5C6D7E8F90A1B2C3D4E5F60718",
                            "2CB34331F9F598E1087333EC8265CFC9371FF7C1DD85019C9EF5A9B4A6D1F5ABDE6C97355C596F53CAAF8964D2929AE5",
                            "02000000000000000000000000000000000000000000000001",
                            "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFFFFFFFFFFFFF",
                            "FFFFFFFFFFFFFFFFFFFFFFFF99DEF836146BC9B1B4D22831");
    HECDSA_PRIME_CURVE_TEST(224,brainpoolP224r1,28,
                            "1e195290d4c525b652cbbf420030f0a3ce799c7dbe716c704a5e81a5",
                            "031178F8A39B681D322533C73EB08DE843A7AF933CCCA6F90876BB492C",
                            "cec94c80610d453ae2316bc37c6accfe294ba73cb426cefd5225732c",
                            "028186BB8F8F3CCC0E8A1A659B6B4B3BB74B703A97641D4C407968394F",
                            "477240c0587dea6aecfcac5a154d7ba3a5d4eb1ab30a69012d4401de",
                            "A1B2C3D4E5F60718293A4B5C6D7E8F90A1B2C3D4E5F60718293A4B5C",
                            "76680673BA679C19A373EB316D5ADBCF2F281798B4F859E154A084A4369CAC3FC59E4D279AB98CB38F91C5007167B4FCA123DA766BB4F943",
                            "0200000000000000000000000000000000000000000000000000000002",
                            "D7C134AA264366862A18302575D1D787B09F075797DA89F57EC8C0FF",
                            "D7C134AA264366862A18302575D0FB98D116BC4B6DDEBCA3A5A7939F");
    HECDSA_PRIME_CURVE_TEST(320,brainpoolP320r1,40,
                            "a611b5cc1f94da545d7ad899964f42e3eabb00f27dc6a190d3e18fabaf3e5a6c99a27d650d1439fe",
                            "02CF53693F50DA3F954E5435A5F717C7D4A3954D5F124D11BC46DA6353BCA6AF0E82441EBA57204978",
                            "3ba32d161b3c770ba5d2245bc9fb2cc6d145e946edab6a07973be414be6ae2e2d263ba51703cf8bf",
                            "03CE74C83A6804C862AE51D0AA3326563FCA651D1D7EF9AE7680EDD36A98DE529E8BDE1EBDF4C798F1",
                            "4ee386c231d0a7c9bb6dc05362f56ca70bf7ba5dcb66d8c4574c0497fdab6a5b79818a64ff5dc87e",
                            "A1B2C3D4E5F60718293A4B5C6D7E8F90A1B2C3D4E5F60718293A4B5C6D7E8F90A1B2C3D4E5F60718",
                            "AD54C9A6BAE2644D9425493574A610CFC6C7BDD3E4E772D7CBD3CE5EDCB5F7FBA76AA4537E2CFDD074EB074DFBEA6F5E6E2D73826413CB73163373741189A4488161900CB999D34811B6AA1B7C86A47B",
                            "0200000000000000000000000000000000000000000000000000000000000000000000000000000004",
                            "D35E472036BC4FB7E13C785ED201E065F98FCFA6F6F40DEF4F92B9EC7893EC28FCD412B1F1B32E27",
                            "D35E472036BC4FB7E13C785ED201E065F98FCFA5B68F12A32D482EC7EE8658E98691555B44C59311");
    ok=(ok && hecdsa_prime_test_curve_192_alias());
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    return hecdsa_prime_test()?0:1;
}
