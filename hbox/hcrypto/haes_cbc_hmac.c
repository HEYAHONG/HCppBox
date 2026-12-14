/***************************************************************
 * Name:      haes_cbc_hmac.c
 * Purpose:   实现AES-CBC-HMAC TLS记录接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "haes.h"
#include "hhmac.h"
#include "hconstanttime.h"
#include "hsecurezero.h"

/*
 * TLS CBC-HMAC（MAC-then-Encrypt / Encrypt-then-MAC）
 */

static bool haes_cbc_hmac_compute(const haes_cbc_hmac_context_t *ctx,const uint64_t seq,const uint8_t header[HAES_CBC_HMAC_TLS_HEADER_SIZE],const uint8_t *data,const size_t length,uint8_t *mac)
{
    if((ctx==NULL) || (header==NULL) || (mac==NULL) || ((length>0) && (data==NULL)))
    {
        return false;
    }
    uint8_t seq_bytes[8];
    for(size_t i=0; i<8; i++)
    {
        seq_bytes[7-i]=(uint8_t)(seq>>(i*8));
    }
    if(ctx->hash==HAES_CBC_HMAC_SHA1)
    {
        hhmac_sha1_context_t hmac;
        if((hhmac_sha1_starts(&hmac,ctx->mac_key,ctx->mac_key_length)!=0)
                || (hhmac_sha1_update(&hmac,seq_bytes,sizeof(seq_bytes))!=0)
                || (hhmac_sha1_update(&hmac,header,HAES_CBC_HMAC_TLS_HEADER_SIZE)!=0)
                || ((length>0) && (hhmac_sha1_update(&hmac,data,length)!=0))
                || (hhmac_sha1_finish(&hmac)!=0))
        {
            hsecure_zero(&hmac,sizeof(hmac));
            return false;
        }
        memcpy(mac,hmac.hash_result,HAES_CBC_HMAC_SHA1_SIZE);
        hsecure_zero(&hmac,sizeof(hmac));
        return true;
    }
    if(ctx->hash==HAES_CBC_HMAC_SHA256)
    {
        hhmac_sha2_sha256_context_t hmac;
        if((hhmac_sha2_sha256_starts(&hmac,ctx->mac_key,ctx->mac_key_length)!=0)
                || (hhmac_sha2_sha256_update(&hmac,seq_bytes,sizeof(seq_bytes))!=0)
                || (hhmac_sha2_sha256_update(&hmac,header,HAES_CBC_HMAC_TLS_HEADER_SIZE)!=0)
                || ((length>0) && (hhmac_sha2_sha256_update(&hmac,data,length)!=0))
                || (hhmac_sha2_sha256_finish(&hmac)!=0))
        {
            hsecure_zero(&hmac,sizeof(hmac));
            return false;
        }
        memcpy(mac,hmac.hash_result,HAES_CBC_HMAC_SHA256_SIZE);
        hsecure_zero(&hmac,sizeof(hmac));
        return true;
    }
    if(ctx->hash==HAES_CBC_HMAC_SHA512)
    {
        hhmac_sha2_sha512_context_t hmac;
        if((hhmac_sha2_sha512_starts(&hmac,ctx->mac_key,ctx->mac_key_length)!=0)
                || (hhmac_sha2_sha512_update(&hmac,seq_bytes,sizeof(seq_bytes))!=0)
                || (hhmac_sha2_sha512_update(&hmac,header,HAES_CBC_HMAC_TLS_HEADER_SIZE)!=0)
                || ((length>0) && (hhmac_sha2_sha512_update(&hmac,data,length)!=0))
                || (hhmac_sha2_sha512_finish(&hmac)!=0))
        {
            hsecure_zero(&hmac,sizeof(hmac));
            return false;
        }
        memcpy(mac,hmac.hash_result,HAES_CBC_HMAC_SHA512_SIZE);
        hsecure_zero(&hmac,sizeof(hmac));
        return true;
    }
    return false;
}

static int haes_cbc_hmac_set_key_internal(haes_cbc_hmac_context_t *ctx,const uint8_t *key,const int bits,const uint8_t *mac_key,const size_t mac_key_length,const haes_cbc_hmac_hash_t hash)
{
    if((ctx==NULL) || (key==NULL) || (mac_key==NULL) || (mac_key_length==0) || (mac_key_length>HAES_CBC_HMAC_MAX_MAC_KEY_SIZE))
    {
        return -1;
    }
    if((bits!=128) && (bits!=192) && (bits!=256))
    {
        return -1;
    }
    if((hash!=HAES_CBC_HMAC_SHA1) && (hash!=HAES_CBC_HMAC_SHA256) && (hash!=HAES_CBC_HMAC_SHA512))
    {
        return -1;
    }
    if((haes_set_encrypt_key(key,bits,&ctx->enc_key)!=0) || (haes_set_decrypt_key(key,bits,&ctx->dec_key)!=0))
    {
        hsecure_zero(ctx,sizeof(*ctx));
        return -1;
    }
    memcpy(ctx->mac_key,mac_key,mac_key_length);
    ctx->mac_key_length=mac_key_length;
    if(hash==HAES_CBC_HMAC_SHA1)
    {
        ctx->mac_size=HAES_CBC_HMAC_SHA1_SIZE;
    }
    else if(hash==HAES_CBC_HMAC_SHA256)
    {
        ctx->mac_size=HAES_CBC_HMAC_SHA256_SIZE;
    }
    else
    {
        ctx->mac_size=HAES_CBC_HMAC_SHA512_SIZE;
    }
    ctx->bits=bits;
    ctx->hash=hash;
    /*
     * 仅提供Encrypt-then-MAC模式。
     * MAC-then-Encrypt的MAC长度与读取位置依赖填充长度,存在Lucky13类时序泄漏,
     * 因此不再提供,见haes_cbc_hmac_set_encrypt_then_mac。
     */
    ctx->encrypt_then_mac=true;
    return 0;
}

int haes_cbc_hmac_sha1_set_key(haes_cbc_hmac_context_t *ctx,const uint8_t *key,const int bits,const uint8_t *mac_key,const size_t mac_key_length)
{
    return haes_cbc_hmac_set_key_internal(ctx,key,bits,mac_key,mac_key_length,HAES_CBC_HMAC_SHA1);
}

int haes_cbc_hmac_sha256_set_key(haes_cbc_hmac_context_t *ctx,const uint8_t *key,const int bits,const uint8_t *mac_key,const size_t mac_key_length)
{
    return haes_cbc_hmac_set_key_internal(ctx,key,bits,mac_key,mac_key_length,HAES_CBC_HMAC_SHA256);
}

int haes_cbc_hmac_sha512_set_key(haes_cbc_hmac_context_t *ctx,const uint8_t *key,const int bits,const uint8_t *mac_key,const size_t mac_key_length)
{
    return haes_cbc_hmac_set_key_internal(ctx,key,bits,mac_key,mac_key_length,HAES_CBC_HMAC_SHA512);
}

int haes_cbc_hmac_set_encrypt_then_mac(haes_cbc_hmac_context_t *ctx,const bool enable)
{
    if(ctx==NULL)
    {
        return -1;
    }
    /*
     * 仅支持Encrypt-then-MAC。MAC-then-Encrypt已因Lucky13类时序泄漏移除,
     * 请求关闭EtM时失败并保持EtM模式。
     */
    if(!enable)
    {
        ctx->encrypt_then_mac=true;
        return -1;
    }
    ctx->encrypt_then_mac=true;
    return 0;
}

bool haes_cbc_hmac_encrypt(const haes_cbc_hmac_context_t *ctx,const uint8_t iv[HAES_BLOCK_SIZE],const uint64_t seq,const uint8_t header[HAES_CBC_HMAC_TLS_HEADER_SIZE],const uint8_t *in,const size_t length,uint8_t *out,size_t *out_length,const size_t out_size)
{
    if((ctx==NULL) || (iv==NULL) || (header==NULL) || (out==NULL) || (out_length==NULL) || ((length>0) && (in==NULL)))
    {
        return false;
    }
    if((ctx->hash!=HAES_CBC_HMAC_SHA1) && (ctx->hash!=HAES_CBC_HMAC_SHA256) && (ctx->hash!=HAES_CBC_HMAC_SHA512))
    {
        return false;
    }
    /*
     * MAC-then-Encrypt不再提供(见haes_cbc_hmac_set_encrypt_then_mac),
     * 直接拒绝以防御手工构造的上下文。
     */
    if(!ctx->encrypt_then_mac)
    {
        return false;
    }

    const size_t padding=15-(length%HAES_BLOCK_SIZE);
    const size_t payload_length=length+padding+1;
    if(out_size<(HAES_BLOCK_SIZE+payload_length+ctx->mac_size))
    {
        return false;
    }
    memcpy(out,iv,HAES_BLOCK_SIZE);
    uint8_t *payload=out+HAES_BLOCK_SIZE;
    if(length>0)
    {
        memcpy(payload,in,length);
    }
    memset(payload+length,padding,padding+1);
    uint8_t chain[HAES_BLOCK_SIZE];
    memcpy(chain,iv,HAES_BLOCK_SIZE);
    haes_cbc_encrypt(payload,payload,payload_length,&ctx->enc_key,chain,true);
    hsecure_zero(chain,sizeof(chain));

    uint8_t mac[HAES_CBC_HMAC_MAX_MAC_KEY_SIZE];
    if(!haes_cbc_hmac_compute(ctx,seq,header,out,HAES_BLOCK_SIZE+payload_length,mac))
    {
        hsecure_zero(mac,sizeof(mac));
        return false;
    }
    memcpy(out+HAES_BLOCK_SIZE+payload_length,mac,ctx->mac_size);
    hsecure_zero(mac,sizeof(mac));
    *out_length=HAES_BLOCK_SIZE+payload_length+ctx->mac_size;
    return true;
}

/*
 * 解密显式IV||密文||MAC,先验证MAC再解密并检查填充。
 */
bool haes_cbc_hmac_decrypt(const haes_cbc_hmac_context_t *ctx,const uint8_t *in,const size_t length,const uint64_t seq,const uint8_t header[HAES_CBC_HMAC_TLS_HEADER_SIZE],uint8_t *out,size_t *out_length,const size_t out_size)
{
    if((ctx==NULL) || (header==NULL) || (out==NULL) || (out_length==NULL) || (in==NULL))
    {
        return false;
    }
    if((ctx->hash!=HAES_CBC_HMAC_SHA1) && (ctx->hash!=HAES_CBC_HMAC_SHA256) && (ctx->hash!=HAES_CBC_HMAC_SHA512))
    {
        return false;
    }
    /*
     * MAC-then-Encrypt不再提供(见haes_cbc_hmac_set_encrypt_then_mac),
     * 直接拒绝以防御手工构造的上下文。
     */
    if(!ctx->encrypt_then_mac)
    {
        return false;
    }

    if((length<(HAES_BLOCK_SIZE+HAES_BLOCK_SIZE+ctx->mac_size)))
    {
        return false;
    }
    const size_t body_length=length-ctx->mac_size;
    if(((body_length-HAES_BLOCK_SIZE)%HAES_BLOCK_SIZE)!=0)
    {
        return false;
    }
    const size_t ciphertext_length=body_length-HAES_BLOCK_SIZE;
    if(out_size<ciphertext_length)
    {
        return false;
    }

    uint8_t mac[HAES_CBC_HMAC_MAX_MAC_KEY_SIZE];
    bool ok=haes_cbc_hmac_compute(ctx,seq,header,in,body_length,mac);
    ok=ok && (hconstant_time_memcmp(mac,in+body_length,ctx->mac_size)==0);
    if(!ok)
    {
        hsecure_zero(mac,sizeof(mac));
        memset(out,0,ciphertext_length);
        return false;
    }

    uint8_t chain[HAES_BLOCK_SIZE];
    memcpy(chain,in,HAES_BLOCK_SIZE);
    haes_cbc_encrypt(in+HAES_BLOCK_SIZE,out,ciphertext_length,&ctx->dec_key,chain,false);
    hsecure_zero(chain,sizeof(chain));

    const uint8_t padding=out[ciphertext_length-1];
    if(((size_t)padding+1)>ciphertext_length)
    {
        ok=false;
    }
    else
    {
        for(size_t i=0; i<=(size_t)padding; i++)
        {
            if(out[ciphertext_length-1-i]!=padding)
            {
                ok=false;
            }
        }
    }
    if(!ok)
    {
        hsecure_zero(out,ciphertext_length);
        hsecure_zero(mac,sizeof(mac));
        return false;
    }
    hsecure_zero(mac,sizeof(mac));
    *out_length=ciphertext_length-((size_t)padding+1);
    return true;
}
