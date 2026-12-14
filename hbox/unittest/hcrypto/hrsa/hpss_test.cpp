/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <chrono>
#include "hbox.h"
#include "../hx509/hx509_pss_modbits_vectors.h"

static bool hpss_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static const char hpss_test_n[]="d123b5b0199acd6ad2d4de71f9094be03f8f91aa35f461f0e876cc2ed2609226d211e70fa14626ec17dc3f95a906e5131b99c54dd290e961f0c965376943b9b78cc6dd17a6036851c5b75c3f71af1759ad02a8538a6dcd357265bc60d43d1ca07a158649c9289efcaf7a62a4e40786e4659c532104234cca7a5e79903e4319745ea7f48a5a9bd022f3be2d2c57509c27587b3c9d77e6825ce8a177165ea8398a395b839a648338e31430da7d28890e152da523837d38682c93f85d8aa54d73ec7f90bd396c66984d3c36dee77695c817d0df9969a2fd7b6a6f2ee79119e66804fba2b6c476e291a3f43f897285ecb7fc422ba681bdac54c8e6c9e03814dfd19b";
static const char hpss_test_d[]="084ee65b5a110bc308201bbc245c09af1d674b2e9b591b80f20332265406311828b53c5c231881d85434543452542b4a8088b1cd5f259197e9f45e387ece8974b0bb7fb1fe4ed9589245affcf73bb0ee4790b8f624a42b084a049fa0ab1dc862d9a6bc407724cd78155283d3b0195a72fd5461fb084a8cb4e87a9352b71e7c46d04c1c6e4e336287f3f3ed19d8c29cb4626ab228bbe6b1f3930eb37fb15fbdfc002d5868880429a35c45fd9ba28ea01d88daa9fb9e7a7f39b99cb42d6487d82b28170f5954f480b6fc0145be56ac5f84f52fde973e021cb2ff57e2e0b945290a8df971920edde61891da22cc55d364c37999ad440e75c1ccf98953951516c78d";
static const char hpss_test_signature[]="a5ffa760fe9ec87bffecfb3a77b194ef585e625c56fa04652f4ba0dc50e64dfb5b68c78e60c72b39f43a4eeeed3e95a9b6e93089ffa14d2f6bc4b816d69c8efe4d0a3917a15d3ece8acc083f06ba6b0e6c9457c19563ef12c437c7f84fa3ea602dc95c5716906524d0d613837aa321dd007b3517fb36cefdd0aa1ef9fcf4f2ddd259e9ae294560f4b76490932d7fe758c129e8621e09d4541e9b65666ced1023b43218df1a0f9bc589883e3634b31d330c40f25e7395a0903ad5b95726c91cdc4259f7c493e9f11f824a22348009300653f8896ab28459880cc75ce542d39d7aa7bdcdf416adb1d04f6fea7cecc41d0b333cc13d54ccbde4cdd92cec2b918d51";


typedef struct
{
    const char *name;
    size_t modbits;
    size_t key_bytes;
    size_t em_len;
    const char *n;
    const char *d;
    const char *p;
    const char *q;
    const char *dp;
    const char *dq;
    const char *qinv;
    const char *ossl_sig;
    const char *ossl_sig20;
    const char *det_sig;
    const char *det_em;
    const char *bad_sig;
} hpss_test_vector_t;

static const hpss_test_vector_t hpss_test_vectors[]=
{
    {
        "2047",hx509_modbits_2047_modbits,hx509_modbits_2047_key_bytes,hx509_modbits_2047_em_len,
        hx509_modbits_2047_n,hx509_modbits_2047_d,hx509_modbits_2047_p,hx509_modbits_2047_q,
        hx509_modbits_2047_dp,hx509_modbits_2047_dq,hx509_modbits_2047_qinv,
        hx509_modbits_2047_ossl_sig,hx509_modbits_2047_ossl_sig20,hx509_modbits_2047_det_sig,
        hx509_modbits_2047_det_em,hx509_modbits_2047_bad_top_sig
    },
    {
        "2046",hx509_modbits_2046_modbits,hx509_modbits_2046_key_bytes,hx509_modbits_2046_em_len,
        hx509_modbits_2046_n,hx509_modbits_2046_d,hx509_modbits_2046_p,hx509_modbits_2046_q,
        hx509_modbits_2046_dp,hx509_modbits_2046_dq,hx509_modbits_2046_qinv,
        hx509_modbits_2046_ossl_sig,hx509_modbits_2046_ossl_sig20,hx509_modbits_2046_det_sig,
        hx509_modbits_2046_det_em,NULL
    },
    {
        "2041",hx509_modbits_2041_modbits,hx509_modbits_2041_key_bytes,hx509_modbits_2041_em_len,
        hx509_modbits_2041_n,hx509_modbits_2041_d,hx509_modbits_2041_p,hx509_modbits_2041_q,
        hx509_modbits_2041_dp,hx509_modbits_2041_dq,hx509_modbits_2041_qinv,
        hx509_modbits_2041_ossl_sig,hx509_modbits_2041_ossl_sig20,hx509_modbits_2041_det_sig,
        hx509_modbits_2041_det_em,hx509_modbits_2041_bad_pad_sig
    }
};

static int hpss_test_nibble(char c)
{
    if((c>='0')&&(c<='9')) return c-'0';
    if((c>='a')&&(c<='f')) return c-'a'+10;
    if((c>='A')&&(c<='F')) return c-'A'+10;
    return -1;
}

static bool hpss_test_hex_load(const char *hex,uint8_t *value,size_t capacity,size_t *value_length)
{
    if((hex==NULL) || (value==NULL) || (value_length==NULL))
    {
        return false;
    }
    size_t hex_length=strlen(hex);
    if((hex_length%2)!=0)
    {
        return false;
    }
    size_t bytes=hex_length/2;
    if(bytes>capacity)
    {
        return false;
    }
    for(size_t i=0; i<bytes; i++)
    {
        int hi=hpss_test_nibble(hex[i*2]);
        int lo=hpss_test_nibble(hex[i*2+1]);
        if((hi<0)||(lo<0))
        {
            return false;
        }
        value[i]=(uint8_t)((hi<<4)|lo);
    }
    *value_length=bytes;
    return true;
}

static bool hpss_test_load_fixed_key(const hpss_test_vector_t *vec,hpss_key_t *key,bool leading_zero_prefix)
{
    if((vec==NULL) || (key==NULL))
    {
        return false;
    }
    memset(key,0,sizeof(*key));
    size_t prefix=leading_zero_prefix?1:0;
    const char *fields[]={vec->n,vec->d,vec->p,vec->q,vec->dp,vec->dq,vec->qinv};
    uint8_t *destinations[]={key->n,key->d,key->p,key->q,key->dp,key->dq,key->qinv};
    size_t *lengths[]={&key->n_length,&key->d_length,&key->p_length,&key->q_length,&key->dp_length,&key->dq_length,&key->qinv_length};
    for(size_t i=0; i<sizeof(fields)/sizeof(fields[0]); i++)
    {
        size_t length=0;
        if(!hpss_test_hex_load(fields[i],&destinations[i][prefix],HPSS_MAX_KEY_BYTES-prefix,&length))
        {
            return false;
        }
        *lengths[i]=length+prefix;
    }
    size_t e_length=0;
    if(!hpss_test_hex_load("010001",&key->e[prefix],HPSS_MAX_KEY_BYTES-prefix,&e_length))
    {
        return false;
    }
    key->e_length=e_length+prefix;
    return true;
}

static void hpss_test_bind_dynamic(const hpss_key_t *fixed,hpss_dynamic_key_t *dynamic)
{
    memset(dynamic,0,sizeof(*dynamic));
    dynamic->n=fixed->n;
    dynamic->n_length=fixed->n_length;
    dynamic->e=fixed->e;
    dynamic->e_length=fixed->e_length;
    dynamic->d=fixed->d;
    dynamic->d_length=fixed->d_length;
    dynamic->p=fixed->p;
    dynamic->p_length=fixed->p_length;
    dynamic->q=fixed->q;
    dynamic->q_length=fixed->q_length;
    dynamic->dp=fixed->dp;
    dynamic->dp_length=fixed->dp_length;
    dynamic->dq=fixed->dq;
    dynamic->dq_length=fixed->dq_length;
    dynamic->qinv=fixed->qinv;
    dynamic->qinv_length=fixed->qinv_length;
}

static bool hpss_test_non_byte_aligned_vectors(void)
{
    bool ok=true;
    static hpss_context_t ctx;
    static const uint8_t message[]={'a','b','c'};
    uint8_t salt[32];
    for(size_t i=0; i<sizeof(salt); i++)
    {
        salt[i]=(uint8_t)i;
    }
    for(size_t index=0; index<sizeof(hpss_test_vectors)/sizeof(hpss_test_vectors[0]); index++)
    {
        const hpss_test_vector_t *vec=&hpss_test_vectors[index];
        hpss_key_t key;
        bool vec_ok=hpss_test_load_fixed_key(vec,&key,false);
        if(!vec_ok)
        {
            printf("hcrypto pss modbits %s: fixed key load failed!\r\n",vec->name);
            ok=false;
            continue;
        }
        vec_ok=vec_ok && (hpss_key_bits(&key)==vec->key_bytes*8);
        std::vector<uint8_t> ossl_sig(vec->key_bytes);
        std::vector<uint8_t> ossl_sig20(vec->key_bytes);
        std::vector<uint8_t> det_sig(vec->key_bytes);
        std::vector<uint8_t> det_em(vec->em_len);
        std::vector<uint8_t> bad_sig(vec->key_bytes);
        size_t ossl_sig_length=0;
        size_t ossl_sig20_length=0;
        size_t det_sig_length=0;
        size_t det_em_length=0;
        size_t bad_sig_length=0;
        vec_ok=vec_ok && hpss_test_hex_load(vec->ossl_sig,ossl_sig.data(),ossl_sig.size(),&ossl_sig_length) && (ossl_sig_length==vec->key_bytes);
        vec_ok=vec_ok && hpss_test_hex_load(vec->ossl_sig20,ossl_sig20.data(),ossl_sig20.size(),&ossl_sig20_length) && (ossl_sig20_length==vec->key_bytes);
        vec_ok=vec_ok && hpss_test_hex_load(vec->det_sig,det_sig.data(),det_sig.size(),&det_sig_length) && (det_sig_length==vec->key_bytes);
        vec_ok=vec_ok && hpss_test_hex_load(vec->det_em,det_em.data(),det_em.size(),&det_em_length) && (det_em_length==vec->em_len);
        if(vec->bad_sig!=NULL)
        {
            vec_ok=vec_ok && hpss_test_hex_load(vec->bad_sig,bad_sig.data(),bad_sig.size(),&bad_sig_length) && (bad_sig_length==vec->key_bytes);
        }

        {
            hpss_key_t leading_key;
            vec_ok=vec_ok && hpss_test_load_fixed_key(vec,&leading_key,true);
            if(vec_ok)
            {
                vec_ok=vec_ok && hpss_verify(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,ossl_sig.data(),ossl_sig_length);
                vec_ok=vec_ok && hpss_verify_with_salt_length_ex(&ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&key,ossl_sig.data(),ossl_sig_length,32);
                vec_ok=vec_ok && !hpss_verify_with_salt_length_ex(&ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&key,ossl_sig.data(),ossl_sig_length,20);
                vec_ok=vec_ok && hpss_verify(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,ossl_sig20.data(),ossl_sig20_length);
                vec_ok=vec_ok && !hpss_verify_with_salt_length_ex(&ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&key,ossl_sig20.data(),ossl_sig20_length,32);
                vec_ok=vec_ok && !hpss_verify_ex(&ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA1,message,sizeof(message),&key,ossl_sig.data(),ossl_sig_length);
                std::vector<uint8_t> tampered=ossl_sig;
                tampered[tampered.size()-1]^=0x01;
                vec_ok=vec_ok && !hpss_verify(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,tampered.data(),tampered.size());

                uint8_t signature[HPSS_MAX_KEY_BYTES];
                size_t signature_length=sizeof(signature);
                vec_ok=vec_ok && hpss_sign_with_salt(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,salt,sizeof(salt),signature,&signature_length);
                vec_ok=vec_ok && (signature_length==vec->key_bytes) && (memcmp(signature,det_sig.data(),det_sig.size())==0);
                vec_ok=vec_ok && hpss_verify_with_salt_length_ex(&ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&key,signature,signature_length,32);
                vec_ok=vec_ok && !hpss_verify_with_salt_length_ex(&ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&key,signature,signature_length,20);
                signature_length=sizeof(signature);
                vec_ok=vec_ok && hpss_sign(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,signature,&signature_length)
                        && hpss_verify(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,signature,signature_length);
                if(vec->bad_sig!=NULL)
                {
                    vec_ok=vec_ok && !hpss_verify(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,bad_sig.data(),bad_sig_length);
                }

                vec_ok=vec_ok && hpss_verify(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&leading_key,ossl_sig.data(),ossl_sig_length);
                signature_length=sizeof(signature);
                vec_ok=vec_ok && hpss_sign_with_salt(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&leading_key,salt,sizeof(salt),signature,&signature_length)
                        && (signature_length==vec->key_bytes) && (memcmp(signature,det_sig.data(),det_sig.size())==0);
            }
        }

        {
            hpss_dynamic_key_t public_key;
            hpss_dynamic_key_t private_key;
            hpss_test_bind_dynamic(&key,&public_key);
            hpss_test_bind_dynamic(&key,&private_key);
            vec_ok=vec_ok && (hpss_dynamic_modulus_bits(&public_key)==vec->modbits);
            vec_ok=vec_ok && (hpss_dynamic_key_bits(&public_key)==vec->key_bytes*8);
            hpss_dynamic_context_t *dyn_ctx=hpss_dynamic_context_create(vec->key_bytes);
            if(dyn_ctx==NULL)
            {
                vec_ok=false;
            }
            else
            {
                vec_ok=vec_ok && hpss_dynamic_verify_with_salt_length_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&public_key,ossl_sig.data(),ossl_sig_length,32);
                vec_ok=vec_ok && hpss_dynamic_verify_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&public_key,ossl_sig.data(),ossl_sig_length);
                vec_ok=vec_ok && !hpss_dynamic_verify_with_salt_length_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&public_key,ossl_sig.data(),ossl_sig_length,20);
                vec_ok=vec_ok && hpss_dynamic_verify_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&public_key,ossl_sig20.data(),ossl_sig20_length);
                vec_ok=vec_ok && !hpss_dynamic_verify_with_salt_length_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&public_key,ossl_sig20.data(),ossl_sig20_length,32);
                vec_ok=vec_ok && !hpss_dynamic_verify_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA1,message,sizeof(message),&public_key,ossl_sig.data(),ossl_sig_length);
                std::vector<uint8_t> tampered=ossl_sig;
                tampered[tampered.size()-1]^=0x01;
                vec_ok=vec_ok && !hpss_dynamic_verify_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&public_key,tampered.data(),tampered.size());
                if(vec->bad_sig!=NULL)
                {
                    vec_ok=vec_ok && !hpss_dynamic_verify_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&public_key,bad_sig.data(),bad_sig_length);
                }

                uint8_t signature[HPSS_MAX_KEY_BYTES];
                size_t signature_length=sizeof(signature);
                vec_ok=vec_ok && hpss_dynamic_sign_with_salt_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&private_key,salt,sizeof(salt),signature,&signature_length)
                        && (signature_length==vec->key_bytes) && (memcmp(signature,det_sig.data(),det_sig.size())==0);
                vec_ok=vec_ok && hpss_dynamic_verify_with_salt_length_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&public_key,signature,signature_length,32);
                vec_ok=vec_ok && !hpss_dynamic_verify_with_salt_length_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&public_key,signature,signature_length,20);
                signature_length=sizeof(signature);
                vec_ok=vec_ok && hpss_dynamic_sign_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&private_key,signature,&signature_length)
                        && hpss_dynamic_verify_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&public_key,signature,signature_length);

                hpss_dynamic_key_t crt_only_key=private_key;
                crt_only_key.d=NULL;
                crt_only_key.d_length=0;
                signature_length=sizeof(signature);
                vec_ok=vec_ok && hpss_dynamic_sign_with_salt_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&crt_only_key,salt,sizeof(salt),signature,&signature_length)
                        && (signature_length==vec->key_bytes) && (memcmp(signature,det_sig.data(),det_sig.size())==0);

                uint8_t mhash[32];
                uint8_t em[HPSS_MAX_KEY_BYTES];
                memset(em,0,sizeof(em));
                vec_ok=vec_ok && (hsha2_sha256(message,sizeof(message),mhash)==0);
                vec_ok=vec_ok && hpss_dynamic_emsa_pss_encode(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,mhash,sizeof(mhash),vec->modbits-1,salt,sizeof(salt),em,vec->em_len);
                vec_ok=vec_ok && (memcmp(em,det_em.data(),det_em.size())==0);
                vec_ok=vec_ok && hpss_dynamic_emsa_pss_verify(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,mhash,sizeof(mhash),vec->modbits-1,em,vec->em_len);
                if(vec->bad_sig!=NULL)
                {
                    vec_ok=vec_ok && !hpss_dynamic_verify_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&public_key,bad_sig.data(),bad_sig_length);
                }

                hpss_key_t leading_key;
                if(vec_ok && hpss_test_load_fixed_key(vec,&leading_key,true))
                {
                    hpss_dynamic_key_t leading_public;
                    hpss_dynamic_key_t leading_private;
                    hpss_test_bind_dynamic(&leading_key,&leading_public);
                    hpss_test_bind_dynamic(&leading_key,&leading_private);
                    vec_ok=vec_ok && (hpss_dynamic_modulus_bits(&leading_public)==vec->modbits);
                    vec_ok=vec_ok && (hpss_dynamic_key_bits(&leading_public)==vec->key_bytes*8);
                    signature_length=sizeof(signature);
                    vec_ok=vec_ok && hpss_dynamic_sign_with_salt_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&leading_private,salt,sizeof(salt),signature,&signature_length)
                            && (signature_length==vec->key_bytes) && (memcmp(signature,det_sig.data(),det_sig.size())==0);
                    vec_ok=vec_ok && hpss_dynamic_verify_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&leading_public,ossl_sig.data(),ossl_sig_length);
                }
                else
                {
                    vec_ok=false;
                }
                hpss_dynamic_context_destroy(dyn_ctx);
            }
        }
        printf("hcrypto pss modbits %s %s\r\n",vec->name,vec_ok?"ok":"failed");
        ok=ok && vec_ok;
    }
    {
        hpss_dynamic_key_t empty_key;
        memset(&empty_key,0,sizeof(empty_key));
        uint8_t zero_n[4]={0,0,0,0};
        bool api_ok=(hpss_dynamic_modulus_bits(NULL)==0)
                    && (hpss_dynamic_modulus_bits(&empty_key)==0);
        empty_key.n=zero_n;
        empty_key.n_length=sizeof(zero_n);
        api_ok=api_ok && (hpss_dynamic_modulus_bits(&empty_key)==0);
        printf("hcrypto pss modbits api %s\r\n",api_ok?"ok":"failed");
        ok=ok && api_ok;
    }
    return ok;
}

static bool hpss_test_field_bounds(void)
{
    bool ok=true;
    static hpss_context_t ctx;
    static const uint8_t message[]={'a','b','c'};
    uint8_t salt[32];
    memset(salt,0x5A,sizeof(salt));
    hpss_key_t key;
    bool load_ok=hpss_test_load_fixed_key(&hpss_test_vectors[0],&key,false);
    if(!load_ok)
    {
        printf("hcrypto pss bounds: key load failed!\r\n");
        return false;
    }
    {
        hpss_key_t bad_e=key;
        bad_e.e_length=HPSS_MAX_KEY_BYTES+1;
        uint8_t signature[HPSS_MAX_KEY_BYTES];
        size_t signature_length=sizeof(signature);
        bool bounds_ok=!hpss_verify(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&bad_e,signature,hpss_test_vectors[0].key_bytes);

        hpss_key_t bad_d=key;
        bad_d.d_length=HPSS_MAX_KEY_BYTES+1;
        signature_length=sizeof(signature);
        bounds_ok=bounds_ok && !hpss_sign_with_salt(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&bad_d,salt,sizeof(salt),signature,&signature_length) && (signature_length==0);

        hpss_key_t bad_p=key;
        bad_p.p_length=HPSS_MAX_KEY_BYTES+1;
        signature_length=sizeof(signature);
        bounds_ok=bounds_ok && !hpss_sign_with_salt(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&bad_p,salt,sizeof(salt),signature,&signature_length) && (signature_length==0);

        hpss_key_t bad_n=key;
        bad_n.n_length=HPSS_MAX_KEY_BYTES+1;
        bounds_ok=bounds_ok && (hpss_key_bits(&bad_n)==0);
        signature_length=sizeof(signature);
        bounds_ok=bounds_ok && !hpss_verify(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&bad_n,signature,sizeof(signature));

        hpss_key_t zero_d=key;
        memset(zero_d.d,0,sizeof(zero_d.d));
        signature_length=sizeof(signature);
        bounds_ok=bounds_ok && !hpss_sign_with_salt(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&zero_d,salt,sizeof(salt),signature,&signature_length) && (signature_length==0);

        signature_length=sizeof(signature);
        bounds_ok=bounds_ok && !hpss_sign_with_salt(&ctx,HPSS_HASH_SHA256,message,sizeof(message),NULL,salt,sizeof(salt),signature,&signature_length) && (signature_length==0);
        printf("hcrypto pss bounds fixed %s\r\n",bounds_ok?"ok":"failed");
        ok=ok && bounds_ok;
    }
    {
        hpss_dynamic_key_t public_key;
        hpss_dynamic_key_t private_key;
        hpss_test_bind_dynamic(&key,&public_key);
        hpss_test_bind_dynamic(&key,&private_key);
        hpss_dynamic_context_t *dyn_ctx=hpss_dynamic_context_create(hpss_test_vectors[0].key_bytes);
        bool bounds_ok=(dyn_ctx!=NULL);
        if(dyn_ctx!=NULL)
        {
            uint8_t signature[HPSS_MAX_KEY_BYTES];
            size_t signature_length=sizeof(signature);
            hpss_dynamic_key_t bad_pub=public_key;
            bad_pub.e=NULL;
            bad_pub.e_length=1;
            bounds_ok=bounds_ok && !hpss_dynamic_verify_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&bad_pub,signature,hpss_test_vectors[0].key_bytes);

            std::vector<uint8_t> oversized(hpss_test_vectors[0].key_bytes+1,0);
            oversized[0]=0x01;
            bad_pub=public_key;
            bad_pub.e=oversized.data();
            bad_pub.e_length=oversized.size();
            bounds_ok=bounds_ok && !hpss_dynamic_verify_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&bad_pub,signature,hpss_test_vectors[0].key_bytes);

            hpss_dynamic_key_t bad_priv=private_key;
            bad_priv.d=NULL;
            bad_priv.d_length=1;
            signature_length=sizeof(signature);
            bounds_ok=bounds_ok && !hpss_dynamic_sign_with_salt_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&bad_priv,salt,sizeof(salt),signature,&signature_length) && (signature_length==0);

            bad_priv=private_key;
            bad_priv.d=oversized.data();
            bad_priv.d_length=oversized.size();
            signature_length=sizeof(signature);
            bounds_ok=bounds_ok && !hpss_dynamic_sign_with_salt_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&bad_priv,salt,sizeof(salt),signature,&signature_length) && (signature_length==0);

            bad_priv=private_key;
            bad_priv.p=NULL;
            bad_priv.p_length=1;
            signature_length=sizeof(signature);
            bounds_ok=bounds_ok && !hpss_dynamic_sign_with_salt_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&bad_priv,salt,sizeof(salt),signature,&signature_length) && (signature_length==0);

            bad_priv=private_key;
            std::vector<uint8_t> wrong_p(key.p,key.p+key.p_length);
            /* 篡改CRT字段,使p*q!=n,签名必须拒绝。 */
            wrong_p[wrong_p.size()-1]^=0x01;
            bad_priv.p=wrong_p.data();
            bad_priv.p_length=wrong_p.size();
            signature_length=sizeof(signature);
            bounds_ok=bounds_ok && !hpss_dynamic_sign_with_salt_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&bad_priv,salt,sizeof(salt),signature,&signature_length) && (signature_length==0);

            signature_length=sizeof(signature);
            bounds_ok=bounds_ok && !hpss_dynamic_sign_with_salt_ex(dyn_ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),NULL,salt,sizeof(salt),signature,&signature_length) && (signature_length==0);
            hpss_dynamic_context_destroy(dyn_ctx);
        }
        printf("hcrypto pss bounds dynamic %s\r\n",bounds_ok?"ok":"failed");
        ok=ok && bounds_ok;
    }
    return ok;
}


static bool hpss_test_policy_bounds(void)
{
    bool ok=true;
    ok=ok && (hpss_rsa_min_modulus_bits()==512) && (hpss_rsa_max_modulus_bits()==16384) && (hpss_rsa_max_exponent_bits()==256);
    std::vector<uint8_t> mod512(64,0);
    mod512[0]=0x80;
    std::vector<uint8_t> mod511(64,0);
    mod511[0]=0x40;
    std::vector<uint8_t> mod16384(2048,0);
    mod16384[0]=0x80;
    std::vector<uint8_t> mod16385(2049,0);
    mod16385[0]=0x01;
    mod16385[2048]=0x01;
    std::vector<uint8_t> mod32768(4096,0);
    mod32768[0]=0x80;
    mod32768[4095]=0x01;
    std::vector<uint8_t> mod_zero(128,0);
    size_t normalized_length=0;
    size_t modulus_bits=0;
    ok=ok && hpss_rsa_modulus_policy_check(mod512.data(),mod512.size(),&normalized_length,&modulus_bits)
       && (normalized_length==64) && (modulus_bits==512);
    ok=ok && hpss_rsa_modulus_policy_check(mod16384.data(),mod16384.size(),&normalized_length,&modulus_bits)
       && (normalized_length==2048) && (modulus_bits==16384);
    ok=ok && !hpss_rsa_modulus_policy_check(mod511.data(),mod511.size(),NULL,NULL);
    ok=ok && !hpss_rsa_modulus_policy_check(mod16385.data(),mod16385.size(),NULL,NULL);
    ok=ok && !hpss_rsa_modulus_policy_check(mod32768.data(),mod32768.size(),NULL,NULL);
    ok=ok && !hpss_rsa_modulus_policy_check(mod_zero.data(),mod_zero.size(),NULL,NULL);
    ok=ok && !hpss_rsa_modulus_policy_check(NULL,0,NULL,NULL);
    std::vector<uint8_t> e65537={0x01,0x00,0x01};
    std::vector<uint8_t> e3={0x03};
    std::vector<uint8_t> e2={0x02};
    std::vector<uint8_t> e1={0x01};
    std::vector<uint8_t> e0={0x00};
    std::vector<uint8_t> e_even={0x01,0x00,0x00};
    std::vector<uint8_t> e256(32,0);
    e256[0]=0x80; e256[31]=0x01;
    std::vector<uint8_t> e257(33,0);
    e257[0]=0x01; e257[32]=0x01;
    std::vector<uint8_t> e2048(256,0);
    e2048[0]=0x80; e2048[255]=0x01;
    std::vector<uint8_t> e4096(512,0);
    e4096[0]=0x80; e4096[511]=0x01;
    ok=ok && hpss_rsa_public_exponent_policy_check(e65537.data(),e65537.size(),128);
    ok=ok && hpss_rsa_public_exponent_policy_check(e3.data(),e3.size(),128);
    ok=ok && hpss_rsa_public_exponent_policy_check(e256.data(),e256.size(),128);
    ok=ok && !hpss_rsa_public_exponent_policy_check(e257.data(),e257.size(),128);
    ok=ok && !hpss_rsa_public_exponent_policy_check(e2048.data(),e2048.size(),128);
    ok=ok && !hpss_rsa_public_exponent_policy_check(e4096.data(),e4096.size(),128);
    ok=ok && !hpss_rsa_public_exponent_policy_check(e_even.data(),e_even.size(),128);
    ok=ok && !hpss_rsa_public_exponent_policy_check(e2.data(),e2.size(),128);
    ok=ok && !hpss_rsa_public_exponent_policy_check(e1.data(),e1.size(),128);
    ok=ok && !hpss_rsa_public_exponent_policy_check(e0.data(),e0.size(),128);
    ok=ok && !hpss_rsa_public_exponent_policy_check(NULL,0,128);
    ok=ok && (hpss_dynamic_context_create(2049)==NULL);
    ok=ok && (hpss_dynamic_context_create(4096)==NULL);
    ok=ok && (hpss_dynamic_context_create(63)==NULL);

    hpss_key_t key;
    bool load_ok=hpss_test_load_fixed_key(&hpss_test_vectors[0],&key,false);
    ok=ok && load_ok;
    if(!load_ok) return false;
    uint8_t signature[HPSS_MAX_KEY_BYTES];
    auto start=std::chrono::steady_clock::now();
    hpss_context_t *timing_ctx=hpss_context_create();
    ok=ok && (timing_ctx!=NULL);
    if(timing_ctx!=NULL)
    {
        hpss_key_t bad=key;
        memcpy(bad.e,e4096.data(),e4096.size()); bad.e_length=e4096.size();
        bool rejected=!hpss_verify(timing_ctx,HPSS_HASH_SHA256,(const uint8_t *)"abc",3,&bad,signature,hpss_test_vectors[0].key_bytes);
        hpss_key_t even=key;
        memcpy(even.e,e_even.data(),e_even.size()); even.e_length=e_even.size();
        size_t signature_length=sizeof(signature);
        rejected=rejected && !hpss_sign_with_salt(timing_ctx,HPSS_HASH_SHA256,(const uint8_t *)"abc",3,&even,e65537.data(),3,signature,&signature_length) && (signature_length==0);
        auto end=std::chrono::steady_clock::now();
        double elapsed_ms=std::chrono::duration<double,std::milli>(end-start).count();
        ok=ok && rejected && (elapsed_ms<200.0);
        hpss_context_destroy(timing_ctx);
    }

    {
        hpss_context_t *ctx=hpss_context_create();
        ok=ok && (ctx!=NULL);
        if(ctx!=NULL)
        {
            hpss_key_t fixed;
            memset(&fixed,0,sizeof(fixed));
            memcpy(fixed.n,key.n,key.n_length); fixed.n_length=key.n_length;
            memcpy(fixed.d,key.d,key.d_length); fixed.d_length=key.d_length;
            memcpy(fixed.p,key.p,key.p_length); fixed.p_length=key.p_length;
            memcpy(fixed.q,key.q,key.q_length); fixed.q_length=key.q_length;
            memcpy(fixed.dp,key.dp,key.dp_length); fixed.dp_length=key.dp_length;
            memcpy(fixed.dq,key.dq,key.dq_length); fixed.dq_length=key.dq_length;
            memcpy(fixed.qinv,key.qinv,key.qinv_length); fixed.qinv_length=key.qinv_length;
            std::vector<uint8_t> sig(key.n_length,0);
            auto t0=std::chrono::steady_clock::now();
            int variant=0;
            for(; variant<6; variant++)
            {
                hpss_key_t test=key;
                switch(variant)
                {
                case 0:
                    memcpy(test.e,e4096.data(),e4096.size()); test.e_length=e4096.size();
                    break;
                case 1:
                    memcpy(test.e,e2048.data(),e2048.size()); test.e_length=e2048.size();
                    break;
                case 2:
                    memcpy(test.e,e_even.data(),e_even.size()); test.e_length=e_even.size();
                    break;
                case 3:
                    memcpy(test.e,e1.data(),e1.size()); test.e_length=e1.size();
                    break;
                case 4:
                    memcpy(test.e,e0.data(),e0.size()); test.e_length=e0.size();
                    break;
                default:
                    memcpy(test.e,e256.data(),e256.size()); test.e_length=e256.size();
                    break;
                }
                if(variant==5)
                {
                    /* 256位奇数指数满足策略,验签因签名不匹配失败但应进入模幂。 */
                    bool result=hpss_verify(ctx,HPSS_HASH_SHA256,(const uint8_t *)"abc",3,&test,sig.data(),sig.size());
                    ok=ok && !result;
                }
                else
                {
                    ok=ok && !hpss_verify(ctx,HPSS_HASH_SHA256,(const uint8_t *)"abc",3,&test,sig.data(),sig.size());
                    size_t slen=sizeof(signature);
                    ok=ok && !hpss_sign_with_salt(ctx,HPSS_HASH_SHA256,(const uint8_t *)"abc",3,&test,e65537.data(),3,signature,&slen)
                       && (slen==0);
                }
            }
            auto t1=std::chrono::steady_clock::now();
            double ms=std::chrono::duration<double,std::milli>(t1-t0).count();
            ok=ok && (ms<200.0);
            hpss_context_destroy(ctx);
        }
    }
    {
        hpss_dynamic_context_t *ctx=hpss_dynamic_context_create(hpss_test_vectors[0].key_bytes);
        ok=ok && (ctx!=NULL);
        if(ctx!=NULL)
        {
            hpss_dynamic_key_t pub;
            hpss_dynamic_key_t priv;
            hpss_test_bind_dynamic(&key,&pub);
            hpss_test_bind_dynamic(&key,&priv);
            std::vector<uint8_t> sig(hpss_test_vectors[0].key_bytes,0);
            pub.e=e4096.data(); pub.e_length=e4096.size();
            size_t slen=sizeof(signature);
            priv.e=e4096.data(); priv.e_length=e4096.size();
            auto t0=std::chrono::steady_clock::now();
            bool rejected=!hpss_dynamic_verify_ex(ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,(const uint8_t *)"abc",3,&pub,sig.data(),sig.size());
            rejected=rejected && !hpss_dynamic_sign_with_salt_ex(ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,(const uint8_t *)"abc",3,&priv,e65537.data(),3,signature,&slen) && (slen==0);
            auto t1=std::chrono::steady_clock::now();
            double ms=std::chrono::duration<double,std::milli>(t1-t0).count();
            ok=ok && rejected && (ms<200.0);
            hpss_dynamic_context_destroy(ctx);
        }
    }
    printf("hcrypto pss policy bounds %s\r\n",ok?"ok":"failed");
    return ok;
}

int hpss_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    static const uint8_t message[]= {'a','b','c'};
    static hpss_context_t ctx;
    hpss_key_t key;
    memset(&key,0,sizeof(key));
    size_t n_length=strlen(hpss_test_n)/2;
    size_t d_length=strlen(hpss_test_d)/2;
    if(!hpss_test_hex(hpss_test_n,key.n,n_length)
            || !hpss_test_hex("010001",key.e,3)
            || !hpss_test_hex(hpss_test_d,key.d,d_length))
    {
        printf("hcrypto pss: key load failed!\r\n");
        return 1;
    }
    key.n_length=n_length;
    key.e_length=3;
    key.d_length=d_length;

    {
        printf("hcrypto pss: verify openssl signature start!\r\n");
        uint8_t signature[256];
        if(!hpss_test_hex(hpss_test_signature,signature,sizeof(signature)))
        {
            printf("hcrypto pss: signature load failed!\r\n");
            ok=false;
        }
        else if(!hpss_verify(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,signature,sizeof(signature)))
        {
            printf("hcrypto pss: verify openssl signature failed!\r\n");
            ok=false;
        }
        else if(hpss_verify(&ctx,HPSS_HASH_SHA256,(const uint8_t *)"abd",3,&key,signature,sizeof(signature)))
        {
            printf("hcrypto pss: verify changed message should fail!\r\n");
            ok=false;
        }
        else
        {
            printf("hcrypto pss: verify openssl signature ok!\r\n");
        }
    }
    {
        printf("hcrypto pss: sign/verify start!\r\n");
        uint8_t salt[32];
        uint8_t signature[256];
        size_t signature_length=sizeof(signature);
        for(size_t i=0; i<sizeof(salt); i++)
        {
            salt[i]=(uint8_t)i;
        }
        if(!hpss_sign_with_salt(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,salt,sizeof(salt),signature,&signature_length))
        {
            printf("hcrypto pss: sign failed!\r\n");
            ok=false;
        }
        else if(!hpss_verify(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,signature,signature_length))
        {
            printf("hcrypto pss: verify own signature failed!\r\n");
            ok=false;
        }
        else if(hpss_verify(&ctx,HPSS_HASH_SHA256,(const uint8_t *)"abd",3,&key,signature,signature_length))
        {
            printf("hcrypto pss: verify own signature changed message should fail!\r\n");
            ok=false;
        }
        else if(!hpss_sign(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,signature,&signature_length)
                || !hpss_verify(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,signature,signature_length))
        {
            printf("hcrypto pss: random salt sign/verify failed!\r\n");
            ok=false;
        }
        else
        {
            printf("hcrypto pss: sign/verify ok!\r\n");
        }
    }
    {
        printf("hcrypto pss: small capacity start!\r\n");
        uint8_t salt[32];
        uint8_t signature[256];
        size_t signature_length=sizeof(signature)-1;
        memset(salt,0x5A,sizeof(salt));
        bool capacity_ok=!hpss_sign_with_salt(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,salt,sizeof(salt),signature,&signature_length);
        capacity_ok=capacity_ok && (signature_length==0);
        signature_length=sizeof(signature)-1;
        capacity_ok=capacity_ok && !hpss_sign(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,signature,&signature_length);
        capacity_ok=capacity_ok && (signature_length==0);
        signature_length=sizeof(signature);
        capacity_ok=capacity_ok && hpss_sign_with_salt(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,salt,sizeof(salt),signature,&signature_length);
        printf("hcrypto pss: small capacity %s\r\n",capacity_ok?"ok":"failed");
        ok = capacity_ok && ok;
    }
    {
        printf("hcrypto pss: salt length/large salt start!\r\n");
        uint8_t salt[200];
        uint8_t signature[256];
        size_t signature_length=sizeof(signature);
        for(size_t i=0; i<sizeof(salt); i++)
        {
            salt[i]=(uint8_t)(i+1);
        }
        bool salt_ok=hpss_sign_with_salt(&ctx,HPSS_HASH_SHA256,message,sizeof(message),&key,salt,sizeof(salt),signature,&signature_length);
        salt_ok = salt_ok && hpss_verify_with_salt_length_ex(&ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&key,signature,signature_length,sizeof(salt));
        salt_ok = salt_ok && (!hpss_verify_with_salt_length_ex(&ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&key,signature,signature_length,32));
        salt_ok = salt_ok && (!hpss_verify_with_salt_length_ex(&ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,(const uint8_t *)"abd",3,&key,signature,signature_length,sizeof(salt)));
        printf("hcrypto pss: salt length/large salt %s\r\n",salt_ok?"ok":"failed");
        ok = salt_ok && ok;
    }
    {
        printf("hcrypto pss: trailer field start!\r\n");
        uint8_t hash[32];
        uint8_t salt[32];
        uint8_t em[256];
        for(size_t i=0; i<sizeof(salt); i++)
        {
            salt[i]=(uint8_t)(0xA0+i);
        }
        bool trailer_ok=(hsha2_sha256(message,sizeof(message),hash)==0);
        trailer_ok = trailer_ok && hpss_emsa_pss_encode_ex(&ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,hash,sizeof(hash),2047,salt,sizeof(salt),em,sizeof(em));
        trailer_ok = trailer_ok && hpss_emsa_pss_verify_ex(&ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,hash,sizeof(hash),2047,em,sizeof(em));
        em[sizeof(em)-1]=0xBD;
        trailer_ok = trailer_ok && (!hpss_emsa_pss_verify_ex(&ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,hash,sizeof(hash),2047,em,sizeof(em)));
        printf("hcrypto pss: trailer field %s\r\n",trailer_ok?"ok":"failed");
        ok = trailer_ok && ok;
    }
    ok = hpss_test_non_byte_aligned_vectors() && ok;
    ok = hpss_test_field_bounds() && ok;
    ok = hpss_test_policy_bounds() && ok;
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpss_test(argc,argv);
}
