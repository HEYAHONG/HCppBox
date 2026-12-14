/***************************************************************
 * Name:      hed25519_edsign.c
 * Purpose:   实现hed25519_edsign接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-08-19
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hed25519_edsign.h"
#include "../../hsecurezero.h"

#define HED25519_EXPANDED_SIZE      (64)

static const hed25519_fprime_t hed25519_ed25519_order=
{
    0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58,
    0xd6, 0x9c, 0xf7, 0xa2, 0xde, 0xf9, 0xde, 0x14,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10
};

/*
 * 校验S为规范标量：S < L（L为群阶，按小端字节序存储）。
 */
static bool hed25519_edsign_scalar_is_canonical(const uint8_t *s)
{
    for(size_t i=32; i>0; i--)
    {
        if(s[i-1]<hed25519_ed25519_order[i-1])
        {
            return true;
        }
        if(s[i-1]>hed25519_ed25519_order[i-1])
        {
            return false;
        }
    }
    return false;
}

static void hed25519_expand_key(hed25519_sha512_config_t  *cfg,uint8_t *expanded, const uint8_t *secret)
{
    hed25519_sha512_context_t s;

    hed25519_sha512_starts(cfg,&s);
    hed25519_sha512_update(cfg,&s, secret, HED25519_EDSIGN_SECRET_KEY_SIZE);
    hed25519_sha512_finish(cfg,&s, expanded);

    hed25519_ed25519_prepare(expanded);
}

static uint8_t hed25519_upp(hed25519_ed25519_pt_t *p, const uint8_t *packed)
{
    uint8_t x[HED25519_FPRIME_SIZE];
    uint8_t y[HED25519_FPRIME_SIZE];
    uint8_t ok = hed25519_ed25519_try_unpack(x, y, packed);

    hed25519_ed25519_project(p, x, y);
    return ok;
}

static void hed25519_pp(uint8_t *packed, const hed25519_ed25519_pt_t *p)
{
    uint8_t x[HED25519_FPRIME_SIZE];
    uint8_t y[HED25519_FPRIME_SIZE];

    hed25519_ed25519_unproject(x, y, p);
    hed25519_ed25519_pack(packed, x, y);
}

static void hed25519_sm_pack(uint8_t *r, const uint8_t *k)
{
    hed25519_ed25519_pt_t p;

    hed25519_ed25519_smult(&p, &hed25519_ed25519_base, k);
    hed25519_pp(r, &p);
}

bool hed25519_edsign_sec_generate_ex(hed25519_edsign_secret_key_t secret)
{
    if(secret==NULL)
    {
        return false;
    }
    return hed25519_rand_bytes(secret,sizeof(hed25519_edsign_secret_key_t));
}

void hed25519_edsign_sec_generate(hed25519_edsign_secret_key_t secret)
{
    (void)hed25519_edsign_sec_generate_ex(secret);
}

void hed25519_edsign_sec_to_pub(hed25519_sha512_config_t  *cfg,hed25519_edsign_public_key_t pub, const hed25519_edsign_public_key_t secret)
{
    uint8_t expanded[HED25519_EXPANDED_SIZE];

    hed25519_expand_key(cfg,expanded, secret);
    hed25519_sm_pack(pub, expanded);
    hsecure_zero(expanded,sizeof(expanded));
}

static void hed25519_save_hash(hed25519_sha512_config_t  *cfg,hed25519_sha512_context_t *s, uint8_t *out)
{
    hed25519_sha512_t sha512= {0};
    hed25519_sha512_finish(cfg,s,sha512);
    hed25519_fprime_from_bytes(out, sha512, sizeof(hed25519_sha512_t), hed25519_ed25519_order);
}

static void hed25519_generate_k(hed25519_sha512_config_t  *cfg,uint8_t *k, const uint8_t *kgen_key,const uint8_t *dom2,size_t dom2_len,const uint8_t *message, size_t len)
{
    hed25519_sha512_context_t s;

    hed25519_sha512_starts(cfg,&s);
    if(dom2_len>0)
    {
        hed25519_sha512_update(cfg,&s, dom2, dom2_len);
    }
    hed25519_sha512_update(cfg,&s, kgen_key, 32);
    if(len>0)
    {
        hed25519_sha512_update(cfg,&s, message, len);
    }
    hed25519_save_hash(cfg,&s, k);
}

static void hed25519_hash_message(hed25519_sha512_config_t  *cfg,uint8_t *z,const uint8_t *dom2,size_t dom2_len,const uint8_t *r, const uint8_t *a,const uint8_t *m, size_t len)
{
    hed25519_sha512_context_t s;

    hed25519_sha512_starts(cfg,&s);
    if(dom2_len>0)
    {
        hed25519_sha512_update(cfg,&s, dom2, dom2_len);
    }
    hed25519_sha512_update(cfg,&s, r, 32);
    hed25519_sha512_update(cfg,&s, a, 32);
    if(len>0)
    {
        hed25519_sha512_update(cfg,&s, m, len);
    }
    hed25519_save_hash(cfg,&s, z);
}

/*
 * 构造dom2前缀："SigEd25519 no Ed25519 collisions" || phflag || context长度 || context。
 */
static size_t hed25519_dom2(uint8_t *dom2,uint8_t phflag,const uint8_t *context,size_t context_len)
{
    static const uint8_t tag[32]=
    {
        'S','i','g','E','d','2','5','5','1','9',' ','n','o',' ','E',
        'd','2','5','5','1','9',' ','c','o','l','l','i','s','i','o','n','s'
    };
    memcpy(dom2,tag,sizeof(tag));
    dom2[sizeof(tag)]=phflag;
    dom2[sizeof(tag)+1]=(uint8_t)context_len;
    if(context_len>0)
    {
        memcpy(&dom2[sizeof(tag)+2],context,context_len);
    }
    return sizeof(tag)+2+context_len;
}

/*
 * EdDSA变体。dom2的使用由变体决定（RFC 8032 §5.1）：
 * 纯Ed25519不使用dom2；Ed25519ctx与Ed25519ph始终使用dom2，
 * 与context是否为空无关。
 */
typedef enum hed25519_edsign_variant
{
    HED25519_EDSIGN_VARIANT_PURE = 0,   /* 纯Ed25519，无dom2 */
    HED25519_EDSIGN_VARIANT_CTX,        /* Ed25519ctx，dom2(0, context) */
    HED25519_EDSIGN_VARIANT_PH          /* Ed25519ph，dom2(1, context)并对消息预哈希 */
} hed25519_edsign_variant_t;

/*
 * Ed25519ctx/Ed25519ph签名核心。
 * variant决定dom2是否使用：Ed25519ctx/Ed25519ph始终使用dom2，纯Ed25519不使用；
 * Ed25519ph另外对消息做SHA-512预哈希。
 */
static bool hed25519_edsign_sign_ex(hed25519_edsign_signature_t signature,hed25519_sha512_config_t  *cfg,const hed25519_edsign_public_key_t pub,const hed25519_edsign_secret_key_t secret,const void *message,size_t len,hed25519_edsign_variant_t variant,const uint8_t *context,size_t context_len)
{
    uint8_t expanded[HED25519_EXPANDED_SIZE];
    uint8_t e[HED25519_FPRIME_SIZE];
    uint8_t s[HED25519_FPRIME_SIZE];
    uint8_t k[HED25519_FPRIME_SIZE];
    uint8_t z[HED25519_FPRIME_SIZE];
    uint8_t dom2[34+HED25519_EDSIGN_CONTEXT_MAX_SIZE];
    uint8_t prehash[sizeof(hed25519_sha512_t)];
    const uint8_t *m=(const uint8_t *)message;
    size_t mlen=len;
    size_t dom2_len=0;
    uint8_t phflag=(variant==HED25519_EDSIGN_VARIANT_PH)?1:0;
    bool use_dom2=(variant!=HED25519_EDSIGN_VARIANT_PURE);

    if((signature==NULL) || (pub==NULL) || (secret==NULL))
    {
        return false;
    }
    if((len>0) && (message==NULL))
    {
        return false;
    }
    if((context_len>0) && (context==NULL))
    {
        return false;
    }
    if(context_len>HED25519_EDSIGN_CONTEXT_MAX_SIZE)
    {
        return false;
    }
    if(use_dom2)
    {
        dom2_len=hed25519_dom2(dom2,phflag,context,context_len);
    }
    if(phflag!=0)
    {
        hed25519_sha512_context_t s;

        hed25519_sha512_starts(cfg,&s);
        if(len>0)
        {
            hed25519_sha512_update(cfg,&s, message, len);
        }
        hed25519_sha512_finish(cfg,&s, prehash);
        m=prehash;
        mlen=sizeof(prehash);
    }

    hed25519_expand_key(cfg,expanded, secret);

    /* Generate k and R = kB */
    hed25519_generate_k(cfg,k, expanded + 32, dom2, dom2_len, m, mlen);
    hed25519_sm_pack(signature, k);

    /* Compute z = H(dom2, R, A, M) */
    hed25519_hash_message(cfg,z, dom2, dom2_len, signature, pub, m, mlen);

    /* Obtain e */
    hed25519_fprime_from_bytes(e, expanded, 32, hed25519_ed25519_order);

    /* Compute s = ze + k */
    hed25519_fprime_mul(s, z, e, hed25519_ed25519_order);
    hed25519_fprime_add(s, k, hed25519_ed25519_order);
    memcpy(signature + 32, s, 32);

    hsecure_zero(expanded,sizeof(expanded));
    hsecure_zero(e,sizeof(e));
    hsecure_zero(s,sizeof(s));
    hsecure_zero(k,sizeof(k));
    hsecure_zero(z,sizeof(z));
    hsecure_zero(prehash,sizeof(prehash));
    hsecure_zero(dom2,sizeof(dom2));
    return true;
}

void hed25519_edsign_sign(hed25519_edsign_signature_t signature,hed25519_sha512_config_t  *cfg,const hed25519_edsign_public_key_t pub,const hed25519_edsign_secret_key_t secret,const void *message, size_t len)
{
    (void)hed25519_edsign_sign_ex(signature,cfg,pub,secret,message,len,HED25519_EDSIGN_VARIANT_PURE,NULL,0);
}

bool hed25519_edsign_sign_ctx(hed25519_edsign_signature_t signature,hed25519_sha512_config_t  *cfg,const hed25519_edsign_public_key_t pub,const hed25519_edsign_secret_key_t secret,const void *message,size_t len,const uint8_t *context,size_t context_len)
{
    return hed25519_edsign_sign_ex(signature,cfg,pub,secret,message,len,HED25519_EDSIGN_VARIANT_CTX,context,context_len);
}

bool hed25519_edsign_sign_ph(hed25519_edsign_signature_t signature,hed25519_sha512_config_t  *cfg,const hed25519_edsign_public_key_t pub,const hed25519_edsign_secret_key_t secret,const void *message,size_t len,const uint8_t *context,size_t context_len)
{
    return hed25519_edsign_sign_ex(signature,cfg,pub,secret,message,len,HED25519_EDSIGN_VARIANT_PH,context,context_len);
}


static void hed25519_generate_k2(hed25519_sha512_config_t  *cfg,uint8_t *k, const uint8_t *kgen_key,hed25519_edsign_sign2_callback_t cb, void *usr)
{
    hed25519_sha512_context_t s;

    hed25519_sha512_starts(cfg,&s);
    hed25519_sha512_update(cfg,&s, kgen_key, 32);
    if(cb != NULL)
    {
        uint8_t buffer[4096];
        size_t  offset=0;
        while(true)
        {
            int byte_read=cb(usr,offset,buffer,sizeof(buffer));
            if(byte_read > 0)
            {
                hed25519_sha512_update(cfg,&s, buffer, byte_read);
                offset+=byte_read;
                if(byte_read!=sizeof(buffer))
                {
                    /*
                     * 到达尾部
                     */
                    break;
                }
            }
            else
            {
                break;
            }
        }
    }
    hed25519_save_hash(cfg,&s, k);
}

static void hed25519_hash_message2(hed25519_sha512_config_t  *cfg,uint8_t *z, const uint8_t *r, const uint8_t *a,hed25519_edsign_sign2_callback_t cb, void *usr)
{
    hed25519_sha512_context_t s;

    hed25519_sha512_starts(cfg,&s);
    hed25519_sha512_update(cfg,&s, r, 32);
    hed25519_sha512_update(cfg,&s, a, 32);
    if(cb != NULL)
    {
        uint8_t buffer[4096];
        size_t  offset=0;
        while(true)
        {
            int byte_read=cb(usr,offset,buffer,sizeof(buffer));
            if(byte_read > 0)
            {
                hed25519_sha512_update(cfg,&s, buffer, byte_read);
                offset+=byte_read;
                if(byte_read!=sizeof(buffer))
                {
                    /*
                     * 到达尾部
                     */
                    break;
                }
            }
            else
            {
                break;
            }
        }
    }
    hed25519_save_hash(cfg,&s, z);
}

void hed25519_edsign_sign2(hed25519_edsign_signature_t signature,hed25519_sha512_config_t  *cfg,const hed25519_edsign_public_key_t pub,const hed25519_edsign_secret_key_t secret,hed25519_edsign_sign2_callback_t cb, void *usr)
{
    uint8_t expanded[HED25519_EXPANDED_SIZE];
    uint8_t e[HED25519_FPRIME_SIZE];
    uint8_t s[HED25519_FPRIME_SIZE];
    uint8_t k[HED25519_FPRIME_SIZE];
    uint8_t z[HED25519_FPRIME_SIZE];

    hed25519_expand_key(cfg,expanded, secret);

    /* Generate k and R = kB */
    hed25519_generate_k2(cfg,k, expanded + 32, cb, usr);
    hed25519_sm_pack(signature, k);

    /* Compute z = H(R, A, M) */
    hed25519_hash_message2(cfg,z, signature, pub, cb, usr);

    /* Obtain e */
    hed25519_fprime_from_bytes(e, expanded, 32, hed25519_ed25519_order);

    /* Compute s = ze + k */
    hed25519_fprime_mul(s, z, e, hed25519_ed25519_order);
    hed25519_fprime_add(s, k, hed25519_ed25519_order);
    memcpy(signature + 32, s, 32);

    hsecure_zero(expanded,sizeof(expanded));
    hsecure_zero(e,sizeof(e));
    hsecure_zero(s,sizeof(s));
    hsecure_zero(k,sizeof(k));
    hsecure_zero(z,sizeof(z));
}

void hed25519_edsign_verify_init(hed25519_edsign_verify_state_t *st,hed25519_sha512_config_t  *cfg,const hed25519_edsign_signature_t sig,const hed25519_edsign_public_key_t pub)
{
    if(st==NULL)
    {
        return;
    }
    st->cfg=cfg;
    hed25519_sha512_starts(cfg,&st->sha);
    hed25519_sha512_update(cfg,&st->sha, sig, 32);
    hed25519_sha512_update(cfg,&st->sha, pub, 32);
}

bool hed25519_edsign_verify(hed25519_edsign_verify_state_t *st, const hed25519_edsign_signature_t sig, const hed25519_edsign_public_key_t pub)
{
    hed25519_ed25519_pt_t p;
    hed25519_ed25519_pt_t q;
    uint8_t lhs[HED25519_FPRIME_SIZE];
    uint8_t rhs[HED25519_FPRIME_SIZE];
    uint8_t z[HED25519_FPRIME_SIZE];
    uint8_t ok = 1;

    if((st==NULL) || (sig==NULL) || (pub==NULL))
    {
        return false;
    }

    /* 非规范S(>=L)必须拒绝，避免不同签名对应同一验签结果。 */
    if(!hed25519_edsign_scalar_is_canonical(sig + 32))
    {
        return false;
    }

    /* Compute z = H(R, A, M) */
    hed25519_save_hash(st->cfg,&st->sha, z);

    /* sB = (ze + k)B = ... */
    hed25519_sm_pack(lhs, sig + 32);

    /* ... = zA + R */
    ok &= hed25519_upp(&p, pub);
    hed25519_ed25519_smult(&p, &p, z);
    ok &= hed25519_upp(&q, sig);
    hed25519_ed25519_add(&p, &p, &q);
    hed25519_pp(rhs, &p);

    /* Equal? */
    return ok & hed25519_f25519_eq(lhs, rhs);
}

/*
 * Ed25519ctx/Ed25519ph验签核心。
 * variant决定dom2是否使用：Ed25519ctx/Ed25519ph始终使用dom2，纯Ed25519不使用；
 * Ed25519ph另外先对消息做SHA-512预哈希。
 */
static bool hed25519_edsign_verify_ex(hed25519_sha512_config_t  *cfg,const hed25519_edsign_signature_t sig,const hed25519_edsign_public_key_t pub,const void *message,size_t len,hed25519_edsign_variant_t variant,const uint8_t *context,size_t context_len)
{
    hed25519_edsign_verify_state_t st;
    uint8_t dom2[34+HED25519_EDSIGN_CONTEXT_MAX_SIZE];
    uint8_t prehash[sizeof(hed25519_sha512_t)];
    const uint8_t *m=(const uint8_t *)message;
    size_t mlen=len;
    size_t dom2_len=0;
    uint8_t phflag=(variant==HED25519_EDSIGN_VARIANT_PH)?1:0;
    bool use_dom2=(variant!=HED25519_EDSIGN_VARIANT_PURE);
    bool ok=false;

    if((sig==NULL) || (pub==NULL))
    {
        return false;
    }
    if((len>0) && (message==NULL))
    {
        return false;
    }
    if((context_len>0) && (context==NULL))
    {
        return false;
    }
    if(context_len>HED25519_EDSIGN_CONTEXT_MAX_SIZE)
    {
        return false;
    }
    if(use_dom2)
    {
        dom2_len=hed25519_dom2(dom2,phflag,context,context_len);
    }
    if(phflag!=0)
    {
        hed25519_sha512_context_t s;

        hed25519_sha512_starts(cfg,&s);
        if(len>0)
        {
            hed25519_sha512_update(cfg,&s, message, len);
        }
        hed25519_sha512_finish(cfg,&s, prehash);
        m=prehash;
        mlen=sizeof(prehash);
    }

    st.cfg=cfg;
    hed25519_sha512_starts(cfg,&st.sha);
    if(dom2_len>0)
    {
        hed25519_sha512_update(cfg,&st.sha, dom2, dom2_len);
    }
    hed25519_sha512_update(cfg,&st.sha, sig, 32);
    hed25519_sha512_update(cfg,&st.sha, pub, 32);
    if(mlen>0)
    {
        hed25519_sha512_update(cfg,&st.sha, m, mlen);
    }
    ok=hed25519_edsign_verify(&st,sig,pub);

    hsecure_zero(prehash,sizeof(prehash));
    hsecure_zero(dom2,sizeof(dom2));
    return ok;
}

bool hed25519_edsign_verify_ctx(hed25519_sha512_config_t  *cfg,const hed25519_edsign_signature_t sig,const hed25519_edsign_public_key_t pub,const void *message,size_t len,const uint8_t *context,size_t context_len)
{
    return hed25519_edsign_verify_ex(cfg,sig,pub,message,len,HED25519_EDSIGN_VARIANT_CTX,context,context_len);
}

bool hed25519_edsign_verify_ph(hed25519_sha512_config_t  *cfg,const hed25519_edsign_signature_t sig,const hed25519_edsign_public_key_t pub,const void *message,size_t len,const uint8_t *context,size_t context_len)
{
    return hed25519_edsign_verify_ex(cfg,sig,pub,message,len,HED25519_EDSIGN_VARIANT_PH,context,context_len);
}




