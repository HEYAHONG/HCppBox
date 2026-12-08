#include "hhpke.h"
#include "hx25519.h"
#include "hhmac.h"
#include "hsha.h"
#include "hchacha20.h"
#include "string.h"

#define HHPKE_TAG_LENGTH 16
#define HHPKE_NH 32
static const uint8_t hhpke_basepoint[32]={9};

static bool hhpke_is_zero(const uint8_t *data,size_t length)
{
    uint8_t value=0;
    for(size_t i=0;i<length;i++) value|=(uint8_t)(data[i]);
    return value==0;
}

static bool hhpke_mode_valid(uint8_t mode,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length)
{
    if(mode==HHPKE_MODE_BASE)
    {
        /* RFC 9180: base模式不使用PSK。 */
        return (psk_length==0) && (psk_id_length==0);
    }
    if(mode==HHPKE_MODE_PSK)
    {
        /* RFC 9180: PSK模式必须提供非空PSK。 */
        return (psk!=NULL) && (psk_length>0) && ((psk_id!=NULL)||(psk_id_length==0));
    }
    return false;
}

static void hhpke_store16(uint8_t *out,uint16_t v){out[0]=(uint8_t)(v>>8);out[1]=(uint8_t)v;}
static void hhpke_store24(uint8_t *out,uint32_t v){out[0]=(uint8_t)(v>>16);out[1]=(uint8_t)(v>>8);out[2]=(uint8_t)v;}
static void hhpke_suite_id(uint8_t sid[10],uint16_t kem,uint16_t kdf,uint16_t aead)
{
    memcpy(sid,"HPKE",4);hhpke_store16(sid+4,kem);hhpke_store16(sid+6,kdf);hhpke_store16(sid+8,aead);
}
static bool hhpke_hmac(const uint8_t *key,size_t key_length,const uint8_t *data,size_t length,uint8_t out[32])
{
    hhmac_sha2_sha256_context_t hmac;
    if(hhmac_sha2_sha256_starts(&hmac,key,key_length)!=0) return false;
    if((length>0)&&(hhmac_sha2_sha256_update(&hmac,data,length)!=0)) return false;
    if(hhmac_sha2_sha256_finish(&hmac)!=0) return false;
    memcpy(out,hmac.hash_result,32);
    return true;
}
static bool hhpke_extract(const uint8_t *salt,size_t salt_length,const uint8_t *ikm,size_t ikm_length,uint8_t prk[32])
{
    uint8_t zero[32]={0};
    if(salt==NULL || salt_length==0){salt=zero;salt_length=32;}
    return hhpke_hmac(salt,salt_length,ikm,ikm_length,prk);
}
static bool hhpke_expand(const uint8_t prk[32],const uint8_t *info,size_t info_length,uint8_t *out,size_t out_length)
{
    size_t done=0;uint8_t t[32];size_t t_length=0;uint8_t counter=1;
    while(done<out_length)
    {
        uint8_t block[32+255+1+1];size_t offset=0;
        if(t_length>0){memcpy(block,t,t_length);offset+=t_length;}
        if(info_length>255) return false;
        if(offset+info_length+1>sizeof(block)) return false;
        if(info_length>0){memcpy(block+offset,info,info_length);offset+=info_length;}
        block[offset++]=counter;
        if(!hhpke_hmac(prk,32,block,offset,t)) return false;
        size_t copy=(out_length-done<32)?(out_length-done):32;
        memcpy(out+done,t,copy);done+=copy;t_length=32;counter++;
    }
    return true;
}
static bool hhpke_labeled_extract(const uint8_t *salt,size_t salt_length,const uint8_t *suite,size_t suite_length,const char *label,const uint8_t *ikm,size_t ikm_length,uint8_t out[32])
{
    size_t label_length=strlen(label);uint8_t buffer[7+10+255+512];size_t offset=0;
    memcpy(buffer+offset,"HPKE-v1",7);offset+=7;
    memcpy(buffer+offset,suite,suite_length);offset+=suite_length;
    if(offset+label_length+ikm_length>sizeof(buffer)) return false;
    memcpy(buffer+offset,label,label_length);offset+=label_length;
    if(ikm_length>0){memcpy(buffer+offset,ikm,ikm_length);offset+=ikm_length;}
    return hhpke_extract(salt,salt_length,buffer,offset,out);
}
static bool hhpke_labeled_expand(const uint8_t prk[32],const uint8_t *suite,size_t suite_length,const char *label,const uint8_t *info,size_t info_length,uint8_t *out,size_t out_length)
{
    size_t label_length=strlen(label);uint8_t buffer[2+7+10+255+512];size_t offset=0;
    hhpke_store16(buffer,(uint16_t)out_length);offset=2;
    memcpy(buffer+offset,"HPKE-v1",7);offset+=7;
    memcpy(buffer+offset,suite,suite_length);offset+=suite_length;
    if(offset+label_length+info_length>sizeof(buffer)) return false;
    memcpy(buffer+offset,label,label_length);offset+=label_length;
    if(info_length>0){memcpy(buffer+offset,info,info_length);offset+=info_length;}
    return hhpke_expand(prk,buffer,offset,out,out_length);
}
static bool hhpke_schedule(hhpke_context_t *ctx,uint8_t mode,const uint8_t *shared_secret,size_t shared_length,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,uint16_t aead_id)
{
    uint16_t kdf=HHPKE_KDF_SHA256;uint8_t suite[10];hhpke_suite_id(suite,HHPKE_KEM_X25519,kdf,aead_id);
    uint8_t psk_id_hash[32],info_hash[32],context[1+32+32],secret[32];
    if(!hhpke_labeled_extract(NULL,0,suite,10,"psk_id_hash",psk_id,psk_id_length,psk_id_hash)) return false;
    if(!hhpke_labeled_extract(NULL,0,suite,10,"info_hash",info,info_length,info_hash)) return false;
    context[0]=mode;memcpy(context+1,psk_id_hash,32);memcpy(context+33,info_hash,32);
    if(!hhpke_labeled_extract(shared_secret,shared_length,suite,10,"secret",psk,psk_length,secret)) return false;
    size_t key_length=(aead_id==HHPKE_AEAD_AES128_GCM)?16:32;
    if(!hhpke_labeled_expand(secret,suite,10,"key",context,sizeof(context),ctx->key,key_length)) return false;
    if(!hhpke_labeled_expand(secret,suite,10,"base_nonce",context,sizeof(context),ctx->base_nonce,12)) return false;
    if(!hhpke_labeled_expand(secret,suite,10,"exp",context,sizeof(context),ctx->exporter_secret,32)) return false;
    ctx->mode=mode;ctx->aead_id=aead_id;ctx->sequence=0;ctx->gcm_ready=false;
    if((aead_id==HHPKE_AEAD_AES128_GCM)||(aead_id==HHPKE_AEAD_AES256_GCM))
    {
        if(haes_gcm_set_key(&ctx->gcm,ctx->key,(int)(key_length*8))!=0) return false;
        ctx->gcm_ready=true;
    }
    else if(aead_id!=HHPKE_AEAD_CHACHA20_POLY1305)
    {
        return false;
    }
    return true;
}
static bool hhpke_kem_shared(const uint8_t sk[32],const uint8_t pk[32],uint8_t enc[32],uint8_t shared[32],uint8_t enc_public[32])
{
    if(enc_public!=NULL) hx25519_scalarmult(enc_public,sk,hhpke_basepoint);
    uint8_t dh[32];hx25519_scalarmult(dh,sk,pk);
    if(hhpke_is_zero(dh,sizeof(dh))) return false;
    uint8_t suite[5];memcpy(suite,"KEM",3);hhpke_store16(suite+3,HHPKE_KEM_X25519);
    uint8_t prk[32];if(!hhpke_labeled_extract(NULL,0,suite,5,"eae_prk",dh,32,prk)) return false;
    uint8_t kem_context[64];memcpy(kem_context,(enc_public!=NULL)?enc_public:enc,32);memcpy(kem_context+32,pk,32);
    bool ok=hhpke_labeled_expand(prk,suite,5,"shared_secret",kem_context,64,shared,32);
    return ok;
}
bool hhpke_setup_sender_derand(hhpke_context_t *ctx,uint8_t enc[32],const uint8_t pkR[32],const uint8_t skE[32],uint8_t mode,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,uint16_t aead_id)
{
    if(ctx==NULL||enc==NULL||pkR==NULL||skE==NULL) return false;
    if(!hhpke_mode_valid(mode,psk,psk_length,psk_id,psk_id_length)) return false;
    if((info==NULL)&&(info_length>0)) return false;
    uint8_t shared[32];if(!hhpke_kem_shared(skE,pkR,enc,shared,enc)) return false;
    return hhpke_schedule(ctx,mode,shared,32,psk,psk_length,psk_id,psk_id_length,info,info_length,aead_id);
}
bool hhpke_setup_sender(hhpke_context_t *ctx,uint8_t enc[32],const uint8_t pkR[32],uint8_t mode,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,uint16_t aead_id)
{
    uint8_t sk[32],public_key[32];
    if(!hx25519_keygen(public_key,sk)) return false;
    return hhpke_setup_sender_derand(ctx,enc,pkR,sk,mode,psk,psk_length,psk_id,psk_id_length,info,info_length,aead_id);
}
bool hhpke_setup_receiver(hhpke_context_t *ctx,const uint8_t enc[32],const uint8_t skR[32],uint8_t mode,const uint8_t *psk,size_t psk_length,const uint8_t *psk_id,size_t psk_id_length,const uint8_t *info,size_t info_length,uint16_t aead_id)
{
    if(ctx==NULL||enc==NULL||skR==NULL) return false;
    if(!hhpke_mode_valid(mode,psk,psk_length,psk_id,psk_id_length)) return false;
    if((info==NULL)&&(info_length>0)) return false;
    uint8_t dh[32];hx25519_scalarmult(dh,skR,enc);
    if(hhpke_is_zero(dh,sizeof(dh))) return false;
    uint8_t suite[5];memcpy(suite,"KEM",3);hhpke_store16(suite+3,HHPKE_KEM_X25519);
    uint8_t prk[32];if(!hhpke_labeled_extract(NULL,0,suite,5,"eae_prk",dh,32,prk)) return false;
    uint8_t pkR[32];hx25519_scalarmult(pkR,skR,hhpke_basepoint);
    uint8_t kem_context[64];memcpy(kem_context,enc,32);memcpy(kem_context+32,pkR,32);
    uint8_t shared[32];if(!hhpke_labeled_expand(prk,suite,5,"shared_secret",kem_context,64,shared,32)) return false;
    return hhpke_schedule(ctx,mode,shared,32,psk,psk_length,psk_id,psk_id_length,info,info_length,aead_id);
}
static void hhpke_nonce(const hhpke_context_t *ctx,uint8_t nonce[12])
{
    memcpy(nonce,ctx->base_nonce,12);uint64_t seq=ctx->sequence;
    for(size_t i=0;i<8;i++){nonce[11-i]^=(uint8_t)(seq>>(8*i));}
}
bool hhpke_seal(hhpke_context_t *ctx,const uint8_t *aad,size_t aad_length,const uint8_t *pt,size_t pt_length,uint8_t *ct)
{
    if(ctx==NULL||ct==NULL||((pt==NULL)&&(pt_length>0))) return false;
    static const uint8_t empty[1]={0};
    if(pt==NULL) pt=empty;
    if(aad==NULL) aad=empty;
    uint8_t nonce[12],tag[16];hhpke_nonce(ctx,nonce);
    if(ctx->aead_id==HHPKE_AEAD_CHACHA20_POLY1305)
    {
        if(!hchacha20_poly1305_encrypt(ctx->key,nonce,aad,aad_length,pt,pt_length,ct,tag)) return false;
    }
    else
    {
        if(!ctx->gcm_ready||!haes_gcm_encrypt(&ctx->gcm,nonce,12,aad,aad_length,pt,pt_length,ct,tag)) return false;
    }
    memcpy(ct+pt_length,tag,16);ctx->sequence++;return true;
}
bool hhpke_open(hhpke_context_t *ctx,const uint8_t *aad,size_t aad_length,const uint8_t *ct,size_t ct_length,uint8_t *pt)
{
    if(ctx==NULL||ct==NULL||ct_length<16||((pt==NULL)&&(ct_length>16))) return false;
    static const uint8_t empty[1]={0};
    if(aad==NULL) aad=empty;
    size_t data_length=ct_length-16;uint8_t nonce[12];hhpke_nonce(ctx,nonce);bool ok=false;
    if(ctx->aead_id==HHPKE_AEAD_CHACHA20_POLY1305)
    {
        ok=hchacha20_poly1305_decrypt(ctx->key,nonce,aad,aad_length,ct,data_length,ct+data_length,pt);
    }
    else
    {
        ok=ctx->gcm_ready&&haes_gcm_decrypt(&ctx->gcm,nonce,12,aad,aad_length,ct,data_length,ct+data_length,pt);
    }
    if(ok) ctx->sequence++;
    return ok;
}
void hhpke_cleanup(hhpke_context_t *ctx)
{
    if(ctx!=NULL)
    {
        volatile uint8_t *p=(volatile uint8_t *)ctx;
        for(size_t i=0;i<sizeof(*ctx);i++)
        {
            p[i]=0;
        }
    }
}

bool hhpke_export(const hhpke_context_t *ctx,const uint8_t *exporter_context,size_t exporter_context_length,uint8_t *out,size_t out_length)
{
    if(ctx==NULL||out==NULL) return false;
    if((exporter_context==NULL)&&(exporter_context_length>0)) return false;
    if(out_length>(255*32)) return false;
    uint8_t suite[10];hhpke_suite_id(suite,HHPKE_KEM_X25519,HHPKE_KDF_SHA256,ctx->aead_id);
    return hhpke_labeled_expand(ctx->exporter_secret,suite,10,"sec",exporter_context,exporter_context_length,out,out_length);
}
