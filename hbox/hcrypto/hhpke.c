#include "hhpke.h"
#include "hx25519.h"
#include "hhmac.h"
#include "hchacha20.h"
#include "string.h"

#define HHPKE_TAG_LENGTH 16
#define HHPKE_NH_MAX 64
#define HHPKE_NONCE_LENGTH 12
#define HHPKE_KEM_SECRET_LENGTH 32

static const uint8_t hhpke_basepoint[32]={9};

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

static size_t hhpke_aead_key_length(uint16_t aead_id)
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

static bool hhpke_kem_extract_and_expand(const uint8_t *dh,size_t dh_length,const uint8_t *kem_context,size_t kem_context_length,uint8_t shared[HHPKE_KEM_SECRET_LENGTH])
{
    /* DHKEM(X25519, HKDF-SHA256)的内部KDF固定为HKDF-SHA256。 */
    uint8_t suite[5];
    memcpy(suite,"KEM",3);
    hhpke_store16(suite+3,HHPKE_KEM_X25519);
    uint8_t prk[HHPKE_KEM_SECRET_LENGTH];
    if(!hhpke_labeled_extract(HHPKE_KDF_SHA256,NULL,0,suite,sizeof(suite),"eae_prk",dh,dh_length,prk)) return false;
    bool ok=hhpke_labeled_expand(HHPKE_KDF_SHA256,prk,suite,sizeof(suite),"shared_secret",kem_context,kem_context_length,shared,HHPKE_KEM_SECRET_LENGTH);
    hhpke_secure_zero(prk,sizeof(prk));
    return ok;
}

static bool hhpke_kem_sender(const uint8_t skE[32],const uint8_t pkR[32],const uint8_t *skS,uint8_t enc[32],uint8_t shared[HHPKE_KEM_SECRET_LENGTH])
{
    uint8_t dh[64];
    uint8_t kem_context[96];
    size_t dh_length=32;
    size_t kem_context_length=64;
    hx25519_scalarmult(enc,skE,hhpke_basepoint);
    hx25519_scalarmult(dh,skE,pkR);
    bool ok=!hhpke_is_zero(dh,32);
    if(ok&&(skS!=NULL))
    {
        hx25519_scalarmult(dh+32,skS,pkR);
        ok=!hhpke_is_zero(dh+32,32);
        if(ok)
        {
            hx25519_scalarmult(kem_context+64,skS,hhpke_basepoint);
            dh_length=64;
            kem_context_length=96;
        }
    }
    if(ok)
    {
        memcpy(kem_context,enc,32);
        memcpy(kem_context+32,pkR,32);
        ok=hhpke_kem_extract_and_expand(dh,dh_length,kem_context,kem_context_length,shared);
    }
    hhpke_secure_zero(dh,sizeof(dh));
    return ok;
}

static bool hhpke_kem_receiver(const uint8_t enc[32],const uint8_t skR[32],const uint8_t *pkS,uint8_t shared[HHPKE_KEM_SECRET_LENGTH])
{
    uint8_t dh[64];
    uint8_t kem_context[96];
    size_t dh_length=32;
    size_t kem_context_length=64;
    hx25519_scalarmult(dh,skR,enc);
    bool ok=!hhpke_is_zero(dh,32);
    if(ok&&(pkS!=NULL))
    {
        hx25519_scalarmult(dh+32,skR,pkS);
        ok=!hhpke_is_zero(dh+32,32);
        if(ok)
        {
            dh_length=64;
            kem_context_length=96;
        }
    }
    if(ok)
    {
        memcpy(kem_context,enc,32);
        hx25519_scalarmult(kem_context+32,skR,hhpke_basepoint);
        if(pkS!=NULL) memcpy(kem_context+64,pkS,32);
        ok=hhpke_kem_extract_and_expand(dh,dh_length,kem_context,kem_context_length,shared);
    }
    hhpke_secure_zero(dh,sizeof(dh));
    return ok;
}

static void hhpke_context_clear(hhpke_context_ex_t *ctx)
{
    hhpke_secure_zero(ctx,sizeof(*ctx));
}

static bool hhpke_schedule(hhpke_context_ex_t *ctx,uint8_t mode,uint16_t kdf_id,uint16_t aead_id,const uint8_t *shared_secret,size_t shared_length,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length)
{
    size_t nh=hhpke_kdf_hash_length(kdf_id);
    size_t key_length=hhpke_aead_key_length(aead_id);
    if(nh==0) return false;
    if(!hhpke_aead_valid(aead_id)) return false;
    uint8_t suite[10];
    hhpke_suite_id(suite,HHPKE_KEM_X25519,kdf_id,aead_id);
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

bool hhpke_setup_sender_derand_ex(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skE[32],uint8_t mode,uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,const uint8_t *skS)
{
    if(ctx==NULL||enc==NULL||pkR==NULL||skE==NULL) return false;
    if(!hhpke_aead_valid(aead_id)||(hhpke_kdf_hash_length(kdf_id)==0)) return false;
    if(!hhpke_mode_valid(mode,psk,psk_length,psk_id,psk_id_length)) return false;
    if((info==NULL)&&(info_length>0)) return false;
    bool auth=(mode==HHPKE_MODE_AUTH)||(mode==HHPKE_MODE_AUTH_PSK);
    if(auth!=(skS!=NULL)) return false;
    hhpke_context_clear(ctx);
    uint8_t shared[HHPKE_KEM_SECRET_LENGTH];
    bool ok=hhpke_kem_sender(skE,pkR,skS,enc,shared);
    if(ok) ok=hhpke_schedule(ctx,mode,kdf_id,aead_id,shared,sizeof(shared),psk,psk_length,psk_id,psk_id_length,info,info_length);
    hhpke_secure_zero(shared,sizeof(shared));
    return ok;
}

bool hhpke_setup_sender_ex(hhpke_context_ex_t *ctx,uint8_t enc[32],const uint8_t pkR[32],uint8_t mode,uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,const uint8_t *skS)
{
    uint8_t skE[32];
    uint8_t public_key[32];
    if(!hx25519_keygen(public_key,skE)) return false;
    bool ok=hhpke_setup_sender_derand_ex(ctx,enc,pkR,skE,mode,kdf_id,aead_id,psk,psk_length,psk_id,psk_id_length,info,info_length,skS);
    hhpke_secure_zero(skE,sizeof(skE));
    return ok;
}

bool hhpke_setup_receiver_ex(hhpke_context_ex_t *ctx,const uint8_t enc[32],const uint8_t skR[32],uint8_t mode,uint16_t kdf_id,uint16_t aead_id,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,const uint8_t *pkS)
{
    if(ctx==NULL||enc==NULL||skR==NULL) return false;
    if(!hhpke_aead_valid(aead_id)||(hhpke_kdf_hash_length(kdf_id)==0)) return false;
    if(!hhpke_mode_valid(mode,psk,psk_length,psk_id,psk_id_length)) return false;
    if((info==NULL)&&(info_length>0)) return false;
    bool auth=(mode==HHPKE_MODE_AUTH)||(mode==HHPKE_MODE_AUTH_PSK);
    if(auth!=(pkS!=NULL)) return false;
    hhpke_context_clear(ctx);
    uint8_t shared[HHPKE_KEM_SECRET_LENGTH];
    bool ok=hhpke_kem_receiver(enc,skR,pkS,shared);
    if(ok) ok=hhpke_schedule(ctx,mode,kdf_id,aead_id,shared,sizeof(shared),psk,psk_length,psk_id,psk_id_length,info,info_length);
    hhpke_secure_zero(shared,sizeof(shared));
    return ok;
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
    if(ctx==NULL||ct==NULL||((pt==NULL)&&(pt_length>0))) return false;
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
    if(ctx==NULL||ct==NULL||ct_length<HHPKE_TAG_LENGTH||((pt==NULL)&&(ct_length>HHPKE_TAG_LENGTH))) return false;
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

static bool hhpke_export_with_kdf(uint16_t kdf_id,const uint8_t *exporter_secret,uint16_t aead_id,const uint8_t *exporter_context,size_t exporter_context_length,uint8_t *out,size_t out_length)
{
    size_t nh=hhpke_kdf_hash_length(kdf_id);
    if(nh==0||out==NULL) return false;
    if((exporter_context==NULL)&&(exporter_context_length>0)) return false;
    if(out_length>(255*nh)) return false;
    uint8_t suite[10];
    hhpke_suite_id(suite,HHPKE_KEM_X25519,kdf_id,aead_id);
    return hhpke_labeled_expand(kdf_id,exporter_secret,suite,sizeof(suite),"sec",exporter_context,exporter_context_length,out,out_length);
}

bool hhpke_export_ex(const hhpke_context_ex_t *ctx,const uint8_t *exporter_context,size_t exporter_context_length,uint8_t *out,size_t out_length)
{
    if(ctx==NULL) return false;
    if(ctx->exporter_secret_length!=hhpke_kdf_hash_length(ctx->kdf_id)) return false;
    return hhpke_export_with_kdf(ctx->kdf_id,ctx->exporter_secret,ctx->aead_id,exporter_context,exporter_context_length,out,out_length);
}

void hhpke_cleanup_ex(hhpke_context_ex_t *ctx)
{
    if(ctx!=NULL) hhpke_context_clear(ctx);
}

static void hhpke_context_to_ex(hhpke_context_ex_t *dst,const hhpke_context_t *src)
{
    memset(dst,0,sizeof(*dst));
    dst->mode=src->mode;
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
    return hhpke_export_with_kdf(HHPKE_KDF_SHA256,ctx->exporter_secret,ctx->aead_id,exporter_context,exporter_context_length,out,out_length);
}

void hhpke_cleanup(hhpke_context_t *ctx)
{
    if(ctx!=NULL) hhpke_secure_zero(ctx,sizeof(*ctx));
}
