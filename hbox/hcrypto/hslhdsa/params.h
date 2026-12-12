/*
 * SLH-DSA(FIPS 205)公共参数与内部数据结构。
 *
 * 12个参数集共享同一份运行时参数化实现。
 */
#ifndef HSLHDSA_PARAMS_H
#define HSLHDSA_PARAMS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define HSLHDSA_MAX_N 32
#define HSLHDSA_WOTS_W 16
#define HSLHDSA_WOTS_LOGW 4
#define HSLHDSA_MAX_WOTS_LEN (2*HSLHDSA_MAX_N+3)
#define HSLHDSA_MAX_WOTS_PK_BYTES (HSLHDSA_MAX_WOTS_LEN*HSLHDSA_MAX_N)
#define HSLHDSA_MAX_K 35
#define HSLHDSA_MAX_A 14
#define HSLHDSA_MAX_FORS_ROOTS (HSLHDSA_MAX_K*HSLHDSA_MAX_N)
#define HSLHDSA_MAX_M 49
#define HSLHDSA_MAX_MD_BYTES 40
#define HSLHDSA_MAX_CONTEXT_BYTES 255

typedef struct hslhdsa_params hslhdsa_params_t;
struct hslhdsa_params
{
    uint32_t n;                 /**< 安全参数(哈希输出字节数) */
    uint32_t h;                 /**< 超树总高度 */
    uint32_t d;                 /**< 超树层数 */
    uint32_t hm;                /**< 每层XMSS树高度 */
    uint32_t a;                 /**< FORS树高度 */
    uint32_t k;                 /**< FORS树数量 */
    uint32_t m;                 /**< H_msg输出字节数 */
    bool is_shake;              /**< 是否使用SHAKE */
    bool compressed_adrs;       /**< 是否使用压缩地址(SHA2) */
    size_t public_key_bytes;    /**< 公钥长度(2*n) */
    size_t secret_key_bytes;    /**< 私钥长度(4*n) */
    size_t seed_bytes;          /**< 密钥生成种子长度(3*n) */
    size_t signature_bytes;     /**< 签名长度 */
    size_t md_bytes;            /**< FORS消息摘要长度 */
    size_t tree_id_bytes;       /**< 超树标识字节数 */
    size_t leaf_id_bytes;       /**< 叶标识字节数 */
    size_t wots_len;            /**< WOTS+链数量(2*n+3) */
};

#endif /* HSLHDSA_PARAMS_H */
