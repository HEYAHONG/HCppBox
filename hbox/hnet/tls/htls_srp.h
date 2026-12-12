/***************************************************************
 * Name:      htls_srp.h
 * Purpose:   声明htls SRP（RFC5054）内部接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HTLS_SRP_H__
#define __HTLS_SRP_H__

#ifdef __cplusplus
extern "C"
{
#endif

#define HTLS_SRP_DEFAULT_BITS 2048
#define HTLS_SRP_MIN_BITS     1024
#define HTLS_SRP_MAX_BITS     2048

/*
 * 组参数查询：返回RFC5054 Appendix A中的N（大端）及字节长度，g固定为2。
 */
bool htls_srp_group_get(uint16_t bits,const uint8_t **modulus,size_t *modulus_length);
bool htls_srp_group_identify(const uint8_t *modulus,size_t modulus_length,uint16_t *bits);

/*
 * 服务端收到srp扩展后按用户名查询salt/verifier并保存到连接状态。
 * 用户不存在时返回false（调用方转换为unknown_psk_identity）。
 */
bool htls_srp_server_set_username(htls_context_t *context,const uint8_t *username,size_t username_length);

/*
 * 服务端第1步：使用salt/verifier与随机b生成B，并输出参数块（N,g,s,B）。
 * params用于签名。
 */
bool htls_srp_server_generate(htls_context_t *context,uint8_t *params,size_t capacity,size_t *params_length);

/*
 * 服务端第2步：使用客户端A计算premaster。
 */
bool htls_srp_server_compute(htls_context_t *context,const uint8_t *peer_public,size_t peer_public_length);

/*
 * 客户端：使用SKE参数生成a/A并计算premaster。
 */
bool htls_srp_client_compute(htls_context_t *context,const uint8_t *modulus,size_t modulus_length,
                             const uint8_t *generator,size_t generator_length,
                             const uint8_t *salt,size_t salt_length,
                             const uint8_t *server_public,size_t server_public_length);

/*
 * 客户端：取当前A（用于ClientKeyExchange）。
 */
bool htls_srp_client_public(const htls_context_t *context,const uint8_t **public_key,size_t *public_key_length);

#ifdef __cplusplus
}
#endif

#endif // __HTLS_SRP_H__
