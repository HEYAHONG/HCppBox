/*
 * hbox 单元测试
 * HPKE套件/模式/名称/长度工具接口测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hhpke_util_test_suite_table(void)
{
    static const uint16_t kems[]={HHPKE_KEM_P256,HHPKE_KEM_P384,HHPKE_KEM_P521,HHPKE_KEM_X25519,HHPKE_KEM_X448};
    static const uint16_t kdfs[]={HHPKE_KDF_SHA256,HHPKE_KDF_SHA384,HHPKE_KDF_SHA512};
    static const uint16_t aeads[]={HHPKE_AEAD_AES128_GCM,HHPKE_AEAD_AES256_GCM,HHPKE_AEAD_CHACHA20_POLY1305,HHPKE_AEAD_EXPORT_ONLY};
    static const char *const kem_names[]={"P-256","P-384","P-521","X25519","X448"};
    static const char *const kdf_names[]={"hkdf-sha256","hkdf-sha384","hkdf-sha512"};
    static const char *const aead_names[]={"aes-128-gcm","aes-256-gcm","chacha20-poly1305","exporter"};
    bool ok=true;
    for(size_t k=0;k<sizeof(kems)/sizeof(kems[0]);k++)
    {
        const char *name=hhpke_kem_name(kems[k]);
        uint16_t parsed=0;
        if((name==NULL)||(strcmp(name,kem_names[k])!=0)
            ||!hhpke_kem_from_name(kem_names[k],&parsed)||(parsed!=kems[k]))
        {
            printf("hcrypto hhpke util kem name %u failed\r\n",(unsigned)kems[k]);
            ok=false;
        }
    }
    for(size_t k=0;k<sizeof(kdfs)/sizeof(kdfs[0]);k++)
    {
        const char *name=hhpke_kdf_name(kdfs[k]);
        uint16_t parsed=0;
        if((name==NULL)||(strcmp(name,kdf_names[k])!=0)
            ||!hhpke_kdf_from_name(kdf_names[k],&parsed)||(parsed!=kdfs[k]))
        {
            printf("hcrypto hhpke util kdf name %u failed\r\n",(unsigned)kdfs[k]);
            ok=false;
        }
    }
    for(size_t k=0;k<sizeof(aeads)/sizeof(aeads[0]);k++)
    {
        const char *name=hhpke_aead_name(aeads[k]);
        uint16_t parsed=0;
        if((name==NULL)||(strcmp(name,aead_names[k])!=0)
            ||!hhpke_aead_from_name(aead_names[k],&parsed)||(parsed!=aeads[k]))
        {
            printf("hcrypto hhpke util aead name %u failed\r\n",(unsigned)aeads[k]);
            ok=false;
        }
    }
    for(size_t ki=0;ki<sizeof(kems)/sizeof(kems[0]);ki++)
    {
        for(size_t di=0;di<sizeof(kdfs)/sizeof(kdfs[0]);di++)
        {
            for(size_t ai=0;ai<sizeof(aeads)/sizeof(aeads[0]);ai++)
            {
                hhpke_suite_t suite={0,0,0};
                char buffer[HHPKE_SUITE_STRING_MAX_LENGTH];
                char short_buffer[8];
                hhpke_suite_t roundtrip={0,0,0};
                if(!hhpke_suite_from_ids(kems[ki],kdfs[di],aeads[ai],&suite)
                    ||!hhpke_suite_is_valid(&suite)
                    ||!hhpke_suite_to_string(&suite,buffer,sizeof(buffer))
                    ||!hhpke_suite_from_string(buffer,&roundtrip)
                    ||(roundtrip.kem_id!=kems[ki])
                    ||(roundtrip.kdf_id!=kdfs[di])
                    ||(roundtrip.aead_id!=aeads[ai])
                    ||hhpke_suite_to_string(&suite,short_buffer,sizeof(short_buffer)))
                {
                    printf("hcrypto hhpke util suite roundtrip failed %u/%u/%u\r\n",
                           (unsigned)kems[ki],(unsigned)kdfs[di],(unsigned)aeads[ai]);
                    ok=false;
                    continue;
                }
                if((suite.aead_id!=HHPKE_AEAD_EXPORT_ONLY)
                    &&((hhpke_suite_aead_key_size(&suite)!=hhpke_aead_key_length(aeads[ai]))
                       ||(hhpke_suite_aead_nonce_size(&suite)!=12)
                       ||(hhpke_suite_aead_tag_size(&suite)!=16)))
                {
                    printf("hcrypto hhpke util aead size failed\r\n");
                    ok=false;
                }
                if((suite.aead_id==HHPKE_AEAD_EXPORT_ONLY)
                    &&((hhpke_suite_aead_key_size(&suite)!=0)
                       ||(hhpke_suite_aead_nonce_size(&suite)!=0)
                       ||(hhpke_suite_aead_tag_size(&suite)!=0)))
                {
                    printf("hcrypto hhpke util export-only size failed\r\n");
                    ok=false;
                }
                if((hhpke_suite_public_key_size(&suite)!=hhpke_kem_enc_length(kems[ki]))
                    ||(hhpke_suite_encapsulation_size(&suite)!=hhpke_kem_enc_length(kems[ki]))
                    ||(hhpke_suite_private_key_size(&suite)!=hhpke_kem_private_key_length(kems[ki]))
                    ||(hhpke_suite_shared_secret_size(&suite)!=hhpke_kem_shared_secret_length(kems[ki]))
                    ||(hhpke_kem_public_key_length(kems[ki])!=hhpke_kem_enc_length(kems[ki]))
                    ||(hhpke_kdf_output_length(kdfs[di])==0))
                {
                    printf("hcrypto hhpke util kem size failed\r\n");
                    ok=false;
                }
                for(uint8_t mode=0;mode<=HHPKE_MODE_AUTH_PSK;mode++)
                {
                    if(!hhpke_mode_is_supported(&suite,mode))
                    {
                        printf("hcrypto hhpke util mode %u rejected\r\n",(unsigned)mode);
                        ok=false;
                    }
                }
                if(hhpke_mode_is_supported(&suite,(uint8_t)(HHPKE_MODE_AUTH_PSK+1))
                    ||hhpke_mode_is_supported(&suite,255))
                {
                    printf("hcrypto hhpke util invalid mode accepted\r\n");
                    ok=false;
                }
            }
        }
    }
    return ok;
}

static bool hhpke_util_test_parse(void)
{
    hhpke_suite_t suite={0,0,0};
    hhpke_suite_t expected={HHPKE_KEM_X448,HHPKE_KDF_SHA512,HHPKE_AEAD_CHACHA20_POLY1305};
    char buffer[64];
    bool ok=true;
    if(!hhpke_suite_from_string("X448,hkdf-sha512,chacha20-poly1305",&suite)
        ||!hhpke_suite_to_string(&suite,buffer,sizeof(buffer))
        ||(strcmp(buffer,"X448,hkdf-sha512,chacha20-poly1305")!=0)
        ||(suite.kem_id!=expected.kem_id)||(suite.kdf_id!=expected.kdf_id)||(suite.aead_id!=expected.aead_id))
    {
        printf("hcrypto hhpke util canonical parse failed\r\n");
        ok=false;
    }
    if(!hhpke_suite_from_string("x448,HKDF-SHA512,ChaCha20-Poly1305",&suite)
        ||(suite.kem_id!=expected.kem_id)||(suite.kdf_id!=expected.kdf_id)||(suite.aead_id!=expected.aead_id))
    {
        printf("hcrypto hhpke util case-insensitive parse failed\r\n");
        ok=false;
    }
    if(!hhpke_suite_from_string("0x21,0x03,0x0003",&suite)
        ||(suite.kem_id!=expected.kem_id)||(suite.kdf_id!=expected.kdf_id)||(suite.aead_id!=expected.aead_id))
    {
        printf("hcrypto hhpke util numeric parse failed\r\n");
        ok=false;
    }
    if(!hhpke_suite_from_string("33,3,3",&suite)
        ||!hhpke_suite_from_string("P-256,1,65535",&suite)
        ||(suite.aead_id!=HHPKE_AEAD_EXPORT_ONLY))
    {
        printf("hcrypto hhpke util decimal parse failed\r\n");
        ok=false;
    }
    {
        uint16_t id=0;
        if(!hhpke_kem_from_name("0x20",&id)||(id!=HHPKE_KEM_X25519)
            ||!hhpke_kdf_from_name("0x02",&id)||(id!=HHPKE_KDF_SHA384)
            ||!hhpke_aead_from_name("0xffff",&id)||(id!=HHPKE_AEAD_EXPORT_ONLY)
            ||!hhpke_aead_from_name("65535",&id)||(id!=HHPKE_AEAD_EXPORT_ONLY))
        {
            printf("hcrypto hhpke util component numeric failed\r\n");
            ok=false;
        }
    }
    const char *bad_strings[]={
        NULL,
        "",
        ",",
        "X25519,hkdf-sha256,aes-128-gcm,",
        "X25519,hkdf-sha256",
        "X25519,hkdf-sha256,aes-128-gcm,extra",
        "X25519,,aes-128-gcm",
        ",hkdf-sha256,aes-128-gcm",
        "X25519,hkdf-sha256,aes-128-gcm ",
        "X25519,hkdf-sha256,aes-128-gcm\r\n",
        "X25519X,hkdf-sha256,aes-128-gcm",
        "X25519,hkdf-sha256,unknown",
        "P-256,0x10000,aes-128-gcm",
        "P-256,hkdf-sha256,0x10000",
        "P-256,hkdf-sha256,0x",
        "P-256,hkdf-sha256,-1",
        "P-2256,hkdf-sha256,aes-128-gcm",
        "P-256,hkdf-sha256,aes-128-gcm,extra,more",
        "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA",
    };
    for(size_t i=0;i<sizeof(bad_strings)/sizeof(bad_strings[0]);i++)
    {
        hhpke_suite_t parsed={0xAAAA,0xBBBB,0xCCCC};
        if(hhpke_suite_from_string(bad_strings[i],&parsed))
        {
            printf("hcrypto hhpke util bad string %u accepted\r\n",(unsigned)i);
            ok=false;
        }
    }
    {
        uint16_t id=0;
        if(hhpke_kem_from_name(NULL,&id)||hhpke_kem_from_name("",&id)||hhpke_kem_from_name("X25519",NULL)
            ||hhpke_kdf_from_name("sha256",&id)||hhpke_aead_from_name("aes128gcm",&id)
            ||hhpke_kem_name(0x1234)!=NULL||hhpke_kdf_name(0)!=NULL||hhpke_aead_name(0)!=NULL)
        {
            printf("hcrypto hhpke util invalid component accepted\r\n");
            ok=false;
        }
    }
    return ok;
}

static bool hhpke_util_test_invalid_and_context(void)
{
    static const uint8_t info[]="suite-info";
    hhpke_suite_t suite={0x1234,0x1234,0x1234};
    hhpke_suite_t parsed={1,2,3};
    hhpke_suite_t default_suite=HHPKE_SUITE_DEFAULT;
    char buffer[8];
    bool ok=true;
    if(hhpke_suite_is_valid(NULL)||hhpke_suite_is_valid(&suite)
        ||hhpke_suite_from_ids(HHPKE_KEM_X25519,HHPKE_KDF_SHA256,0,&parsed)
        ||hhpke_suite_from_ids(HHPKE_KEM_X25519,0,HHPKE_AEAD_AES128_GCM,&parsed)
        ||hhpke_suite_from_ids(0,HHPKE_KDF_SHA256,HHPKE_AEAD_AES128_GCM,&parsed)
        ||hhpke_suite_from_ids(HHPKE_KEM_X25519,HHPKE_KDF_SHA256,HHPKE_AEAD_AES128_GCM,NULL)
        ||hhpke_suite_to_string(NULL,buffer,sizeof(buffer))
        ||hhpke_suite_to_string(&suite,buffer,sizeof(buffer))
        ||hhpke_suite_to_string(&default_suite,NULL,sizeof(buffer))
        ||hhpke_suite_to_string(&default_suite,buffer,0)
        ||hhpke_suite_from_string("X25519,hkdf-sha256,aes-128-gcm",NULL)
        ||hhpke_mode_is_supported(NULL,HHPKE_MODE_BASE)
        ||hhpke_mode_is_supported(&default_suite,4)
        ||hhpke_suite_public_key_size(NULL)!=0
        ||hhpke_suite_encapsulation_size(NULL)!=0
        ||hhpke_suite_private_key_size(NULL)!=0
        ||hhpke_suite_shared_secret_size(NULL)!=0
        ||hhpke_suite_aead_key_size(NULL)!=0
        ||hhpke_suite_aead_nonce_size(NULL)!=0
        ||hhpke_suite_aead_tag_size(NULL)!=0
        ||hhpke_kem_public_key_length(0xFFFF)!=0
        ||hhpke_kdf_output_length(0)!=0
        ||hhpke_aead_key_length(0)!=0
        ||hhpke_aead_nonce_length(HHPKE_AEAD_EXPORT_ONLY)!=0
        ||hhpke_aead_tag_length(0)!=0)
    {
        printf("hcrypto hhpke util invalid args accepted\r\n");
        ok=false;
    }
    if(!hhpke_suite_is_valid(&default_suite)
        ||(default_suite.kem_id!=HHPKE_KEM_X25519)
        ||(default_suite.kdf_id!=HHPKE_KDF_SHA256)
        ||(default_suite.aead_id!=HHPKE_AEAD_AES128_GCM)
        ||!hhpke_mode_is_supported(&default_suite,HHPKE_MODE_BASE))
    {
        printf("hcrypto hhpke util default suite failed\r\n");
        ok=false;
    }
    {
        uint8_t skR[HHPKE_MAX_KEM_PRIVATE_KEY_LENGTH];
        uint8_t pkR[HHPKE_MAX_KEM_ENC_LENGTH];
        uint8_t skE[HHPKE_MAX_KEM_PRIVATE_KEY_LENGTH];
        uint8_t pkE[HHPKE_MAX_KEM_ENC_LENGTH];
        uint8_t enc[HHPKE_MAX_KEM_ENC_LENGTH];
        static const uint16_t kems[]={HHPKE_KEM_P256,HHPKE_KEM_P384,HHPKE_KEM_P521,HHPKE_KEM_X25519,HHPKE_KEM_X448};
        for(size_t i=0;i<sizeof(kems)/sizeof(kems[0]);i++)
        {
            uint16_t kem=kems[i];
            size_t pklen=hhpke_kem_public_key_length(kem);
            size_t sklen=hhpke_kem_private_key_length(kem);
            hhpke_suite_t selected_suite={0,0,0};
            hhpke_context_ex_t ctx;
            memset(&ctx,0,sizeof(ctx));
            if((pklen==0)||(sklen==0)||(pklen>sizeof(pkR))
                ||!hhpke_kem_keygen(kem,pkR,pklen,skR,sklen)
                ||!hhpke_kem_keygen(kem,pkE,pklen,skE,sklen)
                ||!hhpke_setup_sender_kem_derand_ex(&ctx,enc,sizeof(enc),pkR,pklen,skE,sklen,kem,
                    HHPKE_MODE_BASE,HHPKE_KDF_SHA256,HHPKE_AEAD_AES128_GCM,NULL,0,NULL,0,info,sizeof(info),NULL,0)
                ||!hhpke_get_suite_ex(&ctx,&selected_suite)
                ||(selected_suite.kem_id!=kem)
                ||(selected_suite.kdf_id!=HHPKE_KDF_SHA256)
                ||(selected_suite.aead_id!=HHPKE_AEAD_AES128_GCM))
            {
                printf("hcrypto hhpke util context kem %u failed\r\n",(unsigned)kem);
                ok=false;
            }
            hhpke_cleanup_ex(&ctx);
        }
    }
    {
        static const uint8_t pkR[32]={0x39,0x48,0xcf,0xe0,0xad,0x1d,0xdb,0x69,0x5d,0x78,0x0e,0x59,0x07,0x71,0x95,0xda,0x6c,0x56,0x50,0x6b,0x02,0x73,0x29,0x79,0x4a,0xb0,0x2b,0xca,0x80,0x81,0x5c,0x4d};
        static const uint8_t skE[32]={0x52,0xc4,0xa7,0x58,0xa8,0x02,0xcd,0x8b,0x93,0x6e,0xce,0xea,0x31,0x44,0x32,0x79,0x8d,0x5b,0xaf,0x2d,0x7e,0x92,0x35,0xdc,0x08,0x4a,0xb1,0xb9,0xcf,0xa2,0xf7,0x36};
        uint8_t enc[32];
        hhpke_context_t ctx;
        hhpke_suite_t selected_suite={0,0,0};
        memset(&ctx,0,sizeof(ctx));
        if(!hhpke_setup_sender_derand(&ctx,enc,pkR,skE,HHPKE_MODE_BASE,NULL,0,NULL,0,info,sizeof(info),HHPKE_AEAD_AES256_GCM)
            ||!hhpke_get_suite(&ctx,&selected_suite)
            ||(selected_suite.kem_id!=HHPKE_KEM_X25519)
            ||(selected_suite.kdf_id!=HHPKE_KDF_SHA256)
            ||(selected_suite.aead_id!=HHPKE_AEAD_AES256_GCM)
            ||hhpke_get_suite(&ctx,NULL)
            ||hhpke_get_suite(NULL,&selected_suite)
            ||hhpke_get_suite_ex(NULL,&selected_suite))
        {
            printf("hcrypto hhpke util legacy context suite failed\r\n");
            ok=false;
        }
        hhpke_cleanup(&ctx);
    }
    printf("hcrypto hhpke util: %s\r\n",ok?"ok":"failed");
    return ok;
}

int hhpke_util_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=hhpke_util_test_suite_table()&&ok;
    ok=hhpke_util_test_parse()&&ok;
    ok=hhpke_util_test_invalid_and_context()&&ok;
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hhpke_util_test(argc,argv);
}
