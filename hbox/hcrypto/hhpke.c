#include "hhpke.h"
#include "hx25519.h"
#include "hx448.h"
#include "hhmac.h"
#include "hchacha20.h"
#include "hecdsa.h"
#include "string.h"

#define HHPKE_TAG_LENGTH 16
#define HHPKE_NH_MAX 64
#define HHPKE_NONCE_LENGTH 12
#define HHPKE_EC_MAX_FIELD_LENGTH 66
#define HHPKE_EC_MAX_PUBLIC_KEY_LENGTH 133
#define HHPKE_EC_MAX_COMPRESSED_KEY_LENGTH 67
#define HHPKE_KEM_MAX_CONTEXT_LENGTH (3*HHPKE_EC_MAX_PUBLIC_KEY_LENGTH)
#define HHPKE_DH_MAX_BYTES 56

static const uint8_t hhpke_basepoint[32]={9};
static const uint8_t hhpke_x448_basepoint[HX448_BYTES]={5};

typedef union
{
    hhmac_sha2_sha256_context_t sha256;
    hhmac_sha2_sha384_context_t sha384;
    hhmac_sha2_sha512_context_t sha512;
} hhpke_hmac_context_t;

static void hhpke_secure_zero(void *data,size_t length)
{
    volatile uint8_t *p=(volatile uint8_t *)data;
    for(size_t i=0;i<length;i++) p[i]=0;
}

static bool hhpke_is_zero(const uint8_t *data,size_t length)
{
    uint8_t value=0;
    for(size_t i=0;i<length;i++) value|=(uint8_t)(data[i]);
    return value==0;
}

size_t hhpke_kem_enc_length(uint16_t kem_id)
{
    switch(kem_id)
    {
    case HHPKE_KEM_P256:
        return 65;
    case HHPKE_KEM_P384:
        return 97;
    case HHPKE_KEM_P521:
        return 133;
    case HHPKE_KEM_X25519:
        return 32;
    case HHPKE_KEM_X448:
        return 56;
    default:
        return 0;
    }
}

size_t hhpke_kem_private_key_length(uint16_t kem_id)
{
    switch(kem_id)
    {
    case HHPKE_KEM_P256:
    case HHPKE_KEM_X25519:
        return 32;
    case HHPKE_KEM_P384:
        return 48;
    case HHPKE_KEM_P521:
        return 66;
    case HHPKE_KEM_X448:
        return 56;
    default:
        return 0;
    }
}

size_t hhpke_kem_shared_secret_length(uint16_t kem_id)
{
    switch(kem_id)
    {
    case HHPKE_KEM_P256:
    case HHPKE_KEM_X25519:
        return 32;
    case HHPKE_KEM_P384:
        return 48;
    case HHPKE_KEM_P521:
    case HHPKE_KEM_X448:
        return 64;
    default:
        return 0;
    }
}

static uint16_t hhpke_kem_kdf_id(uint16_t kem_id)
{
    switch(kem_id)
    {
    case HHPKE_KEM_P384:
        return HHPKE_KDF_SHA384;
    case HHPKE_KEM_P521:
    case HHPKE_KEM_X448:
        return HHPKE_KDF_SHA512;
    case HHPKE_KEM_P256:
    case HHPKE_KEM_X25519:
        return HHPKE_KDF_SHA256;
    default:
        return 0;
    }
}

static size_t hhpke_kdf_hash_length(uint16_t kdf_id)
{
    switch(kdf_id)
    {
    case HHPKE_KDF_SHA256:
        return 32;
    case HHPKE_KDF_SHA384:
        return 48;
    case HHPKE_KDF_SHA512:
        return 64;
    default:
        return 0;
    }
}

static bool hhpke_aead_valid(uint16_t aead_id);

size_t hhpke_aead_key_length(uint16_t aead_id)
{
    switch(aead_id)
    {
    case HHPKE_AEAD_AES128_GCM:
        return 16;
    case HHPKE_AEAD_AES256_GCM:
    case HHPKE_AEAD_CHACHA20_POLY1305:
        return 32;
    default:
        return 0;
    }
}

size_t hhpke_kem_public_key_length(uint16_t kem_id)
{
    return hhpke_kem_enc_length(kem_id);
}

size_t hhpke_kdf_output_length(uint16_t kdf_id)
{
    return hhpke_kdf_hash_length(kdf_id);
}

size_t hhpke_aead_nonce_length(uint16_t aead_id)
{
    if((aead_id==HHPKE_AEAD_AES128_GCM)||(aead_id==HHPKE_AEAD_AES256_GCM)||(aead_id==HHPKE_AEAD_CHACHA20_POLY1305))
    {
        return HHPKE_NONCE_LENGTH;
    }
    return 0;
}

size_t hhpke_aead_tag_length(uint16_t aead_id)
{
    if((aead_id==HHPKE_AEAD_AES128_GCM)||(aead_id==HHPKE_AEAD_AES256_GCM)||(aead_id==HHPKE_AEAD_CHACHA20_POLY1305))
    {
        return HHPKE_TAG_LENGTH;
    }
    return 0;
}

static bool hhpke_ascii_equal_ignore_case(const char *left,size_t left_length,const char *right)
{
    size_t right_length=strlen(right);
    if(left_length!=right_length)
    {
        return false;
    }
    for(size_t i=0;i<left_length;i++)
    {
        char a=left[i];
        char b=right[i];
        if((a>='A')&&(a<='Z')) a=(char)(a+('a'-'A'));
        if((b>='A')&&(b<='Z')) b=(char)(b+('a'-'A'));
        if(a!=b)
        {
            return false;
        }
    }
    return true;
}

static bool hhpke_parse_numeric_id(const char *name,size_t length,uint16_t *id)
{
    if((name==NULL)||(length==0)||(id==NULL))
    {
        return false;
    }
    uint32_t value=0;
    size_t index=0;
    if((length>2)&&(name[0]=='0')&&((name[1]=='x')||(name[1]=='X')))
    {
        index=2;
        if(index>=length)
        {
            return false;
        }
        for(;index<length;index++)
        {
            char c=name[index];
            uint32_t digit=0;
            if((c>='0')&&(c<='9')) digit=(uint32_t)(c-'0');
            else if((c>='a')&&(c<='f')) digit=(uint32_t)(c-'a'+10);
            else if((c>='A')&&(c<='F')) digit=(uint32_t)(c-'A'+10);
            else return false;
            value=(value<<4)|digit;
            if(value>0xFFFFu)
            {
                return false;
            }
        }
    }
    else
    {
        for(;index<length;index++)
        {
            char c=name[index];
            if((c<'0')||(c>'9'))
            {
                return false;
            }
            value=value*10u+(uint32_t)(c-'0');
            if(value>0xFFFFu)
            {
                return false;
            }
        }
    }
    *id=(uint16_t)value;
    return true;
}

static bool hhpke_component_from_name(const char *name,const uint16_t *ids,const char *const *names,size_t count,uint16_t *id)
{
    if((name==NULL)||(ids==NULL)||(names==NULL)||(id==NULL)||(name[0]=='\0'))
    {
        return false;
    }
    size_t length=strlen(name);
    if(length>32)
    {
        return false;
    }
    for(size_t i=0;i<count;i++)
    {
        if(hhpke_ascii_equal_ignore_case(name,length,names[i]))
        {
            *id=ids[i];
            return true;
        }
    }
    uint16_t parsed=0;
    if(!hhpke_parse_numeric_id(name,length,&parsed))
    {
        return false;
    }
    for(size_t i=0;i<count;i++)
    {
        if(ids[i]==parsed)
        {
            *id=parsed;
            return true;
        }
    }
    return false;
}

static const uint16_t hhpke_kem_ids[]={HHPKE_KEM_P256,HHPKE_KEM_P384,HHPKE_KEM_P521,HHPKE_KEM_X25519,HHPKE_KEM_X448};
static const char *const hhpke_kem_names[]={HHPKE_KEM_NAME_P256,HHPKE_KEM_NAME_P384,HHPKE_KEM_NAME_P521,HHPKE_KEM_NAME_X25519,HHPKE_KEM_NAME_X448};
static const uint16_t hhpke_kdf_ids[]={HHPKE_KDF_SHA256,HHPKE_KDF_SHA384,HHPKE_KDF_SHA512};
static const char *const hhpke_kdf_names[]={HHPKE_KDF_NAME_SHA256,HHPKE_KDF_NAME_SHA384,HHPKE_KDF_NAME_SHA512};
static const uint16_t hhpke_aead_ids[]={HHPKE_AEAD_AES128_GCM,HHPKE_AEAD_AES256_GCM,HHPKE_AEAD_CHACHA20_POLY1305,HHPKE_AEAD_EXPORT_ONLY};
static const char *const hhpke_aead_names[]={HHPKE_AEAD_NAME_AES128_GCM,HHPKE_AEAD_NAME_AES256_GCM,HHPKE_AEAD_NAME_CHACHA20_POLY1305,HHPKE_AEAD_NAME_EXPORT_ONLY};

static const char *hhpke_component_name(uint16_t id,const uint16_t *ids,const char *const *names,size_t count)
{
    for(size_t i=0;i<count;i++)
    {
        if(ids[i]==id)
        {
            return names[i];
        }
    }
    return NULL;
}

const char *hhpke_kem_name(uint16_t kem_id)
{
    return hhpke_component_name(kem_id,hhpke_kem_ids,hhpke_kem_names,sizeof(hhpke_kem_ids)/sizeof(hhpke_kem_ids[0]));
}

const char *hhpke_kdf_name(uint16_t kdf_id)
{
    return hhpke_component_name(kdf_id,hhpke_kdf_ids,hhpke_kdf_names,sizeof(hhpke_kdf_ids)/sizeof(hhpke_kdf_ids[0]));
}

const char *hhpke_aead_name(uint16_t aead_id)
{
    return hhpke_component_name(aead_id,hhpke_aead_ids,hhpke_aead_names,sizeof(hhpke_aead_ids)/sizeof(hhpke_aead_ids[0]));
}

bool hhpke_kem_from_name(const char *name,uint16_t *kem_id)
{
    return hhpke_component_from_name(name,hhpke_kem_ids,hhpke_kem_names,sizeof(hhpke_kem_ids)/sizeof(hhpke_kem_ids[0]),kem_id);
}

bool hhpke_kdf_from_name(const char *name,uint16_t *kdf_id)
{
    return hhpke_component_from_name(name,hhpke_kdf_ids,hhpke_kdf_names,sizeof(hhpke_kdf_ids)/sizeof(hhpke_kdf_ids[0]),kdf_id);
}

bool hhpke_aead_from_name(const char *name,uint16_t *aead_id)
{
    return hhpke_component_from_name(name,hhpke_aead_ids,hhpke_aead_names,sizeof(hhpke_aead_ids)/sizeof(hhpke_aead_ids[0]),aead_id);
}

bool hhpke_suite_is_valid(const hhpke_suite_t *suite)
{
    if(suite==NULL)
    {
        return false;
    }
    if((hhpke_kem_name(suite->kem_id)==NULL)||(hhpke_kdf_name(suite->kdf_id)==NULL)||(hhpke_aead_name(suite->aead_id)==NULL))
    {
        return false;
    }
    return (hhpke_kem_enc_length(suite->kem_id)>0)&&(hhpke_kem_private_key_length(suite->kem_id)>0)
           &&(hhpke_kdf_hash_length(suite->kdf_id)>0)&&hhpke_aead_valid(suite->aead_id);
}

bool hhpke_suite_from_ids(uint16_t kem_id,uint16_t kdf_id,uint16_t aead_id,hhpke_suite_t *suite)
{
    if(suite==NULL)
    {
        return false;
    }
    hhpke_suite_t value={kem_id,kdf_id,aead_id};
    if(!hhpke_suite_is_valid(&value))
    {
        return false;
    }
    *suite=value;
    return true;
}

bool hhpke_suite_from_string(const char *string,hhpke_suite_t *suite)
{
    if((string==NULL)||(suite==NULL)||(string[0]=='\0'))
    {
        return false;
    }
    size_t length=strlen(string);
    if((length==0)||(length>=(size_t)HHPKE_SUITE_STRING_MAX_LENGTH))
    {
        return false;
    }
    size_t comma_count=0;
    for(size_t i=0;i<length;i++)
    {
        if(string[i]==',')
        {
            comma_count++;
        }
    }
    if(comma_count!=2)
    {
        return false;
    }
    char components[3][33];
    size_t component_lengths[3]={0,0,0};
    size_t component_index=0;
    for(size_t i=0;i<length;i++)
    {
        char c=string[i];
        if(c==',')
        {
            if(component_lengths[component_index]==0)
            {
                return false;
            }
            component_index++;
            if(component_index>=3)
            {
                return false;
            }
            continue;
        }
        if(component_lengths[component_index]>=(sizeof(components[component_index])-1))
        {
            return false;
        }
        components[component_index][component_lengths[component_index]++]=c;
    }
    if((component_index!=2)||(component_lengths[0]==0)||(component_lengths[1]==0)||(component_lengths[2]==0))
    {
        return false;
    }
    uint16_t kem_id=0,kdf_id=0,aead_id=0;
    for(size_t i=0;i<3;i++)
    {
        components[i][component_lengths[i]]='\0';
    }
    if(!hhpke_kem_from_name(components[0],&kem_id)
        ||!hhpke_kdf_from_name(components[1],&kdf_id)
        ||!hhpke_aead_from_name(components[2],&aead_id))
    {
        return false;
    }
    return hhpke_suite_from_ids(kem_id,kdf_id,aead_id,suite);
}

bool hhpke_suite_to_string(const hhpke_suite_t *suite,char *buffer,size_t buffer_length)
{
    if((buffer!=NULL)&&(buffer_length>0))
    {
        buffer[0]='\0';
    }
    if((suite==NULL)||(buffer==NULL)||(buffer_length==0)||!hhpke_suite_is_valid(suite))
    {
        return false;
    }
    const char *kem=hhpke_kem_name(suite->kem_id);
    const char *kdf=hhpke_kdf_name(suite->kdf_id);
    const char *aead=hhpke_aead_name(suite->aead_id);
    if((kem==NULL)||(kdf==NULL)||(aead==NULL))
    {
        return false;
    }
    size_t kem_length=strlen(kem);
    size_t kdf_length=strlen(kdf);
    size_t aead_length=strlen(aead);
    size_t required=kem_length+1+kdf_length+1+aead_length+1;
    if((required>buffer_length)||(required>(size_t)HHPKE_SUITE_STRING_MAX_LENGTH))
    {
        return false;
    }
    size_t offset=0;
    memcpy(buffer+offset,kem,kem_length);
    offset+=kem_length;
    buffer[offset++]=',';
    memcpy(buffer+offset,kdf,kdf_length);
    offset+=kdf_length;
    buffer[offset++]=',';
    memcpy(buffer+offset,aead,aead_length);
    offset+=aead_length;
    buffer[offset]='\0';
    return true;
}

bool hhpke_mode_is_supported(const hhpke_suite_t *suite,uint8_t mode)
{
    if(!hhpke_suite_is_valid(suite))
    {
        return false;
    }
    /* 现有KEM均为DHKEM，支持全部四种HPKE模式。 */
    return mode<=HHPKE_MODE_AUTH_PSK;
}

bool hhpke_get_suite(const hhpke_context_t *ctx,hhpke_suite_t *suite)
{
    if((ctx==NULL)||(suite==NULL))
    {
        return false;
    }
    return hhpke_suite_from_ids(HHPKE_KEM_X25519,HHPKE_KDF_SHA256,ctx->aead_id,suite);
}

bool hhpke_get_suite_ex(const hhpke_context_ex_t *ctx,hhpke_suite_t *suite)
{
    if((ctx==NULL)||(suite==NULL))
    {
        return false;
    }
    return hhpke_suite_from_ids(ctx->kem_id,ctx->kdf_id,ctx->aead_id,suite);
}

size_t hhpke_suite_public_key_size(const hhpke_suite_t *suite)
{
    if(!hhpke_suite_is_valid(suite))
    {
        return 0;
    }
    return hhpke_kem_public_key_length(suite->kem_id);
}

size_t hhpke_suite_encapsulation_size(const hhpke_suite_t *suite)
{
    if(!hhpke_suite_is_valid(suite))
    {
        return 0;
    }
    return hhpke_kem_enc_length(suite->kem_id);
}

size_t hhpke_suite_private_key_size(const hhpke_suite_t *suite)
{
    if(!hhpke_suite_is_valid(suite))
    {
        return 0;
    }
    return hhpke_kem_private_key_length(suite->kem_id);
}

size_t hhpke_suite_shared_secret_size(const hhpke_suite_t *suite)
{
    if(!hhpke_suite_is_valid(suite))
    {
        return 0;
    }
    return hhpke_kem_shared_secret_length(suite->kem_id);
}

size_t hhpke_suite_aead_key_size(const hhpke_suite_t *suite)
{
    if(!hhpke_suite_is_valid(suite))
    {
        return 0;
    }
    return hhpke_aead_key_length(suite->aead_id);
}

size_t hhpke_suite_aead_nonce_size(const hhpke_suite_t *suite)
{
    if(!hhpke_suite_is_valid(suite))
    {
        return 0;
    }
    return hhpke_aead_nonce_length(suite->aead_id);
}

size_t hhpke_suite_aead_tag_size(const hhpke_suite_t *suite)
{
    if(!hhpke_suite_is_valid(suite))
    {
        return 0;
    }
    return hhpke_aead_tag_length(suite->aead_id);
}

static bool hhpke_aead_valid(uint16_t aead_id)
{
    return (aead_id==HHPKE_AEAD_EXPORT_ONLY)||(hhpke_aead_key_length(aead_id)>0);
}

static bool hhpke_mode_valid(uint8_t mode,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length)
{
    if(mode>HHPKE_MODE_AUTH_PSK) return false;
    if((psk==NULL)&&(psk_length>0)) return false;
    if((psk_id==NULL)&&(psk_id_length>0)) return false;
    bool got_psk=(psk!=NULL)&&(psk_length>0);
    bool got_psk_id=(psk_id!=NULL)&&(psk_id_length>0);
    /* RFC 9180: psk与psk_id必须同时提供，且只在PSK/AuthPSK模式使用。 */
    if(got_psk!=got_psk_id) return false;
    if((mode==HHPKE_MODE_BASE)||(mode==HHPKE_MODE_AUTH)) return !got_psk;
    return got_psk;
}

static bool hhpke_hmac_starts(hhpke_hmac_context_t *ctx,uint16_t kdf_id,const uint8_t *key,size_t key_length)
{
    switch(kdf_id)
    {
    case HHPKE_KDF_SHA256:
        return hhmac_sha2_sha256_starts(&ctx->sha256,key,key_length)==0;
    case HHPKE_KDF_SHA384:
        return hhmac_sha2_sha384_starts(&ctx->sha384,key,key_length)==0;
    case HHPKE_KDF_SHA512:
        return hhmac_sha2_sha512_starts(&ctx->sha512,key,key_length)==0;
    default:
        return false;
    }
}

static bool hhpke_hmac_update(hhpke_hmac_context_t *ctx,uint16_t kdf_id,const uint8_t *data,size_t length)
{
    if(length==0) return true;
    switch(kdf_id)
    {
    case HHPKE_KDF_SHA256:
        return hhmac_sha2_sha256_update(&ctx->sha256,data,length)==0;
    case HHPKE_KDF_SHA384:
        return hhmac_sha2_sha384_update(&ctx->sha384,data,length)==0;
    case HHPKE_KDF_SHA512:
        return hhmac_sha2_sha512_update(&ctx->sha512,data,length)==0;
    default:
        return false;
    }
}

static bool hhpke_hmac_finish(hhpke_hmac_context_t *ctx,uint16_t kdf_id,uint8_t *out,size_t out_length)
{
    bool ok=false;
    switch(kdf_id)
    {
    case HHPKE_KDF_SHA256:
        ok=hhmac_sha2_sha256_finish(&ctx->sha256)==0;
        if(ok) memcpy(out,ctx->sha256.hash_result,32);
        break;
    case HHPKE_KDF_SHA384:
        ok=hhmac_sha2_sha384_finish(&ctx->sha384)==0;
        if(ok) memcpy(out,ctx->sha384.hash_result,48);
        break;
    case HHPKE_KDF_SHA512:
        ok=hhmac_sha2_sha512_finish(&ctx->sha512)==0;
        if(ok) memcpy(out,ctx->sha512.hash_result,64);
        break;
    default:
        break;
    }
    hhpke_secure_zero(ctx,sizeof(*ctx));
    return ok&&(out_length>=hhpke_kdf_hash_length(kdf_id));
}

static void hhpke_store16(uint8_t *out,uint16_t v)
{
    out[0]=(uint8_t)(v>>8);
    out[1]=(uint8_t)v;
}

static void hhpke_suite_id(uint8_t sid[10],uint16_t kem,uint16_t kdf,uint16_t aead)
{
    memcpy(sid,"HPKE",4);
    hhpke_store16(sid+4,kem);
    hhpke_store16(sid+6,kdf);
    hhpke_store16(sid+8,aead);
}

static bool hhpke_expand(uint16_t kdf_id,const uint8_t *prk,const uint8_t *prefix,size_t prefix_length,const uint8_t *info,size_t info_length,uint8_t *out,size_t out_length)
{
    size_t nh=hhpke_kdf_hash_length(kdf_id);
    if(nh==0) return false;
    if(out_length>(255*nh)) return false;
    size_t done=0;
    uint8_t t[HHPKE_NH_MAX];
    size_t t_length=0;
    uint8_t counter=1;
    while(done<out_length)
    {
        hhpke_hmac_context_t hmac;
        bool step_ok=hhpke_hmac_starts(&hmac,kdf_id,prk,nh);
        if(step_ok&&(t_length>0)) step_ok=hhpke_hmac_update(&hmac,kdf_id,t,t_length);
        if(step_ok&&(prefix_length>0)) step_ok=hhpke_hmac_update(&hmac,kdf_id,prefix,prefix_length);
        if(step_ok&&(info_length>0)) step_ok=hhpke_hmac_update(&hmac,kdf_id,info,info_length);
        if(step_ok) step_ok=hhpke_hmac_update(&hmac,kdf_id,&counter,1);
        if(step_ok) step_ok=hhpke_hmac_finish(&hmac,kdf_id,t,nh);
        if(!step_ok)
        {
            hhpke_secure_zero(&hmac,sizeof(hmac));
            hhpke_secure_zero(t,sizeof(t));
            return false;
        }
        size_t copy=(out_length-done<nh)?(out_length-done):nh;
        memcpy(out+done,t,copy);
        done+=copy;
        t_length=nh;
        counter++;
    }
    hhpke_secure_zero(t,sizeof(t));
    return true;
}

static bool hhpke_labeled_extract(uint16_t kdf_id,const uint8_t *salt,size_t salt_length,const uint8_t *suite,size_t suite_length,const char *label,const uint8_t *ikm,size_t ikm_length,uint8_t *out)
{
    static const uint8_t version[]="HPKE-v1";
    size_t nh=hhpke_kdf_hash_length(kdf_id);
    if(nh==0) return false;
    uint8_t zero[HHPKE_NH_MAX]={0};
    if((salt==NULL)||(salt_length==0))
    {
        salt=zero;
        salt_length=nh;
    }
    hhpke_hmac_context_t hmac;
    bool ok=hhpke_hmac_starts(&hmac,kdf_id,salt,salt_length);
    size_t label_length=strlen(label);
    if(ok) ok=hhpke_hmac_update(&hmac,kdf_id,version,7);
    if(ok&&(suite_length>0)) ok=hhpke_hmac_update(&hmac,kdf_id,suite,suite_length);
    if(ok&&(label_length>0)) ok=hhpke_hmac_update(&hmac,kdf_id,(const uint8_t *)label,label_length);
    if(ok&&(ikm_length>0)) ok=hhpke_hmac_update(&hmac,kdf_id,ikm,ikm_length);
    if(ok) ok=hhpke_hmac_finish(&hmac,kdf_id,out,nh);
    else hhpke_secure_zero(&hmac,sizeof(hmac));
    return ok;
}

static bool hhpke_labeled_expand(uint16_t kdf_id,const uint8_t *prk,const uint8_t *suite,size_t suite_length,const char *label,const uint8_t *info,size_t info_length,uint8_t *out,size_t out_length)
{
    size_t label_length=strlen(label);
    uint8_t prefix[2+7+10+255];
    size_t offset=0;
    if(label_length>255) return false;
    hhpke_store16(prefix,(uint16_t)out_length);
    offset=2;
    memcpy(prefix+offset,"HPKE-v1",7);
    offset+=7;
    if(offset+suite_length>sizeof(prefix)) return false;
    memcpy(prefix+offset,suite,suite_length);
    offset+=suite_length;
    if(offset+label_length>sizeof(prefix)) return false;
    memcpy(prefix+offset,label,label_length);
    offset+=label_length;
    return hhpke_expand(kdf_id,prk,prefix,offset,info,info_length,out,out_length);
}

static bool hhpke_kem_extract_and_expand(uint16_t kem_id,const uint8_t *dh,size_t dh_length,const uint8_t *kem_context,size_t kem_context_length,uint8_t *shared)
{
    uint16_t kdf_id=hhpke_kem_kdf_id(kem_id);
    size_t shared_length=hhpke_kem_shared_secret_length(kem_id);
    if((kdf_id==0)||(shared_length==0)) return false;
    uint8_t suite[5];
    memcpy(suite,"KEM",3);
    hhpke_store16(suite+3,kem_id);
    uint8_t prk[HHPKE_NH_MAX];
    if(!hhpke_labeled_extract(kdf_id,NULL,0,suite,sizeof(suite),"eae_prk",dh,dh_length,prk)) return false;
    bool ok=hhpke_labeled_expand(kdf_id,prk,suite,sizeof(suite),"shared_secret",kem_context,kem_context_length,shared,shared_length);
    hhpke_secure_zero(prk,sizeof(prk));
    return ok;
}

typedef void (*hhpke_dh_scalarmult_t)(uint8_t *output,const uint8_t *scalar,const uint8_t *point);

static bool hhpke_dh_kem_sender(uint16_t kem_id,size_t element_length,hhpke_dh_scalarmult_t scalarmult,const uint8_t *basepoint,const uint8_t *skE,const uint8_t *pkR,const uint8_t *skS,uint8_t *enc,uint8_t *shared)
{
    uint8_t dh[2*HHPKE_DH_MAX_BYTES];
    uint8_t kem_context[3*HHPKE_DH_MAX_BYTES];
    size_t dh_length=element_length;
    size_t kem_context_length=2*element_length;
    scalarmult(enc,skE,basepoint);
    scalarmult(dh,skE,pkR);
    bool ok=!hhpke_is_zero(dh,element_length);
    if(ok&&(skS!=NULL))
    {
        scalarmult(dh+element_length,skS,pkR);
        ok=!hhpke_is_zero(dh+element_length,element_length);
        if(ok)
        {
            scalarmult(kem_context+2*element_length,skS,basepoint);
            dh_length=2*element_length;
            kem_context_length=3*element_length;
        }
    }
    if(ok)
    {
        memcpy(kem_context,enc,element_length);
        memcpy(kem_context+element_length,pkR,element_length);
        ok=hhpke_kem_extract_and_expand(kem_id,dh,dh_length,kem_context,kem_context_length,shared);
    }
    hhpke_secure_zero(dh,sizeof(dh));
    hhpke_secure_zero(kem_context,sizeof(kem_context));
    return ok;
}

static bool hhpke_dh_kem_receiver(uint16_t kem_id,size_t element_length,hhpke_dh_scalarmult_t scalarmult,const uint8_t *basepoint,const uint8_t *enc,const uint8_t *skR,const uint8_t *pkS,uint8_t *shared)
{
    uint8_t dh[2*HHPKE_DH_MAX_BYTES];
    uint8_t kem_context[3*HHPKE_DH_MAX_BYTES];
    size_t dh_length=element_length;
    size_t kem_context_length=2*element_length;
    scalarmult(dh,skR,enc);
    bool ok=!hhpke_is_zero(dh,element_length);
    if(ok&&(pkS!=NULL))
    {
        scalarmult(dh+element_length,skR,pkS);
        ok=!hhpke_is_zero(dh+element_length,element_length);
        if(ok)
        {
            dh_length=2*element_length;
            kem_context_length=3*element_length;
        }
    }
    if(ok)
    {
        memcpy(kem_context,enc,element_length);
        scalarmult(kem_context+element_length,skR,basepoint);
        if(pkS!=NULL) memcpy(kem_context+2*element_length,pkS,element_length);
        ok=hhpke_kem_extract_and_expand(kem_id,dh,dh_length,kem_context,kem_context_length,shared);
    }
    hhpke_secure_zero(dh,sizeof(dh));
    hhpke_secure_zero(kem_context,sizeof(kem_context));
    return ok;
}

static bool hhpke_x25519_kem_sender(const uint8_t skE[32],const uint8_t pkR[32],const uint8_t *skS,uint8_t enc[32],uint8_t *shared)
{
    return hhpke_dh_kem_sender(HHPKE_KEM_X25519,32,hx25519_scalarmult,hhpke_basepoint,skE,pkR,skS,enc,shared);
}

static bool hhpke_x25519_kem_receiver(const uint8_t enc[32],const uint8_t skR[32],const uint8_t *pkS,uint8_t *shared)
{
    return hhpke_dh_kem_receiver(HHPKE_KEM_X25519,32,hx25519_scalarmult,hhpke_basepoint,enc,skR,pkS,shared);
}

static bool hhpke_x448_kem_sender(const uint8_t skE[HX448_BYTES],const uint8_t pkR[HX448_BYTES],const uint8_t *skS,uint8_t enc[HX448_BYTES],uint8_t *shared)
{
    return hhpke_dh_kem_sender(HHPKE_KEM_X448,HX448_BYTES,hx448_scalarmult,hhpke_x448_basepoint,skE,pkR,skS,enc,shared);
}

static bool hhpke_x448_kem_receiver(const uint8_t enc[HX448_BYTES],const uint8_t skR[HX448_BYTES],const uint8_t *pkS,uint8_t *shared)
{
    return hhpke_dh_kem_receiver(HHPKE_KEM_X448,HX448_BYTES,hx448_scalarmult,hhpke_x448_basepoint,enc,skR,pkS,shared);
}

typedef struct
{
    uint16_t kem_id;
    size_t field_length;
    bool (*keygen)(uint8_t *public_key,uint8_t *private_key);
    bool (*public_key_from_private)(uint8_t *public_key,const uint8_t *private_key);
    bool (*ecdh)(uint8_t *shared_key,const uint8_t *public_key,const uint8_t *private_key);
    bool (*decompress)(uint8_t *public_key_decompress,const uint8_t *public_key);
} hhpke_ec_kem_t;

static bool hhpke_p256_keygen(uint8_t *public_key,uint8_t *private_key)
{
    return hecdsa256_keygen(&hecdsa256_curve_secp256r1,public_key,private_key)==1;
}

static bool hhpke_p256_public_key_from_private(uint8_t *public_key,const uint8_t *private_key)
{
    return hecdsa256_public_key_from_private(&hecdsa256_curve_secp256r1,public_key,private_key)==1;
}

static bool hhpke_p256_ecdh(uint8_t *shared_key,const uint8_t *public_key,const uint8_t *private_key)
{
    return hecdsa256_ecdh256_keygen(&hecdsa256_curve_secp256r1,public_key,private_key,shared_key)==1;
}

static bool hhpke_p256_decompress(uint8_t *public_key_decompress,const uint8_t *public_key)
{
    return hecdsa256_public_key_decompress(&hecdsa256_curve_secp256r1,public_key,public_key_decompress)==1;
}

static bool hhpke_p384_keygen(uint8_t *public_key,uint8_t *private_key)
{
    return hecdsa384_keygen(&hecdsa384_curve_secp384r1,public_key,private_key)==1;
}

static bool hhpke_p384_public_key_from_private(uint8_t *public_key,const uint8_t *private_key)
{
    return hecdsa384_public_key_from_private(&hecdsa384_curve_secp384r1,public_key,private_key)==1;
}

static bool hhpke_p384_ecdh(uint8_t *shared_key,const uint8_t *public_key,const uint8_t *private_key)
{
    return hecdsa384_ecdh256_keygen(&hecdsa384_curve_secp384r1,public_key,private_key,shared_key)==1;
}

static bool hhpke_p384_decompress(uint8_t *public_key_decompress,const uint8_t *public_key)
{
    return hecdsa384_public_key_decompress(&hecdsa384_curve_secp384r1,public_key,public_key_decompress)==1;
}

static bool hhpke_p521_keygen(uint8_t *public_key,uint8_t *private_key)
{
    return hecdsa521_keygen(&hecdsa521_curve_secp521r1,public_key,private_key)==1;
}

static bool hhpke_p521_public_key_from_private(uint8_t *public_key,const uint8_t *private_key)
{
    return hecdsa521_public_key_from_private(&hecdsa521_curve_secp521r1,public_key,private_key)==1;
}

static bool hhpke_p521_ecdh(uint8_t *shared_key,const uint8_t *public_key,const uint8_t *private_key)
{
    return hecdsa521_ecdh256_keygen(&hecdsa521_curve_secp521r1,public_key,private_key,shared_key)==1;
}

static bool hhpke_p521_decompress(uint8_t *public_key_decompress,const uint8_t *public_key)
{
    return hecdsa521_public_key_decompress(&hecdsa521_curve_secp521r1,public_key,public_key_decompress)==1;
}

static const hhpke_ec_kem_t hhpke_ec_kems[]=
{
    {HHPKE_KEM_P256,32,hhpke_p256_keygen,hhpke_p256_public_key_from_private,hhpke_p256_ecdh,hhpke_p256_decompress},
    {HHPKE_KEM_P384,48,hhpke_p384_keygen,hhpke_p384_public_key_from_private,hhpke_p384_ecdh,hhpke_p384_decompress},
    {HHPKE_KEM_P521,66,hhpke_p521_keygen,hhpke_p521_public_key_from_private,hhpke_p521_ecdh,hhpke_p521_decompress}
};

static const hhpke_ec_kem_t *hhpke_ec_kem_get(uint16_t kem_id)
{
    for(size_t i=0;i<sizeof(hhpke_ec_kems)/sizeof(hhpke_ec_kems[0]);i++)
    {
        if(hhpke_ec_kems[i].kem_id==kem_id) return &hhpke_ec_kems[i];
    }
    return NULL;
}

static bool hhpke_ec_import_public(const hhpke_ec_kem_t *kem,const uint8_t *public_key,size_t public_key_length,uint8_t *compressed,uint8_t *decompressed)
{
    if((kem==NULL)||(public_key==NULL)||(public_key_length!=(1+2*kem->field_length))) return false;
    if(public_key[0]!=0x04) return false;
    compressed[0]=(uint8_t)(0x02|(public_key[2*kem->field_length]&0x01));
    memcpy(compressed+1,public_key+1,kem->field_length);
    if(!kem->decompress(decompressed,compressed)) return false;
    return memcmp(decompressed,public_key+1,2*kem->field_length)==0;
}

static bool hhpke_ec_public_from_private(const hhpke_ec_kem_t *kem,const uint8_t *private_key,uint8_t *public_key)
{
    uint8_t compressed[HHPKE_EC_MAX_COMPRESSED_KEY_LENGTH];
    uint8_t decompressed[2*HHPKE_EC_MAX_FIELD_LENGTH];
    bool ok=kem->public_key_from_private(compressed,private_key);
    if(ok) ok=kem->decompress(decompressed,compressed);
    if(ok)
    {
        public_key[0]=0x04;
        memcpy(public_key+1,decompressed,2*kem->field_length);
    }
    hhpke_secure_zero(compressed,sizeof(compressed));
    hhpke_secure_zero(decompressed,sizeof(decompressed));
    return ok;
}

bool hhpke_kem_keygen(uint16_t kem_id,uint8_t *public_key,size_t public_key_length,uint8_t *private_key,size_t private_key_length)
{
    size_t enc_length=hhpke_kem_enc_length(kem_id);
    size_t key_length=hhpke_kem_private_key_length(kem_id);
    if((public_key==NULL)||(private_key==NULL)) return false;
    if((enc_length==0)||(public_key_length!=enc_length)||(private_key_length!=key_length)) return false;
    if(kem_id==HHPKE_KEM_X25519) return hx25519_keygen(public_key,private_key);
    if(kem_id==HHPKE_KEM_X448) return hx448_keygen(public_key,private_key);
    const hhpke_ec_kem_t *kem=hhpke_ec_kem_get(kem_id);
    if(kem==NULL) return false;
    uint8_t compressed[HHPKE_EC_MAX_COMPRESSED_KEY_LENGTH];
    uint8_t decompressed[2*HHPKE_EC_MAX_FIELD_LENGTH];
    bool ok=kem->keygen(compressed,private_key);
    if(ok) ok=kem->decompress(decompressed,compressed);
    if(ok)
    {
        public_key[0]=0x04;
        memcpy(public_key+1,decompressed,2*kem->field_length);
    }
    hhpke_secure_zero(compressed,sizeof(compressed));
    hhpke_secure_zero(decompressed,sizeof(decompressed));
    return ok;
}

bool hhpke_kem_public_key_from_private(uint16_t kem_id,const uint8_t *private_key,size_t private_key_length,uint8_t *public_key,size_t public_key_length)
{
    size_t enc_length=hhpke_kem_enc_length(kem_id);
    size_t key_length=hhpke_kem_private_key_length(kem_id);
    if((private_key==NULL)||(public_key==NULL)) return false;
    if((enc_length==0)||(public_key_length!=enc_length)||(private_key_length!=key_length)) return false;
    if(kem_id==HHPKE_KEM_X25519)
    {
        hx25519_scalarmult(public_key,private_key,hhpke_basepoint);
        return true;
    }
    if(kem_id==HHPKE_KEM_X448)
    {
        hx448_scalarmult(public_key,private_key,hhpke_x448_basepoint);
        return true;
    }
    const hhpke_ec_kem_t *kem=hhpke_ec_kem_get(kem_id);
    if(kem==NULL) return false;
    return hhpke_ec_public_from_private(kem,private_key,public_key);
}

static bool hhpke_ecdh_kem_sender(const hhpke_ec_kem_t *kem,const uint8_t *skE,const uint8_t *pkR,const uint8_t *skS,uint8_t *enc,uint8_t *shared)
{
    size_t field_length=kem->field_length;
    size_t enc_length=1+2*field_length;
    uint8_t compressed_r[HHPKE_EC_MAX_COMPRESSED_KEY_LENGTH];
    uint8_t decompressed_r[2*HHPKE_EC_MAX_FIELD_LENGTH];
    uint8_t dh[2*HHPKE_EC_MAX_FIELD_LENGTH];
    uint8_t kem_context[HHPKE_KEM_MAX_CONTEXT_LENGTH];
    size_t dh_length=field_length;
    size_t kem_context_length=2*enc_length;
    bool ok=hhpke_ec_import_public(kem,pkR,enc_length,compressed_r,decompressed_r);
    if(ok) ok=hhpke_ec_public_from_private(kem,skE,enc);
    if(ok) ok=kem->ecdh(dh,compressed_r,skE);
    if(ok)
    {
        memcpy(kem_context,enc,enc_length);
        memcpy(kem_context+enc_length,pkR,enc_length);
    }
    if(ok&&(skS!=NULL))
    {
        ok=hhpke_ec_public_from_private(kem,skS,kem_context+2*enc_length);
        if(ok) ok=kem->ecdh(dh+field_length,compressed_r,skS);
        if(ok)
        {
            dh_length=2*field_length;
            kem_context_length=3*enc_length;
        }
    }
    if(ok) ok=hhpke_kem_extract_and_expand(kem->kem_id,dh,dh_length,kem_context,kem_context_length,shared);
    hhpke_secure_zero(compressed_r,sizeof(compressed_r));
    hhpke_secure_zero(decompressed_r,sizeof(decompressed_r));
    hhpke_secure_zero(dh,sizeof(dh));
    hhpke_secure_zero(kem_context,sizeof(kem_context));
    return ok;
}

static bool hhpke_ecdh_kem_receiver(const hhpke_ec_kem_t *kem,const uint8_t *enc,const uint8_t *skR,const uint8_t *pkS,uint8_t *shared)
{
    size_t field_length=kem->field_length;
    size_t enc_length=1+2*field_length;
    uint8_t compressed_e[HHPKE_EC_MAX_COMPRESSED_KEY_LENGTH];
    uint8_t decompressed_e[2*HHPKE_EC_MAX_FIELD_LENGTH];
    uint8_t compressed_r[HHPKE_EC_MAX_COMPRESSED_KEY_LENGTH];
    uint8_t decompressed_r[2*HHPKE_EC_MAX_FIELD_LENGTH];
    uint8_t compressed_s[HHPKE_EC_MAX_COMPRESSED_KEY_LENGTH];
    uint8_t decompressed_s[2*HHPKE_EC_MAX_FIELD_LENGTH];
    uint8_t dh[2*HHPKE_EC_MAX_FIELD_LENGTH];
    uint8_t kem_context[HHPKE_KEM_MAX_CONTEXT_LENGTH];
    size_t dh_length=field_length;
    size_t kem_context_length=2*enc_length;
    bool ok=hhpke_ec_import_public(kem,enc,enc_length,compressed_e,decompressed_e);
    if(ok) ok=kem->public_key_from_private(compressed_r,skR);
    if(ok) ok=kem->decompress(decompressed_r,compressed_r);
    if(ok) ok=kem->ecdh(dh,compressed_e,skR);
    if(ok)
    {
        memcpy(kem_context,enc,enc_length);
        kem_context[enc_length]=0x04;
        memcpy(kem_context+enc_length+1,decompressed_r,2*field_length);
    }
    if(ok&&(pkS!=NULL))
    {
        ok=hhpke_ec_import_public(kem,pkS,enc_length,compressed_s,decompressed_s);
        if(ok) ok=kem->ecdh(dh+field_length,compressed_s,skR);
        if(ok)
        {
            dh_length=2*field_length;
            memcpy(kem_context+2*enc_length,pkS,enc_length);
            kem_context_length=3*enc_length;
        }
    }
    if(ok) ok=hhpke_kem_extract_and_expand(kem->kem_id,dh,dh_length,kem_context,kem_context_length,shared);
    hhpke_secure_zero(compressed_e,sizeof(compressed_e));
    hhpke_secure_zero(decompressed_e,sizeof(decompressed_e));
    hhpke_secure_zero(compressed_r,sizeof(compressed_r));
    hhpke_secure_zero(decompressed_r,sizeof(decompressed_r));
    hhpke_secure_zero(compressed_s,sizeof(compressed_s));
    hhpke_secure_zero(decompressed_s,sizeof(decompressed_s));
    hhpke_secure_zero(dh,sizeof(dh));
    hhpke_secure_zero(kem_context,sizeof(kem_context));
    return ok;
}

static bool hhpke_kem_sender(uint16_t kem_id,const uint8_t *skE,size_t skE_length,const uint8_t *pkR,size_t pkR_length,const uint8_t *skS,size_t skS_length,uint8_t *enc,size_t enc_length,uint8_t *shared)
{
    size_t private_key_length=hhpke_kem_private_key_length(kem_id);
    size_t public_key_length=hhpke_kem_enc_length(kem_id);
    if((private_key_length==0)||(skE_length!=private_key_length)) return false;
    if((pkR_length!=public_key_length)||(enc_length<public_key_length)) return false;
    if((skS!=NULL)&&(skS_length!=private_key_length)) return false;
    if(kem_id==HHPKE_KEM_X25519) return hhpke_x25519_kem_sender(skE,pkR,skS,enc,shared);
    if(kem_id==HHPKE_KEM_X448) return hhpke_x448_kem_sender(skE,pkR,skS,enc,shared);
    const hhpke_ec_kem_t *kem=hhpke_ec_kem_get(kem_id);
    if(kem==NULL) return false;
    return hhpke_ecdh_kem_sender(kem,skE,pkR,skS,enc,shared);
}

static bool hhpke_kem_receiver(uint16_t kem_id,const uint8_t *enc,size_t enc_length,const uint8_t *skR,size_t skR_length,const uint8_t *pkS,size_t pkS_length,uint8_t *shared)
{
    size_t private_key_length=hhpke_kem_private_key_length(kem_id);
    size_t public_key_length=hhpke_kem_enc_length(kem_id);
    if((private_key_length==0)||(skR_length!=private_key_length)||(enc_length!=public_key_length)) return false;
    if((pkS!=NULL)&&(pkS_length!=public_key_length)) return false;
    if(kem_id==HHPKE_KEM_X25519) return hhpke_x25519_kem_receiver(enc,skR,pkS,shared);
    if(kem_id==HHPKE_KEM_X448) return hhpke_x448_kem_receiver(enc,skR,pkS,shared);
    const hhpke_ec_kem_t *kem=hhpke_ec_kem_get(kem_id);
    if(kem==NULL) return false;
    return hhpke_ecdh_kem_receiver(kem,enc,skR,pkS,shared);
}

static void hhpke_context_clear(hhpke_context_ex_t *ctx)
{
    hhpke_secure_zero(ctx,sizeof(*ctx));
}

static bool hhpke_schedule(hhpke_context_ex_t *ctx,uint16_t kem_id,uint8_t mode,uint16_t kdf_id,uint16_t aead_id,const uint8_t *shared_secret,size_t shared_length,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length)
{
    size_t nh=hhpke_kdf_hash_length(kdf_id);
    size_t key_length=hhpke_aead_key_length(aead_id);
    if(nh==0) return false;
    if(!hhpke_aead_valid(aead_id)) return false;
    uint8_t suite[10];
    hhpke_suite_id(suite,kem_id,kdf_id,aead_id);
    uint8_t psk_id_hash[HHPKE_NH_MAX];
    uint8_t info_hash[HHPKE_NH_MAX];
    uint8_t context[1+2*HHPKE_NH_MAX];
    uint8_t secret[HHPKE_NH_MAX];
    hhpke_context_clear(ctx);
    bool ok=hhpke_labeled_extract(kdf_id,NULL,0,suite,sizeof(suite),"psk_id_hash",psk_id,psk_id_length,psk_id_hash);
    if(ok) ok=hhpke_labeled_extract(kdf_id,NULL,0,suite,sizeof(suite),"info_hash",info,info_length,info_hash);
    if(ok)
    {
        context[0]=mode;
        memcpy(context+1,psk_id_hash,nh);
        memcpy(context+1+nh,info_hash,nh);
    }
    if(ok) ok=hhpke_labeled_extract(kdf_id,shared_secret,shared_length,suite,sizeof(suite),"secret",psk,psk_length,secret);
    if(ok&&(key_length>0)) ok=hhpke_labeled_expand(kdf_id,secret,suite,sizeof(suite),"key",context,1+2*nh,ctx->key,key_length);
    if(ok&&(key_length>0)) ok=hhpke_labeled_expand(kdf_id,secret,suite,sizeof(suite),"base_nonce",context,1+2*nh,ctx->base_nonce,HHPKE_NONCE_LENGTH);
    if(ok) ok=hhpke_labeled_expand(kdf_id,secret,suite,sizeof(suite),"exp",context,1+2*nh,ctx->exporter_secret,nh);
    if(ok&&(key_length>0)&&((aead_id==HHPKE_AEAD_AES128_GCM)||(aead_id==HHPKE_AEAD_AES256_GCM)))
    {
        ok=haes_gcm_set_key(&ctx->gcm,ctx->key,(int)(key_length*8))==0;
        ctx->gcm_ready=ok;
    }
    if(ok)
    {
        ctx->mode=mode;
        ctx->kem_id=kem_id;
        ctx->kdf_id=kdf_id;
        ctx->aead_id=aead_id;
        ctx->key_length=key_length;
        ctx->exporter_secret_length=nh;
        ctx->sequence=0;
    }
    else
    {
        hhpke_context_clear(ctx);
    }
    hhpke_secure_zero(psk_id_hash,sizeof(psk_id_hash));
    hhpke_secure_zero(info_hash,sizeof(info_hash));
    hhpke_secure_zero(context,sizeof(context));
    hhpke_secure_zero(secret,sizeof(secret));
    return ok;
}

bool hhpke_setup_sender_kem_derand_ex(hhpke_context_ex_t *ctx,uint8_t *enc,size_t enc_length,const uint8_t *pkR,size_t pkR_length,const uint8_t *skE,size_t skE_length,uint16_t kem_id,uint8_t mode,uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,const uint8_t *skS,size_t skS_length)
{
    if(ctx==NULL||enc==NULL||pkR==NULL||skE==NULL) return false;
    hhpke_context_clear(ctx);
    if(!hhpke_aead_valid(aead_id)||(hhpke_kdf_hash_length(kdf_id)==0)) return false;
    if(!hhpke_mode_valid(mode,psk,psk_length,psk_id,psk_id_length)) return false;
    if((info==NULL)&&(info_length>0)) return false;
    size_t private_key_length=hhpke_kem_private_key_length(kem_id);
    if((private_key_length==0)||(hhpke_kem_enc_length(kem_id)==0)) return false;
    bool auth=(mode==HHPKE_MODE_AUTH)||(mode==HHPKE_MODE_AUTH_PSK);
    if(auth!=(skS!=NULL)) return false;
    if(skS!=NULL&&(skS_length!=private_key_length)) return false;
    if(skS==NULL&&(skS_length!=0)) return false;
    uint8_t shared[HHPKE_MAX_KEM_SHARED_SECRET_LENGTH];
    bool ok=hhpke_kem_sender(kem_id,skE,skE_length,pkR,pkR_length,skS,skS_length,enc,enc_length,shared);
    if(ok) ok=hhpke_schedule(ctx,kem_id,mode,kdf_id,aead_id,shared,hhpke_kem_shared_secret_length(kem_id),psk,psk_length,psk_id,psk_id_length,info,info_length);
    hhpke_secure_zero(shared,sizeof(shared));
    return ok;
}

bool hhpke_setup_sender_kem_ex(hhpke_context_ex_t *ctx,uint8_t *enc,size_t enc_length,const uint8_t *pkR,size_t pkR_length,uint16_t kem_id,uint8_t mode,uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,const uint8_t *skS,size_t skS_length)
{
    size_t private_key_length=hhpke_kem_private_key_length(kem_id);
    if(ctx==NULL||enc==NULL||pkR==NULL) return false;
    hhpke_context_clear(ctx);
    if((private_key_length==0)||(private_key_length>HHPKE_MAX_KEM_PRIVATE_KEY_LENGTH)) return false;
    if(enc_length<hhpke_kem_enc_length(kem_id)) return false;
    uint8_t skE[HHPKE_MAX_KEM_PRIVATE_KEY_LENGTH];
    uint8_t pkE[HHPKE_MAX_KEM_ENC_LENGTH];
    bool ok;
    if(kem_id==HHPKE_KEM_X25519)
    {
        ok=hx25519_keygen(pkE,skE);
    }
    else if(kem_id==HHPKE_KEM_X448)
    {
        ok=hx448_keygen(pkE,skE);
    }
    else
    {
        const hhpke_ec_kem_t *kem=hhpke_ec_kem_get(kem_id);
        ok=(kem!=NULL)&&kem->keygen(pkE,skE);
    }
    if(ok) ok=hhpke_setup_sender_kem_derand_ex(ctx,enc,enc_length,pkR,pkR_length,skE,private_key_length,kem_id,mode,kdf_id,aead_id,psk,psk_length,psk_id,psk_id_length,info,info_length,skS,skS_length);
    hhpke_secure_zero(skE,sizeof(skE));
    hhpke_secure_zero(pkE,sizeof(pkE));
    return ok;
}

bool hhpke_setup_receiver_kem_ex(hhpke_context_ex_t *ctx,const uint8_t *enc,size_t enc_length,const uint8_t *skR,size_t skR_length,uint16_t kem_id,uint8_t mode,uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,const uint8_t *pkS,size_t pkS_length)
{
    if(ctx==NULL||enc==NULL||skR==NULL) return false;
    hhpke_context_clear(ctx);
    if(!hhpke_aead_valid(aead_id)||(hhpke_kdf_hash_length(kdf_id)==0)) return false;
    if(!hhpke_mode_valid(mode,psk,psk_length,psk_id,psk_id_length)) return false;
    if((info==NULL)&&(info_length>0)) return false;
    size_t private_key_length=hhpke_kem_private_key_length(kem_id);
    if((private_key_length==0)||(hhpke_kem_enc_length(kem_id)==0)) return false;
    bool auth=(mode==HHPKE_MODE_AUTH)||(mode==HHPKE_MODE_AUTH_PSK);
    if(auth!=(pkS!=NULL)) return false;
    if(pkS!=NULL&&(pkS_length!=hhpke_kem_enc_length(kem_id))) return false;
    if(pkS==NULL&&(pkS_length!=0)) return false;
    uint8_t shared[HHPKE_MAX_KEM_SHARED_SECRET_LENGTH];
    bool ok=hhpke_kem_receiver(kem_id,enc,enc_length,skR,skR_length,pkS,pkS_length,shared);
    if(ok) ok=hhpke_schedule(ctx,kem_id,mode,kdf_id,aead_id,shared,hhpke_kem_shared_secret_length(kem_id),psk,psk_length,psk_id,psk_id_length,info,info_length);
    hhpke_secure_zero(shared,sizeof(shared));
    return ok;
}

bool hhpke_setup_sender_derand_ex(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skE[32],uint8_t mode,uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,const uint8_t *skS)
{
    return hhpke_setup_sender_kem_derand_ex(ctx,enc,32,pkR,32,skE,32,HHPKE_KEM_X25519,mode,kdf_id,aead_id,psk,psk_length,psk_id,psk_id_length,info,info_length,skS,(skS==NULL)?0:32);
}

bool hhpke_setup_sender_ex(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],uint8_t mode,uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,const uint8_t *skS)
{
    uint8_t skE[32];
    uint8_t public_key[32];
    if(!hx25519_keygen(public_key,skE)) return false;
    bool ok=hhpke_setup_sender_kem_derand_ex(ctx,enc,32,pkR,32,skE,32,HHPKE_KEM_X25519,mode,kdf_id,aead_id,psk,psk_length,psk_id,psk_id_length,info,info_length,skS,(skS==NULL)?0:32);
    hhpke_secure_zero(skE,sizeof(skE));
    return ok;
}

bool hhpke_setup_receiver_ex(hhpke_context_ex_t *ctx,const uint8_t enc[32],const uint8_t skR[32],uint8_t mode,uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,const uint8_t *pkS)
{
    return hhpke_setup_receiver_kem_ex(ctx,enc,32,skR,32,HHPKE_KEM_X25519,mode,kdf_id,aead_id,psk,psk_length,psk_id,psk_id_length,info,info_length,pkS,(pkS==NULL)?0:32);
}

bool hhpke_setup_sender_auth(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *info,size_t info_length)
{
    return hhpke_setup_sender_ex(ctx,enc,pkR,HHPKE_MODE_AUTH,kdf_id,aead_id,NULL,0,NULL,0,info,info_length,skS);
}

bool hhpke_setup_sender_auth_derand(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skE[32],const uint8_t skS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *info,size_t info_length)
{
    return hhpke_setup_sender_derand_ex(ctx,enc,pkR,skE,HHPKE_MODE_AUTH,kdf_id,aead_id,NULL,0,NULL,0,info,info_length,skS);
}

bool hhpke_setup_receiver_auth(hhpke_context_ex_t *ctx,const uint8_t enc[32],const uint8_t skR[32],const uint8_t pkS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *info,size_t info_length)
{
    return hhpke_setup_receiver_ex(ctx,enc,skR,HHPKE_MODE_AUTH,kdf_id,aead_id,NULL,0,NULL,0,info,info_length,pkS);
}

bool hhpke_setup_sender_auth_psk(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length)
{
    return hhpke_setup_sender_ex(ctx,enc,pkR,HHPKE_MODE_AUTH_PSK,kdf_id,aead_id,psk,psk_length,psk_id,psk_id_length,info,info_length,skS);
}

bool hhpke_setup_sender_auth_psk_derand(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skE[32],const uint8_t skS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length)
{
    return hhpke_setup_sender_derand_ex(ctx,enc,pkR,skE,HHPKE_MODE_AUTH_PSK,kdf_id,aead_id,psk,psk_length,psk_id,psk_id_length,info,info_length,skS);
}

bool hhpke_setup_receiver_auth_psk(hhpke_context_ex_t *ctx,const uint8_t enc[32],const uint8_t skR[32],const uint8_t pkS[32],uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length)
{
    return hhpke_setup_receiver_ex(ctx,enc,skR,HHPKE_MODE_AUTH_PSK,kdf_id,aead_id,psk,psk_length,psk_id,psk_id_length,info,info_length,pkS);
}

static void hhpke_nonce(const hhpke_context_ex_t *ctx,uint8_t nonce[HHPKE_NONCE_LENGTH])
{
    memcpy(nonce,ctx->base_nonce,HHPKE_NONCE_LENGTH);
    uint64_t seq=ctx->sequence;
    for(size_t i=0;i<8;i++) nonce[11-i]^=(uint8_t)(seq>>(8*i));
}

bool hhpke_seal_ex(hhpke_context_ex_t *ctx,const uint8_t *aad,size_t aad_length,const uint8_t *pt,size_t pt_length,uint8_t *ct)
{
    if(ctx==NULL||ct==NULL||((pt==NULL)&&(pt_length>0))||((aad==NULL)&&(aad_length>0))) return false;
    if((ctx->aead_id==HHPKE_AEAD_EXPORT_ONLY)||(ctx->key_length==0)) return false;
    static const uint8_t empty[1]={0};
    if(pt==NULL) pt=empty;
    if(aad==NULL) aad=empty;
    uint8_t nonce[HHPKE_NONCE_LENGTH];
    uint8_t tag[HHPKE_TAG_LENGTH];
    hhpke_nonce(ctx,nonce);
    bool ok;
    if(ctx->aead_id==HHPKE_AEAD_CHACHA20_POLY1305)
    {
        ok=hchacha20_poly1305_encrypt(ctx->key,nonce,aad,aad_length,pt,pt_length,ct,tag);
    }
    else
    {
        ok=ctx->gcm_ready&&haes_gcm_encrypt(&ctx->gcm,nonce,HHPKE_NONCE_LENGTH,aad,aad_length,pt,pt_length,ct,tag);
    }
    if(ok)
    {
        memcpy(ct+pt_length,tag,HHPKE_TAG_LENGTH);
        ctx->sequence++;
    }
    hhpke_secure_zero(nonce,sizeof(nonce));
    hhpke_secure_zero(tag,sizeof(tag));
    return ok;
}

bool hhpke_open_ex(hhpke_context_ex_t *ctx,const uint8_t *aad,size_t aad_length,const uint8_t *ct,size_t ct_length,uint8_t *pt)
{
    if(ctx==NULL||ct==NULL||ct_length<HHPKE_TAG_LENGTH||((pt==NULL)&&(ct_length>HHPKE_TAG_LENGTH))||((aad==NULL)&&(aad_length>0))) return false;
    if((ctx->aead_id==HHPKE_AEAD_EXPORT_ONLY)||(ctx->key_length==0)) return false;
    static const uint8_t empty[1]={0};
    if(aad==NULL) aad=empty;
    size_t data_length=ct_length-HHPKE_TAG_LENGTH;
    uint8_t nonce[HHPKE_NONCE_LENGTH];
    hhpke_nonce(ctx,nonce);
    bool ok;
    if(ctx->aead_id==HHPKE_AEAD_CHACHA20_POLY1305)
    {
        ok=hchacha20_poly1305_decrypt(ctx->key,nonce,aad,aad_length,ct,data_length,ct+data_length,pt);
    }
    else
    {
        ok=ctx->gcm_ready&&haes_gcm_decrypt(&ctx->gcm,nonce,HHPKE_NONCE_LENGTH,aad,aad_length,ct,data_length,ct+data_length,pt);
    }
    if(ok) ctx->sequence++;
    hhpke_secure_zero(nonce,sizeof(nonce));
    return ok;
}

static bool hhpke_export_with_kdf(uint16_t kem_id,uint16_t kdf_id,const uint8_t *exporter_secret,uint16_t aead_id,const uint8_t *exporter_context,size_t exporter_context_length,uint8_t *out,size_t out_length)
{
    size_t nh=hhpke_kdf_hash_length(kdf_id);
    if(nh==0||out==NULL) return false;
    if((exporter_context==NULL)&&(exporter_context_length>0)) return false;
    if(out_length>(255*nh)) return false;
    uint8_t suite[10];
    hhpke_suite_id(suite,kem_id,kdf_id,aead_id);
    return hhpke_labeled_expand(kdf_id,exporter_secret,suite,sizeof(suite),"sec",exporter_context,exporter_context_length,out,out_length);
}

bool hhpke_export_ex(const hhpke_context_ex_t *ctx,const uint8_t *exporter_context,size_t exporter_context_length,uint8_t *out,size_t out_length)
{
    if(ctx==NULL) return false;
    if(ctx->exporter_secret_length!=hhpke_kdf_hash_length(ctx->kdf_id)) return false;
    return hhpke_export_with_kdf(ctx->kem_id,ctx->kdf_id,ctx->exporter_secret,ctx->aead_id,exporter_context,exporter_context_length,out,out_length);
}

void hhpke_cleanup_ex(hhpke_context_ex_t *ctx)
{
    if(ctx!=NULL) hhpke_context_clear(ctx);
}

static void hhpke_context_to_ex(hhpke_context_ex_t *dst,const hhpke_context_t *src)
{
    memset(dst,0,sizeof(*dst));
    dst->mode=src->mode;
    dst->kem_id=HHPKE_KEM_X25519;
    dst->kdf_id=HHPKE_KDF_SHA256;
    dst->aead_id=src->aead_id;
    dst->key_length=hhpke_aead_key_length(src->aead_id);
    dst->exporter_secret_length=32;
    size_t key_length=(dst->key_length<sizeof(src->key))?dst->key_length:sizeof(src->key);
    memcpy(dst->key,src->key,key_length);
    memcpy(dst->base_nonce,src->base_nonce,sizeof(src->base_nonce));
    memcpy(dst->exporter_secret,src->exporter_secret,sizeof(src->exporter_secret));
    dst->sequence=src->sequence;
    dst->gcm=src->gcm;
    dst->gcm_ready=src->gcm_ready;
}

static void hhpke_ex_to_context(hhpke_context_t *dst,const hhpke_context_ex_t *src)
{
    memset(dst,0,sizeof(*dst));
    dst->mode=src->mode;
    dst->aead_id=src->aead_id;
    size_t key_length=(src->key_length<sizeof(dst->key))?src->key_length:sizeof(dst->key);
    memcpy(dst->key,src->key,key_length);
    memcpy(dst->base_nonce,src->base_nonce,sizeof(dst->base_nonce));
    size_t exporter_length=(src->exporter_secret_length<sizeof(dst->exporter_secret))?src->exporter_secret_length:sizeof(dst->exporter_secret);
    memcpy(dst->exporter_secret,src->exporter_secret,exporter_length);
    dst->sequence=src->sequence;
    dst->gcm=src->gcm;
    dst->gcm_ready=src->gcm_ready;
}

bool hhpke_setup_sender_derand(hhpke_context_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skE[32],uint8_t mode,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,uint16_t aead_id)
{
    if(ctx==NULL) return false;
    hhpke_context_ex_t ex;
    bool ok=hhpke_setup_sender_derand_ex(&ex,enc,pkR,skE,mode,HHPKE_KDF_SHA256,aead_id,psk,psk_length,psk_id,psk_id_length,info,info_length,NULL);
    if(ok) hhpke_ex_to_context(ctx,&ex);
    hhpke_cleanup_ex(&ex);
    return ok;
}

bool hhpke_setup_sender(hhpke_context_t *ctx,uint8_t enc[32],const uint8_t pkR[32],uint8_t mode,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,uint16_t aead_id)
{
    if(ctx==NULL) return false;
    hhpke_context_ex_t ex;
    bool ok=hhpke_setup_sender_ex(&ex,enc,pkR,mode,HHPKE_KDF_SHA256,aead_id,psk,psk_length,psk_id,psk_id_length,info,info_length,NULL);
    if(ok) hhpke_ex_to_context(ctx,&ex);
    hhpke_cleanup_ex(&ex);
    return ok;
}

bool hhpke_setup_receiver(hhpke_context_t *ctx,const uint8_t enc[32],const uint8_t skR[32],uint8_t mode,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,uint16_t aead_id)
{
    if(ctx==NULL) return false;
    hhpke_context_ex_t ex;
    bool ok=hhpke_setup_receiver_ex(&ex,enc,skR,mode,HHPKE_KDF_SHA256,aead_id,psk,psk_length,psk_id,psk_id_length,info,info_length,NULL);
    if(ok) hhpke_ex_to_context(ctx,&ex);
    hhpke_cleanup_ex(&ex);
    return ok;
}

bool hhpke_seal(hhpke_context_t *ctx,const uint8_t *aad,size_t aad_length,const uint8_t *pt,size_t pt_length,uint8_t *ct)
{
    if(ctx==NULL) return false;
    hhpke_context_ex_t ex;
    hhpke_context_to_ex(&ex,ctx);
    bool ok=hhpke_seal_ex(&ex,aad,aad_length,pt,pt_length,ct);
    if(ok) ctx->sequence=ex.sequence;
    hhpke_cleanup_ex(&ex);
    return ok;
}

bool hhpke_open(hhpke_context_t *ctx,const uint8_t *aad,size_t aad_length,const uint8_t *ct,size_t ct_length,uint8_t *pt)
{
    if(ctx==NULL) return false;
    hhpke_context_ex_t ex;
    hhpke_context_to_ex(&ex,ctx);
    bool ok=hhpke_open_ex(&ex,aad,aad_length,ct,ct_length,pt);
    if(ok) ctx->sequence=ex.sequence;
    hhpke_cleanup_ex(&ex);
    return ok;
}

bool hhpke_export(const hhpke_context_t *ctx,const uint8_t *exporter_context,size_t exporter_context_length,uint8_t *out,size_t out_length)
{
    if(ctx==NULL) return false;
    return hhpke_export_with_kdf(HHPKE_KEM_X25519,HHPKE_KDF_SHA256,ctx->exporter_secret,ctx->aead_id,exporter_context,exporter_context_length,out,out_length);
}

void hhpke_cleanup(hhpke_context_t *ctx)
{
    if(ctx!=NULL) hhpke_secure_zero(ctx,sizeof(*ctx));
}
