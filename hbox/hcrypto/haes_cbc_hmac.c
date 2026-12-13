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
    ctx->encrypt_then_mac=(hash==HAES_CBC_HMAC_SHA512);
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

void haes_cbc_hmac_set_encrypt_then_mac(haes_cbc_hmac_context_t *ctx,const bool enable)
{
    if(ctx!=NULL)
    {
        /*
         * SHA512变体仅提供EtM模式。
         */
        ctx->encrypt_then_mac=enable || (ctx->hash==HAES_CBC_HMAC_SHA512);
    }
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
    if((ctx->hash==HAES_CBC_HMAC_SHA512) && !ctx->encrypt_then_mac)
    {
        return false;
    }

    if(!ctx->encrypt_then_mac)
    {
        uint8_t mac[HAES_CBC_HMAC_MAX_MAC_KEY_SIZE];
        if(!haes_cbc_hmac_compute(ctx,seq,header,in,length,mac))
        {
            hsecure_zero(mac,sizeof(mac));
            return false;
        }
        const size_t padding=15-((length+ctx->mac_size)%HAES_BLOCK_SIZE);
        const size_t payload_length=length+ctx->mac_size+padding+1;
        if(out_size<(HAES_BLOCK_SIZE+payload_length))
        {
            hsecure_zero(mac,sizeof(mac));
            return false;
        }
        memcpy(out,iv,HAES_BLOCK_SIZE);
        uint8_t *payload=out+HAES_BLOCK_SIZE;
        if(length>0)
        {
            memcpy(payload,in,length);
        }
        memcpy(payload+length,mac,ctx->mac_size);
        memset(payload+length+ctx->mac_size,padding,padding+1);
        uint8_t chain[HAES_BLOCK_SIZE];
        memcpy(chain,iv,HAES_BLOCK_SIZE);
        haes_cbc_encrypt(payload,payload,payload_length,&ctx->enc_key,chain,true);
        hsecure_zero(chain,sizeof(chain));
        hsecure_zero(mac,sizeof(mac));
        *out_length=HAES_BLOCK_SIZE+payload_length;
        return true;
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
 * 常量时间检查MAC-then-Encrypt的TLS CBC填充。
 * 对全部256种候选填充长度统一扫描，不因填充是否有效提前返回；
 * 无效填充时content_length为0，调用方仍需计算MAC并统一返回。
 */
static bool haes_cbc_hmac_mte_unpad(const uint8_t *payload,const size_t total_length,const size_t mac_size,size_t *content_length)
{
    if((payload==NULL) || (content_length==NULL) || (total_length==0))
    {
        return false;
    }
    const uint32_t padding=payload[total_length-1];
    uint32_t mismatch=0;
    for(size_t i=0; i<256; i++)
    {
        /* i<total_length为公开信息,避免越界读取 */
        uint32_t in_range=(uint32_t)(i<total_length);
        uint8_t byte=in_range?payload[total_length-1-i]:0;
        /* i<=padding时use为1,否则为0(不使用分支) */
        uint32_t use=((uint32_t)i-(uint32_t)padding-1)>>31;
        use&=in_range;
        uint8_t mask=(uint8_t)(0u-(uint8_t)use);
        mismatch|=(uint8_t)((byte^(uint8_t)padding)&mask);
    }
    uint32_t length_ok=(uint32_t)(((size_t)padding+1+mac_size)<=total_length);
    uint32_t ok=length_ok & (uint32_t)(mismatch==0);
    *content_length=(total_length-mac_size-((size_t)padding+1)) & (size_t)(0u-(size_t)ok);
    return ok!=0;
}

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
    if((ctx->hash==HAES_CBC_HMAC_SHA512) && !ctx->encrypt_then_mac)
    {
        return false;
    }

    if(!ctx->encrypt_then_mac)
    {
        if((length<(HAES_BLOCK_SIZE+HAES_BLOCK_SIZE)) || (((length-HAES_BLOCK_SIZE)%HAES_BLOCK_SIZE)!=0))
        {
            return false;
        }
        const size_t total_length=length-HAES_BLOCK_SIZE;
        if(out_size<total_length)
        {
            return false;
        }
        uint8_t chain[HAES_BLOCK_SIZE];
        memcpy(chain,in,HAES_BLOCK_SIZE);
        haes_cbc_encrypt(in+HAES_BLOCK_SIZE,out,total_length,&ctx->dec_key,chain,false);
        hsecure_zero(chain,sizeof(chain));

        size_t content_length=0;
        bool padding_ok=haes_cbc_hmac_mte_unpad(out,total_length,ctx->mac_size,&content_length);
        uint8_t mac[HAES_CBC_HMAC_MAX_MAC_KEY_SIZE];
        memset(mac,0,sizeof(mac));
        bool mac_ok=haes_cbc_hmac_compute(ctx,seq,header,out,content_length,mac);
        uint8_t received_mac[HAES_CBC_HMAC_MAX_MAC_KEY_SIZE];
        if(ctx->mac_size<=total_length)
        {
            memcpy(received_mac,out+content_length,ctx->mac_size);
        }
        else
        {
            memset(received_mac,0,sizeof(received_mac));
        }
        bool ok=(padding_ok & mac_ok & (hconstant_time_memcmp(mac,received_mac,ctx->mac_size)==0));
        hsecure_zero(received_mac,sizeof(received_mac));
        if(!ok)
        {
            hsecure_zero(out,total_length);
            hsecure_zero(mac,sizeof(mac));
            return false;
        }
        hsecure_zero(mac,sizeof(mac));
        *out_length=content_length;
        return true;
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
