/*
 * hbox 单元测试
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cstddef>
#include "hbox.h"

struct hrsa_dynamic_keygen_test_storage_t
{
    std::vector<uint8_t> buffer;
    uint8_t *ptr;
    size_t size;
    size_t pad;
    hrsa_dynamic_keygen_test_storage_t():ptr(NULL),size(0),pad(0)
    {
    }
    bool init(size_t needed,size_t align)
    {
        if((needed==0) || (align==0))
        {
            return false;
        }
        buffer.assign(needed+align+1,0xA5);
        uintptr_t base=(uintptr_t)buffer.data();
        size_t mis=base%align;
        pad=(mis==0)?0:(align-mis);
        ptr=&buffer[pad];
        size=needed;
        return true;
    }
    bool canary_ok() const
    {
        if((ptr==NULL) || (buffer.empty()))
        {
            return false;
        }
        for(size_t i=0; i<pad; i++)
        {
            if(buffer[i]!=0xA5)
            {
                return false;
            }
        }
        size_t end=pad+size;
        for(size_t i=end; i<buffer.size(); i++)
        {
            if(buffer[i]!=0xA5)
            {
                return false;
            }
        }
        return true;
    }
    bool region_unchanged(const std::vector<uint8_t> &snapshot) const
    {
        if((ptr==NULL) || (snapshot.size()!=size))
        {
            return false;
        }
        return memcmp(ptr,snapshot.data(),size)==0;
    }
    std::vector<uint8_t> snapshot() const
    {
        if(ptr==NULL)
        {
            return std::vector<uint8_t>();
        }
        return std::vector<uint8_t>(ptr,ptr+size);
    }
};

struct hrsa_dynamic_keygen_test_bignum_t
{
    std::vector<uint8_t> buffer;
    uint8_t *ptr;
    size_t block_size;
    size_t count;
    hrsa_dynamic_keygen_test_bignum_t():ptr(NULL),block_size(0),count(0)
    {
    }
    bool init(size_t bits,size_t blocks_count)
    {
        block_size=huintdynamic_size(bits);
        if((block_size==0) || (blocks_count==0))
        {
            return false;
        }
        size_t align=alignof(std::max_align_t);
        if(block_size>(SIZE_MAX/align))
        {
            return false;
        }
        size_t needed=block_size*blocks_count;
        if(needed>(SIZE_MAX-align))
        {
            return false;
        }
        buffer.assign(needed+align,0);
        uintptr_t base=(uintptr_t)buffer.data();
        size_t mis=base%align;
        size_t pad=(mis==0)?0:(align-mis);
        ptr=&buffer[pad];
        count=blocks_count;
        for(size_t i=0; i<count; i++)
        {
            if(huintdynamic_init(ptr+i*block_size,block_size,bits)==NULL)
            {
                return false;
            }
        }
        return true;
    }
    huintdynamic_t *block(size_t index)
    {
        if((ptr==NULL) || (index>=count))
        {
            return NULL;
        }
        return (huintdynamic_t *)(void *)(ptr+index*block_size);
    }
};

struct hrsa_dynamic_keygen_test_env_t
{
    size_t bits;
    size_t key_bytes;
    size_t align;
    hrsa_dynamic_keygen_test_storage_t ctx_storage;
    hrsa_dynamic_keygen_test_storage_t pub_storage;
    hrsa_dynamic_keygen_test_storage_t priv_storage;
    hrsa_dynamic_keygen_test_storage_t crt_storage;
    hrsa_dynamic_keygen_test_storage_t enc_storage;
    hrsa_dynamic_keygen_test_storage_t crtctx_storage;
    hrsa_keygen_context_t *ctx;
    hrsa_public_key_t *pub;
    hrsa_private_key_t *priv;
    hrsa_private_key_crt_t *crt;
    hrsa_context_t *enc_ctx;
    hrsa_crt_context_t *crt_ctx;
    hrsa_dynamic_keygen_test_env_t():bits(0),key_bytes(0),align(0),ctx(NULL),pub(NULL),priv(NULL),crt(NULL),enc_ctx(NULL),crt_ctx(NULL)
    {
    }
    bool init(size_t bits_)
    {
        bits=bits_;
        key_bytes=hrsa_key_bytes(bits);
        align=alignof(std::max_align_t);
        size_t ctx_size=hrsa_keygen_context_size(bits);
        size_t pub_size=hrsa_public_key_size(bits);
        size_t priv_size=hrsa_private_key_size(bits);
        size_t crt_size=hrsa_private_key_crt_size(bits);
        size_t enc_size=hrsa_context_size(bits);
        size_t crtctx_size=hrsa_crt_context_size_for_bits(bits);
        if((key_bytes==0) || (ctx_size==0) || (pub_size==0) || (priv_size==0) || (crt_size==0) || (enc_size==0) || (crtctx_size==0))
        {
            return false;
        }
        if(!ctx_storage.init(ctx_size,align) || !pub_storage.init(pub_size,align)
                || !priv_storage.init(priv_size,align) || !crt_storage.init(crt_size,align)
                || !enc_storage.init(enc_size,align) || !crtctx_storage.init(crtctx_size,hrsa_crt_context_alignment()))
        {
            return false;
        }
        ctx=hrsa_keygen_context_init(ctx_storage.ptr,ctx_storage.size,bits);
        pub=hrsa_public_key_init(pub_storage.ptr,pub_storage.size,bits);
        priv=hrsa_private_key_init(priv_storage.ptr,priv_storage.size,bits);
        crt=hrsa_private_key_crt_init(crt_storage.ptr,crt_storage.size,bits);
        enc_ctx=hrsa_context_init(enc_storage.ptr,enc_storage.size,bits);
        crt_ctx=hrsa_crt_context_init_for_bits(crtctx_storage.ptr,crtctx_storage.size,bits);
        return (ctx!=NULL) && (pub!=NULL) && (priv!=NULL) && (crt!=NULL) && (enc_ctx!=NULL) && (crt_ctx!=NULL);
    }
    bool reinit_ctx()
    {
        ctx=hrsa_keygen_context_init(ctx_storage.ptr,ctx_storage.size,bits);
        return ctx!=NULL;
    }
    bool canaries_ok() const
    {
        return ctx_storage.canary_ok() && pub_storage.canary_ok() && priv_storage.canary_ok()
               && crt_storage.canary_ok() && enc_storage.canary_ok() && crtctx_storage.canary_ok();
    }
};

static std::vector<uint8_t> hrsa_dynamic_keygen_test_pub_n(const hrsa_public_key_t *key,size_t key_bytes)
{
    std::vector<uint8_t> out(key_bytes,0);
    hrsa_public_key_store_n(out.data(),out.size(),key);
    return out;
}
static std::vector<uint8_t> hrsa_dynamic_keygen_test_pub_e(const hrsa_public_key_t *key,size_t key_bytes)
{
    std::vector<uint8_t> out(key_bytes,0);
    hrsa_public_key_store_e(out.data(),out.size(),key);
    return out;
}
static std::vector<uint8_t> hrsa_dynamic_keygen_test_priv_n(const hrsa_private_key_t *key,size_t key_bytes)
{
    std::vector<uint8_t> out(key_bytes,0);
    hrsa_private_key_store_n(out.data(),out.size(),key);
    return out;
}
static std::vector<uint8_t> hrsa_dynamic_keygen_test_priv_d(const hrsa_private_key_t *key,size_t key_bytes)
{
    std::vector<uint8_t> out(key_bytes,0);
    hrsa_private_key_store_d(out.data(),out.size(),key);
    return out;
}
static std::vector<uint8_t> hrsa_dynamic_keygen_test_crt_field(const hrsa_private_key_crt_t *key,size_t key_bytes,size_t field)
{
    std::vector<uint8_t> out(key_bytes,0);
    switch(field)
    {
    case 0: hrsa_private_key_crt_store_n(out.data(),out.size(),key); break;
    case 1: hrsa_private_key_crt_store_e(out.data(),out.size(),key); break;
    case 2: hrsa_private_key_crt_store_d(out.data(),out.size(),key); break;
    case 3: hrsa_private_key_crt_store_p(out.data(),out.size(),key); break;
    case 4: hrsa_private_key_crt_store_q(out.data(),out.size(),key); break;
    case 5: hrsa_private_key_crt_store_dp(out.data(),out.size(),key); break;
    case 6: hrsa_private_key_crt_store_dq(out.data(),out.size(),key); break;
    case 7: hrsa_private_key_crt_store_qinv(out.data(),out.size(),key); break;
    default: break;
    }
    return out;
}

static bool hrsa_dynamic_keygen_test_is_probable_prime(const huintdynamic_t *number,hrsa_dynamic_keygen_test_bignum_t *scratch)
{
    static const uint32_t bases[]= {2,3,5,7,11,13};
    huintdynamic_t *nm1=scratch->block(0);
    huintdynamic_t *one=scratch->block(1);
    huintdynamic_t *d=scratch->block(2);
    huintdynamic_t *x=scratch->block(3);
    huintdynamic_t *base=scratch->block(4);
    huintdynamic_t *sq=scratch->block(5);
    huintdynamic_t *state0=scratch->block(6);
    huintdynamic_t *state1=scratch->block(7);
    huintdynamic_t *state2=scratch->block(8);
    huintdynamic_t *state3=scratch->block(9);
    huintdynamic_t *mul_state=scratch->block(10);
    huintdynamic_t *rem=scratch->block(11);
    huintdynamic_t *div_state1=scratch->block(12);
    huintdynamic_t *div_state2=scratch->block(13);
    huintdynamic_t *quot=scratch->block(14);
    if((nm1==NULL) || (one==NULL) || (d==NULL) || (x==NULL) || (base==NULL) || (sq==NULL)
            || (state0==NULL) || (state1==NULL) || (state2==NULL) || (state3==NULL)
            || (mul_state==NULL) || (rem==NULL) || (div_state1==NULL) || (div_state2==NULL) || (quot==NULL))
    {
        return false;
    }
    huintdynamic_load_uint32(one,1);
    huintdynamic_sub(nm1,number,one);
    if(huintdynamic_compare(nm1,one)<=0)
    {
        return false;
    }
    size_t s=huintdynamic_ctz(nm1);
    huintdynamic_copy(d,nm1);
    huintdynamic_right_shift(d,d,s);
    for(size_t b=0; b<sizeof(bases)/sizeof(bases[0]); b++)
    {
        huintdynamic_load_uint32(base,bases[b]);
        huintdynamic_power_mod(state0,state1,state2,state3,x,base,d,number);
        if((huintdynamic_compare(x,one)==0) || (huintdynamic_compare(x,nm1)==0))
        {
            continue;
        }
        bool passed=false;
        for(size_t i=1; i<s; i++)
        {
            huintdynamic_mul(mul_state,sq,x,x);
            huintdynamic_div(rem,div_state1,div_state2,quot,sq,number);
            huintdynamic_copy(x,rem);
            if(huintdynamic_compare(x,nm1)==0)
            {
                passed=true;
                break;
            }
            if(huintdynamic_compare(x,one)==0)
            {
                return false;
            }
        }
        if(!passed)
        {
            return false;
        }
    }
    return true;
}

static bool hrsa_dynamic_keygen_test_verify_material(size_t bits,uint32_t expected_e,
        const std::vector<uint8_t> &n,const std::vector<uint8_t> &e,const std::vector<uint8_t> &d,
        const std::vector<uint8_t> &p,const std::vector<uint8_t> &q,const std::vector<uint8_t> &dp,
        const std::vector<uint8_t> &dq,const std::vector<uint8_t> &qinv,bool check_primes)
{
    size_t key_bytes=hrsa_key_bytes(bits);
    if((key_bytes==0) || (n.size()!=key_bytes) || (e.size()!=key_bytes) || (d.size()!=key_bytes)
            || (p.size()!=key_bytes) || (q.size()!=key_bytes) || (dp.size()!=key_bytes)
            || (dq.size()!=key_bytes) || (qinv.size()!=key_bytes))
    {
        return false;
    }
    hrsa_dynamic_keygen_test_bignum_t math;
    hrsa_dynamic_keygen_test_bignum_t scratch;
    if(!math.init(bits,32) || !scratch.init(bits,16))
    {
        return false;
    }
    huintdynamic_t *bp=math.block(0);
    huintdynamic_t *bq=math.block(1);
    huintdynamic_t *bn=math.block(2);
    huintdynamic_t *be=math.block(3);
    huintdynamic_t *bd=math.block(4);
    huintdynamic_t *bdp=math.block(5);
    huintdynamic_t *bdq=math.block(6);
    huintdynamic_t *bqinv=math.block(7);
    huintdynamic_t *pm1=math.block(8);
    huintdynamic_t *qm1=math.block(9);
    huintdynamic_t *phi=math.block(10);
    huintdynamic_t *one=math.block(11);
    huintdynamic_t *n_check=math.block(12);
    huintdynamic_t *ed=math.block(13);
    huintdynamic_t *rem=math.block(15);
    huintdynamic_t *quot=math.block(16);
    huintdynamic_t *sq_tmp=math.block(17);
    huintdynamic_t *rem2=math.block(18);
    huintdynamic_t *quot2=math.block(19);
    huintdynamic_t *expected_e_num=math.block(22);
    huintdynamic_t *mul_state=math.block(24);
    huintdynamic_t *div_state1=math.block(25);
    huintdynamic_t *div_state2=math.block(26);
    bool ok=true;
    huintdynamic_load_be(bp,p.data(),p.size());
    huintdynamic_load_be(bq,q.data(),q.size());
    huintdynamic_load_be(bn,n.data(),n.size());
    huintdynamic_load_be(be,e.data(),e.size());
    huintdynamic_load_be(bd,d.data(),d.size());
    huintdynamic_load_be(bdp,dp.data(),dp.size());
    huintdynamic_load_be(bdq,dq.data(),dq.size());
    huintdynamic_load_be(bqinv,qinv.data(),qinv.size());
    huintdynamic_load_uint32(one,1);
    huintdynamic_load_uint32(expected_e_num,expected_e);
    ok=ok && (huintdynamic_compare(bp,bq)!=0);
    ok=ok && (huintdynamic_compare(be,expected_e_num)==0);
    huintdynamic_sub(pm1,bp,one);
    huintdynamic_sub(qm1,bq,one);
    huintdynamic_mul(mul_state,phi,pm1,qm1);
    /* n=p*q */
    huintdynamic_mul(mul_state,n_check,bp,bq);
    ok=ok && (huintdynamic_compare(n_check,bn)==0);
    /* e*d ≡1 mod phi */
    huintdynamic_mul(mul_state,ed,be,bd);
    huintdynamic_div(rem,div_state1,div_state2,quot,ed,phi);
    ok=ok && (huintdynamic_compare(rem,one)==0);
    /* dp=d mod(p-1), dq=d mod(q-1) */
    huintdynamic_div(rem2,div_state1,div_state2,quot2,bd,pm1);
    ok=ok && (huintdynamic_compare(rem2,bdp)==0);
    huintdynamic_div(rem2,div_state1,div_state2,quot2,bd,qm1);
    ok=ok && (huintdynamic_compare(rem2,bdq)==0);
    /* qinv*q ≡1 mod p */
    huintdynamic_mul(mul_state,sq_tmp,bqinv,bq);
    huintdynamic_div(rem2,div_state1,div_state2,quot2,sq_tmp,bp);
    ok=ok && (huintdynamic_compare(rem2,one)==0);
    if(check_primes)
    {
        ok=ok && hrsa_dynamic_keygen_test_is_probable_prime(bp,&scratch);
        ok=ok && hrsa_dynamic_keygen_test_is_probable_prime(bq,&scratch);
    }
    return ok;
}

static bool hrsa_dynamic_keygen_test_verify_encipher(hrsa_dynamic_keygen_test_env_t *env)
{
    if((env==NULL) || (env->bits==0))
    {
        return false;
    }
    size_t key_bytes=env->key_bytes;
    std::vector<uint8_t> data(key_bytes,0);
    for(size_t i=1; i<key_bytes; i++)
    {
        data[i]=(uint8_t)(i*53U+7U);
    }
    std::vector<uint8_t> cipher(key_bytes,0);
    std::vector<uint8_t> crt_cipher(key_bytes,0);
    std::vector<uint8_t> recovered(key_bytes,0);
    bool ok=true;
    bool enc_ok=hrsa_encipher(env->enc_ctx,cipher.data(),data.data(),env->priv);
    bool dec_ok=hrsa_decipher(env->enc_ctx,recovered.data(),cipher.data(),env->pub);
    bool crt_ok=hrsa_encipher_crt(env->crt_ctx,crt_cipher.data(),data.data(),env->crt);
    ok=ok && enc_ok && dec_ok && crt_ok;
    ok=ok && (recovered==data) && (cipher!=data) && (crt_cipher==cipher);
    return ok;
}

static bool hrsa_dynamic_keygen_test_fixed_1024_compare(hrsa_dynamic_keygen_test_env_t *env)
{
    size_t key_bytes=env->key_bytes;
    std::vector<uint8_t> n=hrsa_dynamic_keygen_test_pub_n(env->pub,key_bytes);
    std::vector<uint8_t> e=hrsa_dynamic_keygen_test_pub_e(env->pub,key_bytes);
    std::vector<uint8_t> d=hrsa_dynamic_keygen_test_priv_d(env->priv,key_bytes);
    std::vector<uint8_t> p=hrsa_dynamic_keygen_test_crt_field(env->crt,key_bytes,3);
    std::vector<uint8_t> q=hrsa_dynamic_keygen_test_crt_field(env->crt,key_bytes,4);
    std::vector<uint8_t> dp=hrsa_dynamic_keygen_test_crt_field(env->crt,key_bytes,5);
    std::vector<uint8_t> dq=hrsa_dynamic_keygen_test_crt_field(env->crt,key_bytes,6);
    std::vector<uint8_t> qinv=hrsa_dynamic_keygen_test_crt_field(env->crt,key_bytes,7);

    hrsa1024_public_key_t fixed_public;
    hrsa1024_private_key_t fixed_private;
    hrsa1024_private_key_crt_t fixed_crt;
    memset(&fixed_public,0,sizeof(fixed_public));
    memset(&fixed_private,0,sizeof(fixed_private));
    memset(&fixed_crt,0,sizeof(fixed_crt));
    hrsa1024_public_key_load_n(&fixed_public,n.data(),n.size());
    hrsa1024_public_key_load_e(&fixed_public,e.data(),e.size());
    hrsa1024_private_key_load_n(&fixed_private,n.data(),n.size());
    hrsa1024_private_key_load_d(&fixed_private,d.data(),d.size());
    huint1024_load_be(&fixed_crt.n,n.data(),n.size());
    huint1024_load_be(&fixed_crt.e,e.data(),e.size());
    huint1024_load_be(&fixed_crt.d,d.data(),d.size());
    huint1024_load_be(&fixed_crt.p,p.data(),p.size());
    huint1024_load_be(&fixed_crt.q,q.data(),q.size());
    huint1024_load_be(&fixed_crt.dp,dp.data(),dp.size());
    huint1024_load_be(&fixed_crt.dq,dq.data(),dq.size());
    huint1024_load_be(&fixed_crt.qinv,qinv.data(),qinv.size());
    bool ok=hrsa1024_public_key_is_ok(&fixed_public)
            && hrsa1024_private_key_is_ok(&fixed_private)
            && hrsa1024_private_key_crt_is_ok(&fixed_crt);

    std::vector<uint8_t> data(key_bytes,0);
    for(size_t i=1; i<key_bytes; i++)
    {
        data[i]=(uint8_t)(i*29U+11U);
    }
    std::vector<uint8_t> dyn_cipher(key_bytes,0);
    std::vector<uint8_t> fixed_cipher(key_bytes,0);
    std::vector<uint8_t> dyn_crt_cipher(key_bytes,0);
    std::vector<uint8_t> fixed_crt_cipher(key_bytes,0);
    std::vector<uint8_t> dyn_recovered(key_bytes,0);
    std::vector<uint8_t> fixed_recovered(key_bytes,0);
    hrsa1024_context_t fixed_ctx;
    memset(&fixed_ctx,0,sizeof(fixed_ctx));
    bool dyn_enc_ok=hrsa_encipher(env->enc_ctx,dyn_cipher.data(),data.data(),env->priv);
    bool fixed_enc_ok=hrsa1024_encipher(&fixed_ctx,fixed_cipher.data(),data.data(),&fixed_private);
    bool dyn_dec_ok=hrsa_decipher(env->enc_ctx,dyn_recovered.data(),dyn_cipher.data(),env->pub);
    bool fixed_dec_ok=hrsa1024_decipher(&fixed_ctx,fixed_recovered.data(),fixed_cipher.data(),&fixed_public);
    bool dyn_crt_ok=hrsa_encipher_crt(env->crt_ctx,dyn_crt_cipher.data(),data.data(),env->crt);
    bool fixed_crt_ok=hrsa1024_encipher_crt(env->crt_ctx,fixed_crt_cipher.data(),data.data(),&fixed_crt);
    ok=ok && dyn_enc_ok && fixed_enc_ok && dyn_dec_ok && fixed_dec_ok && dyn_crt_ok && fixed_crt_ok;
    ok=ok && (dyn_cipher==fixed_cipher) && (dyn_crt_cipher==dyn_cipher)
         && (fixed_crt_cipher==dyn_cipher) && (dyn_recovered==data) && (fixed_recovered==data);
    return ok;
}

static bool hrsa_dynamic_keygen_test_sizes_and_init(void)
{
    bool ok=true;
    ok=ok && (hrsa_keygen_context_size(0)==0);
    ok=ok && (hrsa_keygen_context_size(1)==0);
    ok=ok && (hrsa_keygen_context_size(128)==0);
    ok=ok && (hrsa_keygen_context_size(255)==0);
    ok=ok && (hrsa_keygen_context_size(256)>0);
    ok=ok && (hrsa_keygen_context_size(257)==0);
    ok=ok && (hrsa_keygen_context_size(511)==0);
    ok=ok && (hrsa_keygen_context_size(512)>0);
    ok=ok && (hrsa_keygen_context_size(1024)>hrsa_keygen_context_size(512));
    ok=ok && (hrsa_keygen_context_size(SIZE_MAX)==0);
    ok=ok && (hrsa_keygen_context_size(SIZE_MAX-16)==0);
    ok=ok && (hrsa_keygen_context_size(SIZE_MAX-31)==0);
    ok=ok && (hrsa_keygen_context_init(NULL,0,512)==NULL);

    size_t align=alignof(std::max_align_t);
    size_t size=hrsa_keygen_context_size(512);
    ok=ok && (size>0);
    hrsa_dynamic_keygen_test_storage_t storage;
    ok=ok && storage.init(size,align);
    std::vector<uint8_t> all_sentinel=storage.buffer;
    ok=ok && (hrsa_keygen_context_init(storage.ptr,size-1,512)==NULL);
    ok=ok && (memcmp(storage.buffer.data(),all_sentinel.data(),storage.buffer.size())==0);
    if(align>1)
    {
        ok=ok && (hrsa_keygen_context_init(storage.ptr+1,size,512)==NULL);
        ok=ok && (memcmp(storage.buffer.data(),all_sentinel.data(),storage.buffer.size())==0);
    }
    ok=ok && (hrsa_keygen_context_init(storage.ptr,size,0)==NULL);
    ok=ok && (hrsa_keygen_context_init(storage.ptr,size,240)==NULL);
    ok=ok && (hrsa_keygen_context_init(storage.ptr,size,260)==NULL);
    ok=ok && (memcmp(storage.buffer.data(),all_sentinel.data(),storage.buffer.size())==0);
    hrsa_keygen_context_t *ctx=hrsa_keygen_context_init(storage.ptr,size,512);
    ok=ok && (ctx!=NULL) && storage.canary_ok();
    printf("hcrypto rsa dynamic keygen sizes/init test: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hrsa_dynamic_keygen_test_512(void)
{
    bool ok=true;
    hrsa_dynamic_keygen_test_env_t env;
    if(!env.init(512))
    {
        printf("hcrypto rsa dynamic keygen 512 test: failed(init)\r\n");
        return false;
    }
    ok=ok && env.ctx!=NULL;
    ok=ok && hrsa_keygen(env.ctx,env.pub,env.priv,env.crt);
    ok=ok && env.canaries_ok();
    ok=ok && hrsa_public_key_is_ok(env.pub) && hrsa_private_key_is_ok(env.priv)
         && hrsa_private_key_crt_is_ok(env.crt);

    size_t key_bytes=env.key_bytes;
    std::vector<uint8_t> n=hrsa_dynamic_keygen_test_pub_n(env.pub,key_bytes);
    std::vector<uint8_t> e=hrsa_dynamic_keygen_test_pub_e(env.pub,key_bytes);
    std::vector<uint8_t> d=hrsa_dynamic_keygen_test_priv_d(env.priv,key_bytes);
    std::vector<uint8_t> crt_n=hrsa_dynamic_keygen_test_crt_field(env.crt,key_bytes,0);
    std::vector<uint8_t> crt_e=hrsa_dynamic_keygen_test_crt_field(env.crt,key_bytes,1);
    std::vector<uint8_t> crt_d=hrsa_dynamic_keygen_test_crt_field(env.crt,key_bytes,2);
    std::vector<uint8_t> p=hrsa_dynamic_keygen_test_crt_field(env.crt,key_bytes,3);
    std::vector<uint8_t> q=hrsa_dynamic_keygen_test_crt_field(env.crt,key_bytes,4);
    std::vector<uint8_t> dp=hrsa_dynamic_keygen_test_crt_field(env.crt,key_bytes,5);
    std::vector<uint8_t> dq=hrsa_dynamic_keygen_test_crt_field(env.crt,key_bytes,6);
    std::vector<uint8_t> qinv=hrsa_dynamic_keygen_test_crt_field(env.crt,key_bytes,7);
    ok=ok && (hrsa_dynamic_keygen_test_priv_n(env.priv,key_bytes)==n);
    ok=ok && (crt_n==n) && (crt_e==e) && (crt_d==d);
    /* n 实际位长为 512,能由 hrsa_key_bytes(512) 容纳 */
    ok=ok && (n.size()==key_bytes) && ((n[0]&0x80U)!=0) && ((n[key_bytes-1]&0x01U)!=0);
    size_t prime_bytes=key_bytes/2;
    ok=ok && ((p[key_bytes-prime_bytes]&0xC0U)==0xC0U);
    ok=ok && ((q[key_bytes-prime_bytes]&0xC0U)==0xC0U);
    ok=ok && hrsa_dynamic_keygen_test_verify_material(512,65537,n,e,d,p,q,dp,dq,qinv,true);
    ok=ok && hrsa_dynamic_keygen_test_verify_encipher(&env);

    /* 重复生成应产生不同的n与d(默认指数相同) */
    hrsa_dynamic_keygen_test_env_t env2;
    ok=ok && env2.init(512);
    if(env2.ctx!=NULL)
    {
        ok=ok && hrsa_keygen(env2.ctx,env2.pub,env2.priv,NULL);
        ok=ok && env2.canaries_ok();
        ok=ok && hrsa_public_key_is_ok(env2.pub) && hrsa_private_key_is_ok(env2.priv);
        std::vector<uint8_t> n2=hrsa_dynamic_keygen_test_pub_n(env2.pub,key_bytes);
        std::vector<uint8_t> e2=hrsa_dynamic_keygen_test_pub_e(env2.pub,key_bytes);
        std::vector<uint8_t> d2=hrsa_dynamic_keygen_test_priv_d(env2.priv,key_bytes);
        ok=ok && (n2!=n) && (d2!=d) && (e2==e);
    }

    /* 自定义指数e=3 */
    hrsa_dynamic_keygen_test_env_t env3;
    ok=ok && env3.init(512);
    if(env3.ctx!=NULL)
    {
        ok=ok && hrsa_keygen_with_exponent(env3.ctx,env3.pub,env3.priv,env3.crt,3);
        ok=ok && env3.canaries_ok();
        ok=ok && hrsa_public_key_is_ok(env3.pub) && hrsa_private_key_is_ok(env3.priv)
             && hrsa_private_key_crt_is_ok(env3.crt);
        std::vector<uint8_t> n3=hrsa_dynamic_keygen_test_pub_n(env3.pub,key_bytes);
        std::vector<uint8_t> e3=hrsa_dynamic_keygen_test_pub_e(env3.pub,key_bytes);
        std::vector<uint8_t> d3=hrsa_dynamic_keygen_test_priv_d(env3.priv,key_bytes);
        std::vector<uint8_t> p3=hrsa_dynamic_keygen_test_crt_field(env3.crt,key_bytes,3);
        std::vector<uint8_t> q3=hrsa_dynamic_keygen_test_crt_field(env3.crt,key_bytes,4);
        std::vector<uint8_t> dp3=hrsa_dynamic_keygen_test_crt_field(env3.crt,key_bytes,5);
        std::vector<uint8_t> dq3=hrsa_dynamic_keygen_test_crt_field(env3.crt,key_bytes,6);
        std::vector<uint8_t> qinv3=hrsa_dynamic_keygen_test_crt_field(env3.crt,key_bytes,7);
        std::vector<uint8_t> expected_e(key_bytes,0);
        expected_e[key_bytes-1]=3;
        ok=ok && (e3==expected_e) && (n3!=n) && (d3!=d);
        ok=ok && hrsa_dynamic_keygen_test_verify_material(512,3,n3,e3,d3,p3,q3,dp3,dq3,qinv3,false);
        ok=ok && hrsa_dynamic_keygen_test_verify_encipher(&env3);
    }
    printf("hcrypto rsa dynamic keygen 512 test: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hrsa_dynamic_keygen_test_partial_and_failures(void)
{
    bool ok=true;
    size_t bits=256;
    hrsa_dynamic_keygen_test_env_t env;
    ok=ok && env.init(bits);
    if(env.ctx==NULL)
    {
        printf("hcrypto rsa dynamic keygen partial/failures test: failed(init)\r\n");
        return false;
    }
    size_t key_bytes=env.key_bytes;
    struct
    {
        bool pub;
        bool priv;
        bool crt;
    } combos[]=
    {
        {true,false,false},
        {false,true,false},
        {false,false,true},
        {true,true,false},
        {true,false,true},
        {false,true,true}
    };
    for(size_t i=0; i<sizeof(combos)/sizeof(combos[0]); i++)
    {
        ok=ok && env.reinit_ctx();
        hrsa_public_key_t *pub=combos[i].pub?env.pub:NULL;
        hrsa_private_key_t *priv=combos[i].priv?env.priv:NULL;
        hrsa_private_key_crt_t *crt=combos[i].crt?env.crt:NULL;
        bool gen_ok=hrsa_keygen(env.ctx,pub,priv,crt);
        ok=ok && gen_ok && env.canaries_ok();
        ok=ok && (!combos[i].pub || hrsa_public_key_is_ok(env.pub));
        ok=ok && (!combos[i].priv || hrsa_private_key_is_ok(env.priv));
        ok=ok && (!combos[i].crt || hrsa_private_key_crt_is_ok(env.crt));
        if(gen_ok && combos[i].pub && combos[i].priv)
        {
            ok=ok && (hrsa_dynamic_keygen_test_pub_n(env.pub,key_bytes)==hrsa_dynamic_keygen_test_priv_n(env.priv,key_bytes));
        }
        if(gen_ok && combos[i].pub && combos[i].crt)
        {
            ok=ok && (hrsa_dynamic_keygen_test_pub_n(env.pub,key_bytes)==hrsa_dynamic_keygen_test_crt_field(env.crt,key_bytes,0));
        }
        if(gen_ok && combos[i].priv && combos[i].crt)
        {
            ok=ok && (hrsa_dynamic_keygen_test_priv_d(env.priv,key_bytes)==hrsa_dynamic_keygen_test_crt_field(env.crt,key_bytes,2));
        }
    }

    /* 重新初始化输出对象,便于验证失败调用不写输出 */
    env.pub=hrsa_public_key_init(env.pub_storage.ptr,env.pub_storage.size,bits);
    env.priv=hrsa_private_key_init(env.priv_storage.ptr,env.priv_storage.size,bits);
    env.crt=hrsa_private_key_crt_init(env.crt_storage.ptr,env.crt_storage.size,bits);
    ok=ok && (env.pub!=NULL) && (env.priv!=NULL) && (env.crt!=NULL);

    /* 全NULL输出失败且不改动上下文 */
    ok=ok && env.reinit_ctx();
    std::vector<uint8_t> ctx_before=env.ctx_storage.snapshot();
    ok=ok && !hrsa_keygen(env.ctx,NULL,NULL,NULL);
    ok=ok && env.ctx_storage.region_unchanged(ctx_before) && env.ctx_storage.canary_ok();

    /* 无效输出对象:未初始化缓冲区/错误位数,失败且不写输出 */
    ok=ok && env.reinit_ctx();
    hrsa_dynamic_keygen_test_storage_t uninit_crt;
    ok=ok && uninit_crt.init(hrsa_private_key_crt_size(bits),env.align);
    std::fill(uninit_crt.buffer.begin(),uninit_crt.buffer.end(),0xA5);
    std::vector<uint8_t> uninit_snapshot=uninit_crt.buffer;
    hrsa_private_key_crt_t *invalid_crt=(hrsa_private_key_crt_t *)(void *)uninit_crt.ptr;
    ok=ok && !hrsa_keygen(env.ctx,env.pub,env.priv,invalid_crt);
    ok=ok && !hrsa_public_key_is_ok(env.pub) && !hrsa_private_key_is_ok(env.priv);
    ok=ok && (memcmp(uninit_crt.buffer.data(),uninit_snapshot.data(),uninit_crt.buffer.size())==0);

    hrsa_dynamic_keygen_test_env_t env512;
    ok=ok && env512.init(512);
    if(env512.pub!=NULL)
    {
        std::vector<uint8_t> pub512_before(env512.pub_storage.ptr,env512.pub_storage.ptr+env512.pub_storage.size);
        ok=ok && env.reinit_ctx();
        ok=ok && !hrsa_keygen(env.ctx,env512.pub,NULL,NULL);
        ok=ok && (memcmp(env512.pub_storage.ptr,pub512_before.data(),pub512_before.size())==0);
        ok=ok && env512.pub_storage.canary_ok();
    }
    /* NULL/未初始化/错误类型上下文 */
    std::vector<uint8_t> data(key_bytes,0x11);
    ok=ok && !hrsa_keygen(NULL,env.pub,env.priv,env.crt);
    hrsa_dynamic_keygen_test_storage_t zero_ctx;
    ok=ok && zero_ctx.init(hrsa_keygen_context_size(bits),env.align);
    if(zero_ctx.ptr!=NULL)
    {
        memset(zero_ctx.ptr,0,zero_ctx.size);
        ok=ok && !hrsa_keygen((hrsa_keygen_context_t *)(void *)zero_ctx.ptr,env.pub,env.priv,env.crt);
    }
    if(env512.pub!=NULL)
    {
        ok=ok && !hrsa_keygen((hrsa_keygen_context_t *)(void *)env512.pub_storage.ptr,env.pub,env.priv,env.crt);
    }

    /* 非法指数:0/1/2/4 安全失败且不写输出与上下文 */
    ok=ok && env.reinit_ctx();
    ctx_before=env.ctx_storage.snapshot();
    static const uint32_t bad_exponents[]= {0,1,2,4};
    for(size_t i=0; i<sizeof(bad_exponents)/sizeof(bad_exponents[0]); i++)
    {
        ok=ok && !hrsa_keygen_with_exponent(env.ctx,env.pub,env.priv,env.crt,bad_exponents[i]);
        ok=ok && env.ctx_storage.region_unchanged(ctx_before);
        ok=ok && !hrsa_public_key_is_ok(env.pub) && !hrsa_private_key_is_ok(env.priv)
             && !hrsa_private_key_crt_is_ok(env.crt);
    }
    ok=ok && env.canaries_ok();
    printf("hcrypto rsa dynamic keygen partial/failures test: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hrsa_dynamic_keygen_test_1024(void)
{
    bool ok=true;
    hrsa_dynamic_keygen_test_env_t env;
    ok=ok && env.init(1024);
    if(env.ctx==NULL)
    {
        printf("hcrypto rsa dynamic keygen 1024 test: failed(init)\r\n");
        return false;
    }
    ok=ok && hrsa_keygen(env.ctx,env.pub,env.priv,env.crt);
    ok=ok && env.canaries_ok();
    ok=ok && hrsa_public_key_is_ok(env.pub) && hrsa_private_key_is_ok(env.priv)
         && hrsa_private_key_crt_is_ok(env.crt);
    size_t key_bytes=env.key_bytes;
    std::vector<uint8_t> n=hrsa_dynamic_keygen_test_pub_n(env.pub,key_bytes);
    std::vector<uint8_t> e=hrsa_dynamic_keygen_test_pub_e(env.pub,key_bytes);
    std::vector<uint8_t> d=hrsa_dynamic_keygen_test_priv_d(env.priv,key_bytes);
    std::vector<uint8_t> p=hrsa_dynamic_keygen_test_crt_field(env.crt,key_bytes,3);
    std::vector<uint8_t> q=hrsa_dynamic_keygen_test_crt_field(env.crt,key_bytes,4);
    std::vector<uint8_t> dp=hrsa_dynamic_keygen_test_crt_field(env.crt,key_bytes,5);
    std::vector<uint8_t> dq=hrsa_dynamic_keygen_test_crt_field(env.crt,key_bytes,6);
    std::vector<uint8_t> qinv=hrsa_dynamic_keygen_test_crt_field(env.crt,key_bytes,7);
    ok=ok && ((n[0]&0x80U)!=0);
    ok=ok && hrsa_dynamic_keygen_test_verify_material(1024,65537,n,e,d,p,q,dp,dq,qinv,false);
    ok=ok && hrsa_dynamic_keygen_test_verify_encipher(&env);
    ok=ok && hrsa_dynamic_keygen_test_fixed_1024_compare(&env);
    printf("hcrypto rsa dynamic keygen 1024 test: %s\r\n",ok?"ok":"failed");
    return ok;
}


static bool hrsa_dynamic_keygen_test_fixed_exponent_validation(void)
{
    bool ok=true;
    size_t align=alignof(std::max_align_t);
    hrsa_dynamic_keygen_test_storage_t ctx_storage;
    hrsa_dynamic_keygen_test_storage_t pub_storage;
    hrsa_dynamic_keygen_test_storage_t priv_storage;
    hrsa_dynamic_keygen_test_storage_t crt_storage;
    ok=ok && ctx_storage.init(sizeof(hrsa1024_keygen_context_t),align)
         && pub_storage.init(sizeof(hrsa1024_public_key_t),align)
         && priv_storage.init(sizeof(hrsa1024_private_key_t),align)
         && crt_storage.init(sizeof(hrsa1024_private_key_crt_t),align);
    if((ctx_storage.ptr==NULL) || (pub_storage.ptr==NULL) || (priv_storage.ptr==NULL) || (crt_storage.ptr==NULL))
    {
        return false;
    }
    hrsa1024_keygen_context_t *ctx=(hrsa1024_keygen_context_t *)(void *)ctx_storage.ptr;
    hrsa1024_public_key_t *pub=(hrsa1024_public_key_t *)(void *)pub_storage.ptr;
    hrsa1024_private_key_t *priv=(hrsa1024_private_key_t *)(void *)priv_storage.ptr;
    hrsa1024_private_key_crt_t *crt=(hrsa1024_private_key_crt_t *)(void *)crt_storage.ptr;
    std::vector<uint8_t> ctx_before=ctx_storage.snapshot();
    std::vector<uint8_t> pub_before=pub_storage.snapshot();
    std::vector<uint8_t> priv_before=priv_storage.snapshot();
    std::vector<uint8_t> crt_before=crt_storage.snapshot();
    static const uint32_t bad_exponents[]= {0,1,2,4,6,0xFFFFFFFEU};
    for(size_t i=0; i<sizeof(bad_exponents)/sizeof(bad_exponents[0]); i++)
    {
        ok=ok && !hrsa1024_keygen_with_exponent(ctx,pub,priv,crt,bad_exponents[i]);
        ok=ok && ctx_storage.region_unchanged(ctx_before)
             && pub_storage.region_unchanged(pub_before)
             && priv_storage.region_unchanged(priv_before)
             && crt_storage.region_unchanged(crt_before);
    }
    ok=ok && ctx_storage.canary_ok() && pub_storage.canary_ok()
         && priv_storage.canary_ok() && crt_storage.canary_ok();
    printf("hcrypto rsa dynamic keygen fixed exponent validation test: %s\r\n",ok?"ok":"failed");
    return ok;
}

int hrsa_dynamic_keygen_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=ok && hrsa_dynamic_keygen_test_sizes_and_init();
    ok=ok && hrsa_dynamic_keygen_test_fixed_exponent_validation();
    ok=ok && hrsa_dynamic_keygen_test_partial_and_failures();
    ok=ok && hrsa_dynamic_keygen_test_512();
    const char *slow=getenv("HRSA_DYNAMIC_KEYGEN_TEST_SLOW");
    if((slow!=NULL) && (slow[0]!='\0') && (slow[0]!='0'))
    {
        ok=ok && hrsa_dynamic_keygen_test_1024();
    }
    else
    {
        printf("hcrypto rsa dynamic keygen 1024 test: skipped(set HRSA_DYNAMIC_KEYGEN_TEST_SLOW=1 to run)\r\n");
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hrsa_dynamic_keygen_test(argc,argv);
}
