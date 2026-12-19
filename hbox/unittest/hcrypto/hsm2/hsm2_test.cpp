/*
 * hsm2 单元测试
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool hsm2_test_hex(const char *hex,uint8_t *value,size_t value_length)
{
    size_t hex_length=strlen(hex);
    if(hex_length != value_length*2)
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

static bool hsm2_test_is_zero(const uint8_t *value,size_t value_length)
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

static const char hsm2_test_n_hex[]="FFFFFFFEFFFFFFFFFFFFFFFFFFFFFFFF7203DF6B21C6052B53BBF40939D54123";

static bool hsm2_test_sub_mod_n(huint256_t *dst,const huint256_t *left,const huint256_t *right,const huint256_t *modulus)
{
    if(huint256_compare(left,right)>=0)
    {
        huint256_sub(dst,left,right);
        return true;
    }
    huint256_t difference;
    huint256_sub(&difference,modulus,right);
    huint256_add(dst,&difference,left);
    return true;
}

static bool hsm2_test_sign_boundary(const char *label,const hsm2_private_key_t private_key,const hsm2_public_key_t public_key,const char *random_hex,const char *r_hex,bool expected_success)
{
    hsm2_private_key_t random={0};
    hsm2_digest_t digest={0};
    hsm2_signature_t signature={0};
    hsm2_public_key_t random_public_key={0};
    uint8_t r_bytes[HSM2_BYTES]={0};
    if(!hsm2_test_hex(random_hex,random,sizeof(random))
            || !hsm2_test_hex(r_hex,r_bytes,sizeof(r_bytes)))
    {
        printf("hcrypto sm2 sign boundary %s: bad vector\r\n",label);
        return false;
    }
    if(!hsm2_public_key_from_private(&hsm2_curve_sm2,random_public_key,random))
    {
        printf("hcrypto sm2 sign boundary %s: random public key failed\r\n",label);
        return false;
    }
    huint256_t modulus;
    huint256_t x1;
    huint256_t r;
    huint256_t e;
    {
        uint8_t modulus_bytes[HSM2_BYTES]={0};
        if(!hsm2_test_hex(hsm2_test_n_hex,modulus_bytes,sizeof(modulus_bytes)))
        {
            return false;
        }
        huint256_load_be(&modulus,modulus_bytes,sizeof(modulus_bytes));
    }
    huint256_load_be(&r,r_bytes,sizeof(r_bytes));
    huint256_load_be(&x1,random_public_key+1,HSM2_BYTES);
    if(huint256_compare(&x1,&modulus)>=0)
    {
        huint256_sub(&x1,&x1,&modulus);
    }
    hsm2_test_sub_mod_n(&e,&r,&x1,&modulus);
    huint256_store_be(&e,digest,sizeof(digest));

    memset(signature,0xAA,sizeof(signature));
    bool sign_ok=hsm2_sign_digest(&hsm2_curve_sm2,private_key,digest,random,signature)!=0;
    bool result=false;
    if(expected_success)
    {
        bool verify_ok=sign_ok && (hsm2_verify_hash(&hsm2_curve_sm2,public_key,digest,signature)!=0);
        result=sign_ok && verify_ok;
    }
    else
    {
        result=(!sign_ok) && hsm2_test_is_zero(signature,sizeof(signature));
    }
    printf("hcrypto sm2 sign boundary %s: %s\r\n",label,result?"ok":"failed");
    return result;
}

int hsm2_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    hsm2_private_key_t private_key;
    hsm2_public_key_t public_key;
    hsm2_public_key_t public_key_expected;
    ok=(ok && hsm2_test_hex("D09156733017BDAD809FD9BBD8C693F60230593169B6F94AAF1C8EE138CC99B5",private_key,sizeof(private_key)));
    ok=(ok && hsm2_test_hex("04393A2AD9E27E43ACAAAB85A19D3B85591E14406157175ADDD37BF77FF0CAF9ED37FCF3A8B4F55C038523261FCA6636AFE6A7AFA2A1482A606F5CB3A18B2E2A1E",public_key_expected,sizeof(public_key_expected)));
    ok=(ok && hsm2_public_key_from_private(&hsm2_curve_sm2,public_key,private_key));
    {
        bool same=(memcmp(public_key,public_key_expected,sizeof(public_key))==0);
        printf("hcrypto sm2 public key from private test: %s\r\n",same?"ok":"failed");
        ok=(ok && same);
    }

    {
        hsm2_digest_t digest;
        hsm2_private_key_t random;
        hsm2_signature_t signature;
        hsm2_signature_t signature_expected;
        memset(digest,0,sizeof(digest));
        memset(random,0x11,sizeof(random));
        memset(signature,0,sizeof(signature));
        bool expected_ok=hsm2_test_hex("852611F744AF045689DCFBF4C0437730D2D2DE332AB7F0FC02769C5FAB8A894305CB8D655B6200D0F35F9DA556EFFF9559A4AF8767ED8B5033B058B0BB1B8CB6",signature_expected,sizeof(signature_expected));
        bool sign_ok=hsm2_sign_digest(&hsm2_curve_sm2,private_key,digest,random,signature);
        bool same=expected_ok && sign_ok && (memcmp(signature,signature_expected,sizeof(signature))==0);
        bool verify_ok=hsm2_verify_hash(&hsm2_curve_sm2,public_key,digest,signature);
        printf("hcrypto sm2 sign digest test: %s,verify: %s\r\n",same?"ok":"failed",verify_ok?"ok":"failed");
        ok=(ok && same && verify_ok);
    }

    {
        hsm2_digest_t digest;
        hsm2_signature_t signature;
        bool digest_ok=hsm2_test_hex("D7AD397F6FFA5D4F7F11E7217F241607DC30618C236D2C09C1B9EA8FDADEE2E8",digest,sizeof(digest));
        bool signature_ok=hsm2_test_hex("AB1DB64DE7C40EDBDE6651C9B8EBDB804673DB836E5D5C7FE15DCF9ED2725037EBA714451FF69B0BB930B379E192E7CD5FA6E3C41C7FBD8303B799AB54A54621",signature,sizeof(signature));
        bool verify_ok=digest_ok && signature_ok && hsm2_verify_hash(&hsm2_curve_sm2,public_key,digest,signature);
        digest[0]^=0x01;
        bool verify_changed=digest_ok && hsm2_verify_hash(&hsm2_curve_sm2,public_key,digest,signature);
        printf("hcrypto sm2 verify digest test: %s,tamper: %s\r\n",verify_ok?"ok":"failed",(!verify_changed)?"ok":"failed");
        ok=(ok && verify_ok && !verify_changed);
    }

    {
        hsm2_digest_t digest;
        hsm2_signature_t signature;
        bool digest_ok=hsm2_test_hex("B1139602C6ECC9E15E2F3F9C635A1AFE737058BC15387479C1EA0D0B3D90E9E5",digest,sizeof(digest));
        bool signature_ok=hsm2_test_hex("E6E0414EBD3A656C35602AF14AB20287DBF30D57AF75C49A188ED4B42391F2242F54F277C606F4605E1CE9514947FFDDF94C67A539804A4ED17F852288BDBE2E",signature,sizeof(signature));
        bool verify_ok=digest_ok && signature_ok && hsm2_verify_hash(&hsm2_curve_sm2,public_key,digest,signature);
        printf("hcrypto sm2 verify digest test 2: %s\r\n",verify_ok?"ok":"failed");
        ok=(ok && verify_ok);
    }

    {
        const uint8_t message[]="message digest";
        hsm2_signature_t signature;
        bool sign_ok=hsm2_sign(&hsm2_curve_sm2,private_key,NULL,0,message,sizeof(message)-1,signature);
        bool verify_ok=sign_ok && hsm2_verify(&hsm2_curve_sm2,public_key,NULL,0,message,sizeof(message)-1,signature);
        bool verify_changed=sign_ok && hsm2_verify(&hsm2_curve_sm2,public_key,(const uint8_t *)"ALICE123@YAHOO.COM",18,message,sizeof(message)-1,signature);
        printf("hcrypto sm2 message sign/verify test: %s,wrong id: %s\r\n",verify_ok?"ok":"failed",(!verify_changed)?"ok":"failed");
        ok=(ok && verify_ok && !verify_changed);
    }

    {
        hsm2_public_key_t generated_public_key;
        hsm2_private_key_t generated_private_key;
        hsm2_signature_t signature;
        const uint8_t message[]="SM2 keygen test";
        bool keygen_ok=hsm2_keygen(&hsm2_curve_sm2,generated_public_key,generated_private_key);
        bool sign_ok=keygen_ok && hsm2_sign(&hsm2_curve_sm2,generated_private_key,NULL,0,message,sizeof(message)-1,signature);
        bool verify_ok=sign_ok && hsm2_verify(&hsm2_curve_sm2,generated_public_key,NULL,0,message,sizeof(message)-1,signature);
        printf("hcrypto sm2 keygen/sign/verify test: %s\r\n",verify_ok?"ok":"failed");
        ok=(ok && verify_ok);
    }

    {
        const uint8_t message[]="SM2 point validation test";
        hsm2_signature_t signature;
        bool sign_ok=hsm2_sign(&hsm2_curve_sm2,private_key,NULL,0,message,sizeof(message)-1,signature);
        bool verify_ok=sign_ok && hsm2_verify(&hsm2_curve_sm2,public_key,NULL,0,message,sizeof(message)-1,signature);
        printf("hcrypto sm2 point validation normal: %s\r\n",verify_ok?"ok":"failed");
        ok=(ok && verify_ok);

        hsm2_public_key_t invalid_prefix;
        memcpy(invalid_prefix,public_key,sizeof(invalid_prefix));
        invalid_prefix[0]=0x06;
        bool prefix_reject=(!hsm2_verify(&hsm2_curve_sm2,invalid_prefix,NULL,0,message,sizeof(message)-1,signature));
        printf("hcrypto sm2 point validation invalid prefix: %s\r\n",prefix_reject?"ok":"failed");
        ok=(ok && prefix_reject);

        hsm2_public_key_t invalid_x;
        memcpy(invalid_x,public_key,sizeof(invalid_x));
        static const char sm2_p[]="FFFFFFFEFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF00000000FFFFFFFFFFFFFFFF";
        bool p_ok=hsm2_test_hex(sm2_p,invalid_x+1,HSM2_BYTES);
        bool x_reject=p_ok && (!hsm2_verify(&hsm2_curve_sm2,invalid_x,NULL,0,message,sizeof(message)-1,signature));
        printf("hcrypto sm2 point validation x>=p: %s\r\n",x_reject?"ok":"failed");
        ok=(ok && x_reject);

        hsm2_public_key_t non_residue;
        memset(non_residue,0,sizeof(non_residue));
        non_residue[0]=0x02;
        non_residue[HSM2_BYTES]=0x02;
        bool residue_reject=(!hsm2_verify(&hsm2_curve_sm2,non_residue,NULL,0,message,sizeof(message)-1,signature));
        printf("hcrypto sm2 point validation non-residue: %s\r\n",residue_reject?"ok":"failed");
        ok=(ok && residue_reject);

        hsm2_public_key_t off_curve;
        memcpy(off_curve,public_key,sizeof(off_curve));
        off_curve[HSM2_PUBLIC_KEY_SIZE-1]^=0x01;
        bool curve_reject=(!hsm2_verify(&hsm2_curve_sm2,off_curve,NULL,0,message,sizeof(message)-1,signature));
        printf("hcrypto sm2 point validation off-curve: %s\r\n",curve_reject?"ok":"failed");
        ok=(ok && curve_reject);
    }

    {
        /*
         * 签名失败路径必须清零输出签名。
         */
        hsm2_private_key_t zero_private;
        hsm2_digest_t digest;
        hsm2_private_key_t random;
        hsm2_signature_t signature;
        const uint8_t message[]="SM2 failure cleanup test";
        memset(zero_private,0,sizeof(zero_private));
        memset(digest,0x5A,sizeof(digest));
        memset(random,0x11,sizeof(random));
        memset(signature,0xAA,sizeof(signature));
        bool digest_failed=!hsm2_sign_digest(&hsm2_curve_sm2,zero_private,digest,random,signature);
        bool digest_clean=hsm2_test_is_zero(signature,sizeof(signature));
        memset(signature,0xAA,sizeof(signature));
        bool sign_failed=!hsm2_sign(&hsm2_curve_sm2,zero_private,NULL,0,message,sizeof(message)-1,signature);
        bool sign_clean=hsm2_test_is_zero(signature,sizeof(signature));
        printf("hcrypto sm2 sign failure cleanup: %s\r\n",(digest_failed && digest_clean && sign_failed && sign_clean)?"ok":"failed");
        ok=(ok && digest_failed && digest_clean && sign_failed && sign_clean);
    }

    {
        /*
         * 有效输入配合NULL签名指针必须失败且不得崩溃。
         */
        hsm2_digest_t digest;
        hsm2_private_key_t random;
        const uint8_t message[]="SM2 null signature test";
        memset(digest,0x5A,sizeof(digest));
        memset(random,0x11,sizeof(random));
        bool sign_null_rejected=!hsm2_sign(&hsm2_curve_sm2,private_key,NULL,0,message,sizeof(message)-1,NULL);
        bool hash_null_rejected=!hsm2_sign_hash(&hsm2_curve_sm2,private_key,digest,NULL);
        bool digest_null_rejected=!hsm2_sign_digest(&hsm2_curve_sm2,private_key,digest,random,NULL);
        printf("hcrypto sm2 null signature: %s\r\n",(sign_null_rejected && hash_null_rejected && digest_null_rejected)?"ok":"failed");
        ok=(ok && sign_null_rejected && hash_null_rejected && digest_null_rejected);
    }

    {
        /*
         * r+k==n必须拒绝;r+k>n(含跨2^256)必须成功并按模n计算。
         */
        ok=(hsm2_test_sign_boundary("sum-equals-n",private_key,public_key,
                                    "0000000000000000000000000000000000000000000000000000000000001234",
                                    "FFFFFFFEFFFFFFFFFFFFFFFFFFFFFFFF7203DF6B21C6052B53BBF40939D52EEF",
                                    false) && ok);
        ok=(hsm2_test_sign_boundary("sum-equals-n-minus-one",private_key,public_key,
                                    "0000000000000000000000000000000000000000000000000000000000001234",
                                    "FFFFFFFEFFFFFFFFFFFFFFFFFFFFFFFF7203DF6B21C6052B53BBF40939D52EEE",
                                    true) && ok);
        ok=(hsm2_test_sign_boundary("sum-equals-n-plus-one",private_key,public_key,
                                    "0000000000000000000000000000000000000000000000000000000000001234",
                                    "FFFFFFFEFFFFFFFFFFFFFFFFFFFFFFFF7203DF6B21C6052B53BBF40939D52EF0",
                                    true) && ok);
        ok=(hsm2_test_sign_boundary("sum-carry-2p256",private_key,public_key,
                                    "8000000000000000000000000000000000000000000000000000000000000001",
                                    "8000000000000000000000000000000000000000000000000000000000000000",
                                    true) && ok);
        ok=(hsm2_test_sign_boundary("sum-equals-2p256",private_key,public_key,
                                    "8000000000000000000000000000000000000000000000000000000000000000",
                                    "8000000000000000000000000000000000000000000000000000000000000000",
                                    true) && ok);
    }

    {
        hsm2_digest_t digest;
        hsm2_signature_t signature;
        const uint8_t message[]="SM2 random sign retry test";
        bool digest_ok=hsm2_digest(&hsm2_curve_sm2,public_key,NULL,0,message,sizeof(message)-1,digest);
        bool sign_ok=digest_ok && (hsm2_sign_hash(&hsm2_curve_sm2,private_key,digest,signature)!=0);
        bool verify_ok=sign_ok && (hsm2_verify_hash(&hsm2_curve_sm2,public_key,digest,signature)!=0);
        printf("hcrypto sm2 sign hash test: %s\r\n",(verify_ok)?"ok":"failed");
        ok=(ok && verify_ok);
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hsm2_test(argc,argv);
}
