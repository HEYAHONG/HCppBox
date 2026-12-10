/***************************************************************
 * Name:      hed25519_edsign.h
 * Purpose:   声明hed25519_edsign接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-08-19
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HED25519_EDSIGN_H__
#define __HED25519_EDSIGN_H__
#include "hed25519_fprime.h"
#include "hed25519_ed25519.h"
#include "hed25519_sha512.h"
#include "hed25519_getrandom.h"

#ifdef __cplusplus
extern "C"
{
#endif // __cplusplus

#define HED25519_EDSIGN_SECRET_KEY_SIZE     (32)

/*
 * 私钥可使用随机数填充
 */
typedef uint8_t hed25519_edsign_secret_key_t[HED25519_EDSIGN_SECRET_KEY_SIZE];

void hed25519_edsign_sec_generate(hed25519_edsign_secret_key_t secret);

/** \brief 生成Ed25519私钥(可返回失败)
 *
 * \param secret hed25519_edsign_secret_key_t 私钥
 * \return bool 是否成功,失败时secret被清零
 *
 */
bool hed25519_edsign_sec_generate_ex(hed25519_edsign_secret_key_t secret);

#define HED25519_EDSIGN_PUBLIC_KEY_SIZE     (32)

typedef uint8_t hed25519_edsign_public_key_t[HED25519_EDSIGN_PUBLIC_KEY_SIZE];

void hed25519_edsign_sec_to_pub(hed25519_sha512_config_t  *cfg,hed25519_edsign_public_key_t pub, const hed25519_edsign_public_key_t secret);

#define HED25519_EDSIGN_SIGNATURE_SIZE      (64)

typedef uint8_t hed25519_edsign_signature_t[HED25519_EDSIGN_SIGNATURE_SIZE];

void hed25519_edsign_sign(hed25519_edsign_signature_t signature,hed25519_sha512_config_t  *cfg,const hed25519_edsign_public_key_t pub,const hed25519_edsign_secret_key_t secret,const void *message, size_t len);

typedef int (*hed25519_edsign_sign2_callback_t)(void *usr,size_t offset,void *buffer,size_t buffer_length);

void hed25519_edsign_sign2(hed25519_edsign_signature_t signature,hed25519_sha512_config_t  *cfg,const hed25519_edsign_public_key_t pub,const hed25519_edsign_secret_key_t secret,hed25519_edsign_sign2_callback_t cb, void *usr);

typedef struct hed25519_edsign_verify_state hed25519_edsign_verify_state_t;
struct hed25519_edsign_verify_state
{
    hed25519_sha512_config_t  *cfg; //不使用时应该置为NULL
    hed25519_sha512_context_t sha;
};

void hed25519_edsign_verify_init(hed25519_edsign_verify_state_t *st,hed25519_sha512_config_t  *cfg,const hed25519_edsign_signature_t sig,const hed25519_edsign_public_key_t pub);
static inline void hed25519_edsign_verify_add(hed25519_edsign_verify_state_t *st, const void *data, int len)
{
    if(st==NULL)
    {
        return;
    }
    hed25519_sha512_update(st->cfg,&st->sha,data,len);
}
/* Verify a message signature. Returns non-zero if ok. */
bool hed25519_edsign_verify(hed25519_edsign_verify_state_t *st, const hed25519_edsign_signature_t sig, const hed25519_edsign_public_key_t pub);


#ifdef __cplusplus
}
#endif // __cplusplus


#endif // __HED25519_EDSIGN_H__
