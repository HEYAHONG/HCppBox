/*
 * hbox 单元测试
 * 常量时间侧信道加固:正确性、边界、失败清零与编译期开关路径验证。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <chrono>
#include "hbox.h"
#include "hcrypto/hconstanttime.h"

static bool test_hex(const char *hex,uint8_t *value,size_t value_length)
{
    if(strlen(hex)!=value_length*2)
    {
        return false;
    }
    for(size_t i=0;i<value_length;i++)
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

static bool test_is_zero(const uint8_t *value,size_t value_length)
{
    uint8_t aggregate=0;
    for(size_t i=0;i<value_length;i++)
    {
        aggregate|=value[i];
    }
    return aggregate==0;
}

static void test_words_to_be(uint8_t *out,size_t out_length,const uint64_t *words,size_t digits)
{
    for(size_t i=0;i<out_length;i++)
    {
        size_t bit_index=(out_length-1-i)*8;
        size_t word=bit_index/64;
        size_t shift=bit_index%64;
        if(word<digits)
        {
            out[i]=(uint8_t)(words[word]>>shift);
        }
        else
        {
            out[i]=0;
        }
    }
}

static uint64_t test_scalar_delta(const hcrypto_constant_time_test_state_t *before,const hcrypto_constant_time_test_state_t *after)
{
    return after->scalar_mul_count-before->scalar_mul_count;
}

static uint64_t test_modmul_delta(const hcrypto_constant_time_test_state_t *before,const hcrypto_constant_time_test_state_t *after)
{
    return after->modmul_count-before->modmul_count;
}

static uint64_t test_modinv_delta(const hcrypto_constant_time_test_state_t *before,const hcrypto_constant_time_test_state_t *after)
{
    return after->modinv_count-before->modinv_count;
}

static bool test_ecdsa_prime(bool enabled,const char *name)
{
    bool ok=true;
    hecdsa256_private_key_t priv_one,priv_two,priv_sign,priv_zero,priv_ff;
    hecdsa256_public_key_t pub_one,pub_two,pub_sign,pub_check,pub_bad;
    hecdsa256_public_decompress_key_t decomp;
    hecdsa256_shared_key_t shared_ab,shared_ba,shared_bad;
    hecdsa256_hash_t hash;
    hecdsa256_signature_t signature,tampered;
    const hecdsa256_curve_t *curve=&hecdsa256_curve_secp256r1;
    hcrypto_constant_time_test_state_t before,after;

    memset(priv_one,0,sizeof(priv_one));
    priv_one[sizeof(priv_one)-1]=1;
    memset(priv_two,0,sizeof(priv_two));
    priv_two[sizeof(priv_two)-1]=2;
    memset(priv_zero,0,sizeof(priv_zero));
    memset(priv_ff,0xFF,sizeof(priv_ff));
    for(size_t i=0;i<sizeof(priv_sign);i++)
    {
        priv_sign[i]=(uint8_t)(i+1);
    }
    memset(hash,0x5A,sizeof(hash));

    hcrypto_constant_time_test_reset_counts();
    hcrypto_constant_time_test_get_state(&before);
    bool derive_one=hecdsa256_public_key_from_private(curve,pub_one,priv_one)!=0;
    hcrypto_constant_time_test_get_state(&after);
    bool counter_ok=((test_scalar_delta(&before,&after)>0)==enabled);

    uint8_t expected_x[32];
    test_words_to_be(expected_x,sizeof(expected_x),curve->x,sizeof(curve->x)/sizeof(curve->x[0]));
    uint8_t expected_prefix=(uint8_t)(0x02u|(uint8_t)(curve->y[0]&1u));
    bool generator_ok=derive_one && (pub_one[0]==expected_prefix)
                      && (memcmp(pub_one+1,expected_x,sizeof(expected_x))==0);

    bool pair_ok=hecdsa256_public_key_from_private(curve,pub_two,priv_two)!=0
                 && hecdsa256_public_key_decompress(curve,pub_one,decomp)!=0
                 && memcmp(decomp,pub_one+1,32)==0
                 && (memcmp(pub_one,pub_two,sizeof(pub_one))!=0)
                 && hecdsa256_public_key_from_private(curve,pub_check,priv_one)!=0
                 && memcmp(pub_check,pub_one,sizeof(pub_one))==0;

    bool ecdh_ok=hecdsa256_ecdh256_keygen(curve,pub_two,priv_one,shared_ab)!=0
                 && hecdsa256_ecdh256_keygen(curve,pub_one,priv_two,shared_ba)!=0
                 && (memcmp(shared_ab,shared_ba,sizeof(shared_ab))==0)
                 && !test_is_zero(shared_ab,sizeof(shared_ab));

    bool sign_pub_ok=hecdsa256_public_key_from_private(curve,pub_sign,priv_sign)!=0;
    memset(signature,0,sizeof(signature));
    hcrypto_constant_time_test_get_state(&before);
    bool sign_ok=sign_pub_ok && hecdsa256_sign(curve,priv_sign,hash,signature)!=0;
    hcrypto_constant_time_test_get_state(&after);
    bool sign_counter_ok=((test_scalar_delta(&before,&after)>0)==enabled)
                         && ((test_modmul_delta(&before,&after)>0)==enabled)
                         && ((test_modinv_delta(&before,&after)>0)==enabled);
    bool verify_ok=sign_ok && hecdsa256_verify(curve,pub_sign,hash,signature)!=0;
    memcpy(tampered,signature,sizeof(tampered));
    tampered[0]^=0x01;
    bool tamper_reject=sign_ok && hecdsa256_verify(curve,pub_sign,hash,tampered)==0;

    bool boundary_ok=true;
    memset(pub_check,0xA5,sizeof(pub_check));
    boundary_ok=boundary_ok && (hecdsa256_public_key_from_private(curve,pub_check,priv_zero)==0);
    boundary_ok=boundary_ok && (hecdsa256_public_key_from_private(curve,pub_check,priv_ff)==0);
    memset(signature,0xA5,sizeof(signature));
    bool zero_sign=(hecdsa256_sign(curve,priv_zero,hash,signature)==0) && test_is_zero(signature,sizeof(signature));
    memset(signature,0xA5,sizeof(signature));
    bool ff_sign=(hecdsa256_sign(curve,priv_ff,hash,signature)==0) && test_is_zero(signature,sizeof(signature));
    memset(pub_bad,0,sizeof(pub_bad));
    pub_bad[0]=0x04;
    bool bad_point=(hecdsa256_public_key_decompress(curve,pub_bad,decomp)==0);
    memset(shared_bad,0xA5,sizeof(shared_bad));
    bool bad_peer=(hecdsa256_ecdh256_keygen(curve,pub_bad,priv_one,shared_bad)==0)
                  && test_is_zero(shared_bad,sizeof(shared_bad));
    boundary_ok=boundary_ok && zero_sign && ff_sign && bad_point && bad_peer;

    bool pass=ok && generator_ok && pair_ok && ecdh_ok && verify_ok && tamper_reject
              && boundary_ok && counter_ok && sign_counter_ok;
    if(!pass)
    {
        printf("hcrypto constant-time %s detail: gen=%d pair=%d ecdh=%d verify=%d tamper=%d boundary=%d counter=%d sign_counter=%d\r\n",
               name,generator_ok?1:0,pair_ok?1:0,ecdh_ok?1:0,verify_ok?1:0,tamper_reject?1:0,boundary_ok?1:0,counter_ok?1:0,sign_counter_ok?1:0);
    }
    printf("hcrypto constant-time %s ecdsa prime: %s\r\n",name,pass?"ok":"failed");
    return pass;
}

static bool test_sm2(bool enabled)
{
    bool ok=true;
    hsm2_private_key_t private_key,random,zero_private;
    hsm2_public_key_t public_key,public_expected;
    hsm2_digest_t digest;
    hsm2_signature_t signature,signature_expected,signature_zero;
    hcrypto_constant_time_test_state_t before,after;

    memset(&private_key,0,sizeof(private_key));
    memset(&random,0,sizeof(random));
    memset(&digest,0,sizeof(digest));
    memset(&signature,0,sizeof(signature));
    memset(&signature_zero,0x3C,sizeof(signature_zero));
    memset(&zero_private,0,sizeof(zero_private));
    memset(random,0x11,sizeof(random));

    bool data_ok=test_hex("D09156733017BDAD809FD9BBD8C693F60230593169B6F94AAF1C8EE138CC99B5",private_key,sizeof(private_key))
                 && test_hex("04393A2AD9E27E43ACAAAB85A19D3B85591E14406157175ADDD37BF77FF0CAF9ED37FCF3A8B4F55C038523261FCA6636AFE6A7AFA2A1482A606F5CB3A18B2E2A1E",public_expected,sizeof(public_expected))
                 && test_hex("852611F744AF045689DCFBF4C0437730D2D2DE332AB7F0FC02769C5FAB8A894305CB8D655B6200D0F35F9DA556EFFF9559A4AF8767ED8B5033B058B0BB1B8CB6",signature_expected,sizeof(signature_expected));

    hcrypto_constant_time_test_reset_counts();
    hcrypto_constant_time_test_get_state(&before);
    bool pub_ok=data_ok && hsm2_public_key_from_private(&hsm2_curve_sm2,public_key,private_key)!=0
                && memcmp(public_key,public_expected,sizeof(public_key))==0;
    hcrypto_constant_time_test_get_state(&after);
    bool pub_counter_ok=((test_scalar_delta(&before,&after)>0)==enabled);

    hcrypto_constant_time_test_get_state(&before);
    bool sign_ok=data_ok && hsm2_sign_digest(&hsm2_curve_sm2,private_key,digest,random,signature)!=0;
    hcrypto_constant_time_test_get_state(&after);
    bool sign_counter_ok=((test_scalar_delta(&before,&after)>0)==enabled)
                         && ((test_modmul_delta(&before,&after)>0)==enabled)
                         && ((test_modinv_delta(&before,&after)>0)==enabled);
    bool kat_ok=sign_ok && (memcmp(signature,signature_expected,sizeof(signature))==0);
    bool verify_ok=sign_ok && hsm2_verify_hash(&hsm2_curve_sm2,public_key,digest,signature)!=0;

    bool boundary_ok=(hsm2_sign_digest(&hsm2_curve_sm2,private_key,digest,zero_private,signature_zero)==0)
                     && test_is_zero(signature_zero,sizeof(signature_zero));
    memset(signature_zero,0x3C,sizeof(signature_zero));
    bool zero_private_sign=(hsm2_sign_digest(&hsm2_curve_sm2,zero_private,digest,random,signature_zero)==0)
                           && test_is_zero(signature_zero,sizeof(signature_zero));
    uint8_t random_n[HSM2_BYTES];
    memcpy(random_n,random,sizeof(random_n));
    /* 随机数等于阶n必须拒绝并清零签名 */
    bool n_ok=test_hex("FFFFFFFEFFFFFFFFFFFFFFFFFFFFFFFF7203DF6B21C6052B53BBF40939D54123",random_n,sizeof(random_n));
    memset(signature_zero,0x3C,sizeof(signature_zero));
    bool n_random=(n_ok && hsm2_sign_digest(&hsm2_curve_sm2,private_key,digest,random_n,signature_zero)==0)
                  && test_is_zero(signature_zero,sizeof(signature_zero));

    /* 同一随机数重复签名结果稳定 */
    hsm2_signature_t repeat_signature;
    memset(repeat_signature,0,sizeof(repeat_signature));
    bool repeat_ok=sign_ok && hsm2_sign_digest(&hsm2_curve_sm2,private_key,digest,random,repeat_signature)!=0
                   && memcmp(repeat_signature,signature,sizeof(signature))==0;

    ok=ok && pub_ok && pub_counter_ok && sign_ok && sign_counter_ok && kat_ok && verify_ok
       && boundary_ok && zero_private_sign && n_random && repeat_ok;
    printf("hcrypto constant-time sm2: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool test_ed448(bool enabled)
{
    static hed448_context_t ctx;
    hed448_secret_key_t secret= {0};
    hed448_public_key_t pub= {0};
    hed448_public_key_t expected= {0};
    hcrypto_constant_time_test_state_t before,after;
    bool data_ok=test_hex("c4eab05d357007c632f3dbb48489924d552b08fe0c353a0d4a1f00acda2c463afbea67c5e8d2877c5e3bc397a659949ef8021e954e0a12274e",secret,sizeof(secret))
                 && test_hex("43ba28f430cdff456ae531545f7ecd0ac834a55d9358c0372bfa0c6c6798c0866aea01eb00742802b8438ea4cb82169c235160627b4c3a9480",expected,sizeof(expected));
    hcrypto_constant_time_test_reset_counts();
    hcrypto_constant_time_test_get_state(&before);
    if(data_ok)
    {
        hed448_sec_to_pub(&ctx,pub,secret);
    }
    hcrypto_constant_time_test_get_state(&after);
    bool counter_ok=((test_scalar_delta(&before,&after)>0)==enabled);
    bool ok=data_ok && counter_ok && (memcmp(pub,expected,sizeof(pub))==0);
    printf("hcrypto constant-time ed448: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool test_x448(bool enabled)
{
    uint8_t scalar[HX448_BYTES];
    uint8_t point[HX448_BYTES];
    uint8_t out1[HX448_BYTES];
    uint8_t out2[HX448_BYTES];
    memset(scalar,0x11,sizeof(scalar));
    memset(point,0,sizeof(point));
    point[0]=5;
    hcrypto_constant_time_test_state_t before,after;
    hcrypto_constant_time_test_reset_counts();
    hcrypto_constant_time_test_get_state(&before);
    hx448_scalarmult(out1,scalar,point);
    hcrypto_constant_time_test_get_state(&after);
    hx448_scalarmult(out2,scalar,point);
    bool counter_ok=((test_scalar_delta(&before,&after)>0)==enabled);
    bool ok=counter_ok && (memcmp(out1,out2,sizeof(out1))==0) && !test_is_zero(out1,sizeof(out1));
    printf("hcrypto constant-time x448: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool test_gost(bool enabled)
{
    const hgost_curve_t *curve=hgost_curve_get(HGOST_CURVE_GC256A);
    uint8_t priv_a[32],priv_b[32],pub_b[64],pub[64];
    uint8_t ukm[8],out256[32],ecdh[64],expected_pub[64],expected_vko[32],expected_ecdh[32];
    bool data_ok=(curve!=NULL)
                 && test_hex("0102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f20",priv_a,sizeof(priv_a))
                 && test_hex("a1b2c3d4e5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8f3e",priv_b,sizeof(priv_b))
                 && test_hex("000ad8811b8280e56a2c9b37b7170a3de04039df9151482097e3cc0669ecb7a0623f29508cc68b124c3d15a4e2a26e3e71dc391fb2c62d558071878e6814f9a3",expected_pub,sizeof(expected_pub))
                 && test_hex("d81e87eff3b56498cca429007dacbd4742ddceb3fe4becb356d473f66c163e68bf4f69b82e49e0318c956ff7e9bfa0c26804512585a9e46d3afbc542915660b2",pub_b,sizeof(pub_b))
                 && test_hex("f1e2d3c4b5a69788",ukm,sizeof(ukm))
                 && test_hex("a6c258c34725b8ed27d025b339243576526abbc6b77889d14a7a5f7ca50f42f6",expected_vko,sizeof(expected_vko))
                 && test_hex("83902de43d0d937378f78930ab5119cfa7156704f1bef873506c32ba023ab9c0",expected_ecdh,sizeof(expected_ecdh));
    hcrypto_constant_time_test_state_t before,after;
    hcrypto_constant_time_test_reset_counts();
    hcrypto_constant_time_test_get_state(&before);
    bool pub_ok=data_ok && hgost_public_key_from_private(curve,priv_a,pub) && (memcmp(pub,expected_pub,sizeof(expected_pub))==0);
    hcrypto_constant_time_test_get_state(&after);
    bool counter_ok=((test_scalar_delta(&before,&after)>0)==enabled);
    bool vko_ok=data_ok && hgost_vko_gost3410_2012_256(curve,priv_a,pub_b,ukm,sizeof(ukm),out256)
                && (memcmp(out256,expected_vko,sizeof(out256))==0);
    bool ecdh_ok=data_ok && hgost_ecdh(curve,priv_a,pub_b,ecdh)
                 && (memcmp(ecdh,expected_ecdh,sizeof(expected_ecdh))==0);
    bool ok=data_ok && pub_ok && counter_ok && vko_ok && ecdh_ok;
    printf("hcrypto constant-time gost ecc: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool test_ecdsa_bin(bool enabled)
{
    const hecdsa_bin_curve_t *curve=&hecdsa_bin_curve_sect113r1;
    uint8_t private_key[HECDSA_BIN_MAX_PRIVATE_KEY_SIZE];
    uint8_t public_key[HECDSA_BIN_MAX_PUBLIC_KEY_SIZE];
    memset(private_key,0,sizeof(private_key));
    size_t bytes=hecdsa_bin_private_key_size(curve);
    if((bytes==0)||(bytes>sizeof(private_key)))
    {
        return false;
    }
    private_key[bytes-1]=1;
    hcrypto_constant_time_test_state_t before,after;
    hcrypto_constant_time_test_reset_counts();
    hcrypto_constant_time_test_get_state(&before);
    bool derive_ok=hecdsa_bin_public_key_from_private(curve,public_key,private_key);
    hcrypto_constant_time_test_get_state(&after);
    bool counter_ok=((test_scalar_delta(&before,&after)>0)==enabled);
    bool ok=derive_ok && counter_ok && (public_key[0]==0x02 || public_key[0]==0x03);
    printf("hcrypto constant-time ecdsa binary: %s\r\n",ok?"ok":"failed");
    return ok;
}

int hcrypto_constant_time_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    hcrypto_constant_time_test_state_t state;
    hcrypto_constant_time_test_get_state(&state);
    bool hcrypto_enabled=(state.enabled_flags&HCRYPTO_CONSTANT_TIME_TEST_FLAG_HCRYPTO)!=0;
    bool ecdsa_enabled=(state.enabled_flags&HCRYPTO_CONSTANT_TIME_TEST_FLAG_HECDSA)!=0;
    bool ecdsa_bin_enabled=(state.enabled_flags&HCRYPTO_CONSTANT_TIME_TEST_FLAG_HECDSA_BIN)!=0;
    bool sm2_enabled=(state.enabled_flags&HCRYPTO_CONSTANT_TIME_TEST_FLAG_HSM2)!=0;
    bool eddsa_enabled=(state.enabled_flags&HCRYPTO_CONSTANT_TIME_TEST_FLAG_HEDDSA)!=0;
    bool gost_enabled=(state.enabled_flags&HCRYPTO_CONSTANT_TIME_TEST_FLAG_HGOST)!=0;

    printf("hcrypto constant-time flags: hcrypto=%d ecdsa=%d ecdsa_bin=%d sm2=%d eddsa=%d gost=%d\r\n",
           hcrypto_enabled?1:0,ecdsa_enabled?1:0,ecdsa_bin_enabled?1:0,sm2_enabled?1:0,eddsa_enabled?1:0,gost_enabled?1:0);

    ok=test_ecdsa_prime(ecdsa_enabled,"p256") && ok;
    ok=test_sm2(sm2_enabled) && ok;
    ok=test_ed448(eddsa_enabled) && ok;
    ok=test_x448(hcrypto_enabled) && ok;
    ok=test_gost(gost_enabled) && ok;
    ok=test_ecdsa_bin(ecdsa_bin_enabled) && ok;

    /* 简短性能计时(仅报告,不作为断言) */
    {
        hecdsa256_private_key_t private_key;
        hecdsa256_public_key_t public_key;
        memset(private_key,0,sizeof(private_key));
        private_key[sizeof(private_key)-1]=7;
        auto start=std::chrono::steady_clock::now();
        for(int i=0;i<8;i++)
        {
            (void)hecdsa256_public_key_from_private(&hecdsa256_curve_secp256r1,public_key,private_key);
        }
        auto end=std::chrono::steady_clock::now();
        long long microseconds=std::chrono::duration_cast<std::chrono::microseconds>(end-start).count();
        printf("hcrypto constant-time p256 derive x8: %lld us\r\n",microseconds);
    }

    printf("hcrypto constant-time: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcrypto_constant_time_test(argc,argv);
}
