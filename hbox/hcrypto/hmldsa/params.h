/*
 * ML-DSA(FIPS 204)公共参数与内部数据结构。
 *
 * 参数集在运行时由hmldsa_params_t描述,三个参数集共享同一份实现。
 */
#ifndef HMLDSA_PARAMS_H
#define HMLDSA_PARAMS_H
#include <stddef.h>
#include <stdint.h>

#define HMLDSA_N 256
#define HMLDSA_Q 8380417
#define HMLDSA_D 13
#define HMLDSA_SEED_BYTES 32
#define HMLDSA_TR_BYTES 64
#define HMLDSA_RND_BYTES 32
#define HMLDSA_POLYT1_BYTES 320
#define HMLDSA_POLYT0_BYTES 416

#define HMLDSA_MAX_K 8
#define HMLDSA_MAX_L 7
#define HMLDSA_MAX_CTILDE_BYTES 64
#define HMLDSA_MAX_POLYZ_BYTES 640
#define HMLDSA_MAX_POLYW1_BYTES 192

typedef struct hmldsa_params hmldsa_params_t;
struct hmldsa_params
{
    int k;                      /**< 矩阵行数 */
    int l;                      /**< 矩阵列数 */
    int eta;                    /**< 私钥系数范围 */
    int tau;                    /**< 挑战多项式非零系数个数 */
    int32_t beta;               /**< 拒绝采样界限 */
    int32_t gamma1;             /**< 掩码范围 */
    int32_t gamma2;             /**< 高低位分解参数 */
    int omega;                  /**< hint最大个数 */
    size_t ctilde_bytes;        /**< 挑战摘要长度 */
    size_t polyz_bytes;         /**< z多项式编码长度 */
    size_t polyeta_bytes;       /**< eta多项式编码长度 */
    size_t polyw1_bytes;        /**< w1多项式编码长度 */
    size_t public_key_bytes;    /**< 公钥长度 */
    size_t secret_key_bytes;    /**< 私钥长度 */
    size_t signature_bytes;     /**< 签名长度 */
};

typedef struct
{
    int32_t coeffs[HMLDSA_N];
} hmldsa_poly_t;

typedef struct
{
    hmldsa_poly_t vec[HMLDSA_MAX_L];
} hmldsa_polyvecl_t;

typedef struct
{
    hmldsa_poly_t vec[HMLDSA_MAX_K];
} hmldsa_polyveck_t;

#ifdef __cplusplus
extern "C"
{
#endif

extern const hmldsa_params_t hmldsa_params_44;
extern const hmldsa_params_t hmldsa_params_65;
extern const hmldsa_params_t hmldsa_params_87;

#ifdef __cplusplus
}
#endif

#endif /* HMLDSA_PARAMS_H */
