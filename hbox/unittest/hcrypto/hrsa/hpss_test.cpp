/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hbox.h"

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
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpss_test(argc,argv);
}
