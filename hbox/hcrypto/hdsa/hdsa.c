/***************************************************************
 * Name:      hdsa.c
 * Purpose:   实现hdsa接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hdsa.h"
#include "../../hdefaults.h"
#include "../hsha.h"
#include "../hsecurezero.h"

size_t hdsa_hash_length(hdsa_hash_algorithm_t hash)
{
    switch(hash)
    {
    case HDSA_HASH_SHA1:
        return 20;
    case HDSA_HASH_SHA224:
        return 28;
    case HDSA_HASH_SHA256:
        return 32;
    case HDSA_HASH_SHA384:
        return 48;
    case HDSA_HASH_SHA512:
        return 64;
    default:
        break;
    }
    return 0;
}

static bool hdsa_digest(hdsa_hash_algorithm_t hash,const uint8_t *input,size_t length,uint8_t *output)
{
    switch(hash)
    {
    case HDSA_HASH_SHA1:
    {
        hsha1_sha_t value;
        if(hsha1_sha(input,length,value)!=0)
        {
            return false;
        }
        memcpy(output,value,sizeof(value));
        return true;
    }
    case HDSA_HASH_SHA224:
    {
        hsha2_sha224_t value;
        if(hsha2_sha224(input,length,value)!=0)
        {
            return false;
        }
        memcpy(output,value,sizeof(value));
        return true;
    }
    case HDSA_HASH_SHA256:
    {
        hsha2_sha256_t value;
        if(hsha2_sha256(input,length,value)!=0)
        {
            return false;
        }
        memcpy(output,value,sizeof(value));
        return true;
    }
    case HDSA_HASH_SHA384:
    {
        hsha2_sha384_t value;
        if(hsha2_sha384(input,length,value)!=0)
        {
            return false;
        }
        memcpy(output,value,sizeof(value));
        return true;
    }
    case HDSA_HASH_SHA512:
    {
        hsha2_sha512_t value;
        if(hsha2_sha512(input,length,value)!=0)
        {
            return false;
        }
        memcpy(output,value,sizeof(value));
        return true;
    }
    default:
        break;
    }
    return false;
}

static void hdsa_mod_add(huint1024_t *r,const huint1024_t *a,const huint1024_t *b,const huint1024_t *modulus)
{
    huint1024_t sum,mod,quot;
    huint1024_add(&sum,a,b);
    huint1024_div_with_stack(&mod,&quot,&sum,modulus);
    huint1024_copy(r,&mod);
}

static void hdsa_mod_mul(huint1024_t *r,const huint1024_t *a,const huint1024_t *b,const huint1024_t *modulus)
{
    huint1024_t product,mod,quot;
    huint1024_mul_with_stack(&product,a,b);
    huint1024_div_with_stack(&mod,&quot,&product,modulus);
    huint1024_copy(r,&mod);
}

static bool hdsa_mod_inv(huint1024_t *r,const huint1024_t *a,const huint1024_t *modulus)
{
    huint1024_t one,exp,t;
    huint1024_load_uint32(&one,1);
    if(huint1024_compare(a,&one)<=0 || huint1024_compare(a,modulus)>=0)
    {
        return false;
    }
    huint1024_sub(&exp,modulus,&one);
    huint1024_sub(&t,&exp,&one);
    huint1024_power_mod_with_stack(r,a,&t,modulus);
    return !huint1024_t_is_zero(r);
}

static bool hdsa_digest_to_z(huint1024_t *z,const uint8_t *digest,size_t digest_length,const huint1024_t *q,size_t q_bits)
{
    if((z==NULL)||(digest==NULL)||(q==NULL)||(digest_length==0)||(digest_length>HDSA_MAX_DIGEST_BYTES))
    {
        return false;
    }
    huint1024_t t,shifted,mod,quot;
    huint1024_load_be(&t,digest,digest_length);
    size_t digest_bits=digest_length*8;
    if(digest_bits>q_bits)
    {
        huint1024_right_shift(&shifted,&t,digest_bits-q_bits);
        huint1024_copy(&t,&shifted);
    }
    huint1024_div_with_stack(&mod,&quot,&t,q);
    huint1024_copy(z,&mod);
    return true;
}

static bool hdsa_random_k(huint1024_t *k,const huint1024_t *q,size_t q_length)
{
    uint8_t buffer[HDSA_MAX_Q_BYTES];
    huint1024_t t,one,q_minus_one,mod,quot;
    if((q_length==0) || (q_length>HDSA_MAX_Q_BYTES))
    {
        return false;
    }
    if(hgetrandom(buffer,q_length,0) != (hgetrandom_ssize_t)q_length)
    {
        hsecure_zero(buffer,sizeof(buffer));
        return false;
    }
    huint1024_load_be(&t,buffer,q_length);
    huint1024_load_uint32(&one,1);
    huint1024_sub(&q_minus_one,q,&one);
    huint1024_div_with_stack(&mod,&quot,&t,&q_minus_one);
    huint1024_add(k,&mod,&one);
    return true;
}

static void hdsa_load_pqg(hdsa_context_t *ctx,const hdsa_key_t *key)
{
    huint6144_load_be(&ctx->p,key->p,key->p_length);
    huint6144_load_be(&ctx->q,key->q,key->q_length);
    huint6144_load_be(&ctx->g,key->g,key->g_length);
}

static void hdsa_set_exp(hdsa_context_t *ctx,const huint1024_t *exp)
{
    huint1024_t value;
    uint8_t buffer[sizeof(huint1024_t)];
    huint1024_copy(&value,exp);
    huint1024_store_be(&value,buffer,sizeof(buffer));
    huint6144_load_be(&ctx->exp,buffer,sizeof(buffer));
}

static void hdsa_power_mod_p(hdsa_context_t *ctx,huint6144_t *dst,const huint6144_t *base,const huint1024_t *exp)
{
    hdsa_set_exp(ctx,exp);
    huint6144_power_mod(&ctx->state[0],&ctx->state[1],&ctx->state[2],&ctx->state[3],dst,base,&ctx->exp,&ctx->p);
}

static bool hdsa_key_check(const hdsa_key_t *key,bool need_private)
{
    if((key==NULL) || (key->p_length==0) || (key->p_length>HDSA_MAX_P_BYTES)
            || (key->q_length==0) || (key->q_length>HDSA_MAX_Q_BYTES)
            || (key->g_length==0) || (key->g_length>HDSA_MAX_P_BYTES))
    {
        return false;
    }
    if(need_private)
    {
        if((key->x_length==0) || (key->x_length>HDSA_MAX_Q_BYTES))
        {
            return false;
        }
    }
    else if((key->y_length==0) || (key->y_length>HDSA_MAX_P_BYTES))
    {
        return false;
    }
    return true;
}

static bool hdsa_sign_internal(hdsa_context_t *ctx,const hdsa_key_t *key,const uint8_t *digest,size_t digest_length,uint8_t *signature,size_t *signature_length,size_t signature_capacity)
{
    huint1024_t q,one,z,k,w,x,r,s,xr,sum;
    uint8_t buffer[HDSA_MAX_Q_BYTES];
    bool result=false;

    if((ctx==NULL) || !hdsa_key_check(key,true) || (digest==NULL) || (signature==NULL) || (signature_length==NULL))
    {
        return false;
    }
    size_t signature_size=key->q_length*2;
    size_t clear_length=(signature_capacity<signature_size)?signature_capacity:signature_size;
    if((key->q_length>HDSA_MAX_Q_BYTES) || (digest_length==0) || (digest_length>HDSA_MAX_DIGEST_BYTES) || (signature_capacity<signature_size))
    {
        hsecure_zero(signature,clear_length);
        *signature_length=0;
        return false;
    }

    huint1024_load_be(&q,key->q,key->q_length);
    huint1024_load_uint32(&one,1);
    if(huint1024_compare(&q,&one)<=0)
    {
        return false;
    }
    huint1024_load_be(&x,key->x,key->x_length);
    if(huint1024_t_is_zero(&x) || (huint1024_compare(&q,&x)<=0))
    {
        goto cleanup;
    }
    if(!hdsa_digest_to_z(&z,digest,digest_length,&q,key->q_length*8))
    {
        hsecure_zero(signature,clear_length);
        *signature_length=0;
        goto cleanup;
    }
    hdsa_load_pqg(ctx,key);

    for(size_t retry=0; retry<16; retry++)
    {
        if(!hdsa_random_k(&k,&q,key->q_length))
        {
            hsecure_zero(signature,clear_length);
            *signature_length=0;
            goto cleanup;
        }
        if(huint1024_t_is_zero(&k))
        {
            continue;
        }

        hdsa_power_mod_p(ctx,&ctx->t1,&ctx->g,&k);

        huint6144_div(&ctx->t3,&ctx->state[0],&ctx->state[1],&ctx->t4,&ctx->t1,&ctx->q);
        huint6144_store_be(&ctx->t3,buffer,key->q_length);
        huint1024_load_be(&r,buffer,key->q_length);
        if(huint1024_t_is_zero(&r))
        {
            continue;
        }

        if(!hdsa_mod_inv(&w,&k,&q))
        {
            continue;
        }
        hdsa_mod_mul(&xr,&x,&r,&q);
        hdsa_mod_add(&sum,&z,&xr,&q);
        hdsa_mod_mul(&s,&w,&sum,&q);
        if(huint1024_t_is_zero(&s))
        {
            continue;
        }

        huint1024_store_be(&r,signature,key->q_length);
        huint1024_store_be(&s,&signature[key->q_length],key->q_length);
        *signature_length=key->q_length*2;
        result=true;
        break;
    }
cleanup:
    if(!result && (signature!=NULL))
    {
        hsecure_zero(signature,clear_length);
        *signature_length=0;
    }
    hsecure_zero(&q,sizeof(q));
    hsecure_zero(&one,sizeof(one));
    hsecure_zero(&z,sizeof(z));
    hsecure_zero(&k,sizeof(k));
    hsecure_zero(&w,sizeof(w));
    hsecure_zero(&x,sizeof(x));
    hsecure_zero(&r,sizeof(r));
    hsecure_zero(&s,sizeof(s));
    hsecure_zero(&xr,sizeof(xr));
    hsecure_zero(&sum,sizeof(sum));
    hsecure_zero(buffer,sizeof(buffer));
    return result;
}

bool hdsa_sign(hdsa_context_t *ctx,const hdsa_key_t *key,const uint8_t *digest,size_t digest_length,uint8_t *signature,size_t *signature_length)
{
    return hdsa_sign_internal(ctx,key,digest,digest_length,signature,signature_length,HDSA_SIGNATURE_SIZE);
}

bool hdsa_sign_ex(hdsa_context_t *ctx,const hdsa_key_t *key,const uint8_t *digest,size_t digest_length,uint8_t *signature,size_t *signature_length)
{
    if(signature_length==NULL)
    {
        return false;
    }
    size_t signature_capacity=*signature_length;
    return hdsa_sign_internal(ctx,key,digest,digest_length,signature,signature_length,signature_capacity);
}

bool hdsa_verify(hdsa_context_t *ctx,const hdsa_key_t *key,const uint8_t *digest,size_t digest_length,const uint8_t *signature,size_t signature_length)
{
    huint1024_t q,one,z,r,s,w,u1,u2;

    if((ctx==NULL) || !hdsa_key_check(key,false) || (digest==NULL) || (signature==NULL)
            || (digest_length==0) || (digest_length>HDSA_MAX_DIGEST_BYTES))
    {
        return false;
    }
    if(signature_length != key->q_length*2)
    {
        return false;
    }

    huint1024_load_be(&q,key->q,key->q_length);
    huint1024_load_uint32(&one,1);
    if(huint1024_compare(&q,&one)<=0)
    {
        return false;
    }

    huint1024_load_be(&r,signature,key->q_length);
    huint1024_load_be(&s,&signature[key->q_length],key->q_length);
    if(huint1024_t_is_zero(&r) || huint1024_t_is_zero(&s)
            || huint1024_compare(&r,&q)>=0 || huint1024_compare(&s,&q)>=0)
    {
        return false;
    }

    if(!hdsa_mod_inv(&w,&s,&q))
    {
        return false;
    }
    if(!hdsa_digest_to_z(&z,digest,digest_length,&q,key->q_length*8))
    {
        return false;
    }
    hdsa_mod_mul(&u1,&z,&w,&q);
    hdsa_mod_mul(&u2,&r,&w,&q);

    hdsa_load_pqg(ctx,key);
    hdsa_power_mod_p(ctx,&ctx->t1,&ctx->g,&u1);
    huint6144_load_be(&ctx->t2,key->y,key->y_length);
    hdsa_power_mod_p(ctx,&ctx->t3,&ctx->t2,&u2);

    huint6144_mul(&ctx->state[0],&ctx->exp,&ctx->t1,&ctx->t3);
    huint6144_div(&ctx->t4,&ctx->state[0],&ctx->state[1],&ctx->t2,&ctx->exp,&ctx->p);
    huint6144_div(&ctx->t1,&ctx->state[0],&ctx->state[1],&ctx->t2,&ctx->t4,&ctx->q);

    uint8_t buffer[HDSA_MAX_Q_BYTES];
    huint6144_store_be(&ctx->t1,buffer,key->q_length);
    huint1024_load_be(&u1,buffer,key->q_length);
    return huint1024_compare(&u1,&r)==0;
}

bool hdsa_sign_message(hdsa_context_t *ctx,hdsa_hash_algorithm_t hash,const hdsa_key_t *key,const uint8_t *message,size_t message_length,uint8_t *signature,size_t *signature_length)
{
    uint8_t digest[64];
    if(!hdsa_digest(hash,message,message_length,digest))
    {
        return false;
    }
    return hdsa_sign(ctx,key,digest,hdsa_hash_length(hash),signature,signature_length);
}

bool hdsa_sign_message_ex(hdsa_context_t *ctx,hdsa_hash_algorithm_t hash,const hdsa_key_t *key,const uint8_t *message,size_t message_length,uint8_t *signature,size_t *signature_length)
{
    uint8_t digest[64];
    if(!hdsa_digest(hash,message,message_length,digest))
    {
        return false;
    }
    return hdsa_sign_ex(ctx,key,digest,hdsa_hash_length(hash),signature,signature_length);
}

bool hdsa_verify_message(hdsa_context_t *ctx,hdsa_hash_algorithm_t hash,const hdsa_key_t *key,const uint8_t *message,size_t message_length,const uint8_t *signature,size_t signature_length)
{
    uint8_t digest[64];
    if(!hdsa_digest(hash,message,message_length,digest))
    {
        return false;
    }
    return hdsa_verify(ctx,key,digest,hdsa_hash_length(hash),signature,signature_length);
}

static size_t hdsa_der_integer_length(const uint8_t *value,size_t length)
{
    while((length>0) && (value[0]==0))
    {
        value++;
        length--;
    }
    if(length==0)
    {
        return 1;
    }
    return length+((value[0]&0x80)?1:0);
}

static size_t hdsa_der_write_integer(uint8_t *der,const uint8_t *value,size_t length)
{
    while((length>0) && (value[0]==0))
    {
        value++;
        length--;
    }
    uint8_t *start=der;
    *der++=0x02;
    if(length==0)
    {
        *der++=0x01;
        *der++=0x00;
        return (size_t)(der-start);
    }
    size_t need_zero=(value[0]&0x80)?1:0;
    *der++=(uint8_t)(length+need_zero);
    if(need_zero)
    {
        *der++=0x00;
    }
    memcpy(der,value,length);
    return (size_t)((der+length)-start);
}

bool hdsa_signature_to_der(const uint8_t *signature,size_t signature_length,uint8_t *der,size_t *der_length)
{
    if((signature==NULL) || (der==NULL) || (der_length==NULL) || (signature_length==0) || ((signature_length%2)!=0))
    {
        return false;
    }
    size_t q_length=signature_length/2;
    size_t r_length=hdsa_der_integer_length(signature,q_length);
    size_t s_length=hdsa_der_integer_length(&signature[q_length],q_length);
    size_t content_length=2+r_length+2+s_length;
    size_t header_length=0;
    if(content_length<128)
    {
        header_length=2;
    }
    else if(content_length<256)
    {
        header_length=3;
    }
    else if(content_length<65536)
    {
        header_length=4;
    }
    else
    {
        return false;
    }
    if(*der_length < content_length+header_length)
    {
        return false;
    }
    uint8_t *start=der;
    *der++=0x30;
    if(header_length==2)
    {
        *der++=(uint8_t)content_length;
    }
    else if(header_length==3)
    {
        *der++=0x81;
        *der++=(uint8_t)content_length;
    }
    else
    {
        *der++=0x82;
        *der++=(uint8_t)(content_length>>8);
        *der++=(uint8_t)content_length;
    }
    der+=hdsa_der_write_integer(der,signature,q_length);
    der+=hdsa_der_write_integer(der,&signature[q_length],q_length);
    *der_length=(size_t)(der-start);
    return true;
}

bool hdsa_signature_from_der(const uint8_t *der,size_t der_length,uint8_t *signature,size_t *signature_length)
{
    if((der==NULL) || (signature==NULL) || (signature_length==NULL) || ((*signature_length%2)!=0))
    {
        return false;
    }
    size_t q_length=*signature_length/2;
    if((q_length==0) || (q_length>HDSA_MAX_Q_BYTES) || (der_length<2) || (der[0]!=0x30))
    {
        return false;
    }
    size_t content_length=der[1];
    size_t offset=2;
    if(content_length&0x80)
    {
        size_t count=content_length&0x7F;
        if((count==0) || (count>4) || (der_length<(2+count)))
        {
            return false;
        }
        content_length=0;
        for(size_t i=0; i<count; i++)
        {
            content_length=(content_length<<8)|der[2+i];
        }
        offset+=count;
    }
    if((content_length>der_length-offset))
    {
        return false;
    }
    size_t content_end=offset+content_length;
    if(content_end!=der_length)
    {
        /* 拒绝SEQUENCE之后的尾随数据 */
        return false;
    }

    memset(signature,0,*signature_length);
    for(size_t index=0; index<2; index++)
    {
        if((offset+2)>content_end)
        {
            return false;
        }
        if(der[offset]!=0x02)
        {
            return false;
        }
        size_t length=der[offset+1];
        offset+=2;
        if((length==0) || ((length&0x80)!=0))
        {
            return false;
        }
        if((length>content_end-offset))
        {
            return false;
        }
        const uint8_t *value=&der[offset];
        size_t value_length=length;
        while((value_length>0) && (value[0]==0))
        {
            value++;
            value_length--;
        }
        if(value_length>q_length)
        {
            return false;
        }
        memcpy(&signature[index*q_length+q_length-value_length],value,value_length);
        offset+=length;
    }
    return offset==content_end;
}

size_t hdsa_context_size(void)
{
    return sizeof(hdsa_context_t);
}

size_t hdsa_context_alignment(void)
{
    return _Alignof(hdsa_context_t);
}

hdsa_context_t *hdsa_context_init(void *buffer,size_t buffer_size)
{
    if((buffer==NULL) || (buffer_size<sizeof(hdsa_context_t)))
    {
        return NULL;
    }
    if(((uintptr_t)buffer)%_Alignof(hdsa_context_t)!=0)
    {
        return NULL;
    }
    hdsa_context_t *ctx=(hdsa_context_t *)buffer;
    memset(ctx,0,sizeof(*ctx));
    return ctx;
}

void hdsa_context_deinit(hdsa_context_t *ctx)
{
    if(ctx!=NULL)
    {
        memset(ctx,0,sizeof(*ctx));
    }
}

hdsa_context_t *hdsa_context_create(void)
{
    void *buffer=hmalloc(sizeof(hdsa_context_t));
    if(buffer==NULL)
    {
        return NULL;
    }
    hdsa_context_t *ctx=hdsa_context_init(buffer,sizeof(hdsa_context_t));
    if(ctx==NULL)
    {
        hfree(buffer);
    }
    return ctx;
}

void hdsa_context_destroy(hdsa_context_t *ctx)
{
    if(ctx!=NULL)
    {
        hdsa_context_deinit(ctx);
        hfree(ctx);
    }
}
