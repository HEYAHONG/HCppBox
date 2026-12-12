/*
 * 参数化ML-KEM实现。
 *
 * 无包含保护:每个参数集按 reduce -> ntt -> cbd -> poly -> polyvec ->
 * verify -> indcpa -> symmetric -> kem 的顺序各包含一次。调用者需先通过
 * variant_reset.h 清除上一实例的状态,并设置参数宏与符号重命名映射。
 *
 * fips202.c与参数集无关,由调用者在首次包含本文件前单独包含。
 */
#include "reduce.c"
#include "ntt.c"
#include "cbd.c"
#include "poly.c"
#include "polyvec.c"
#include "verify.c"
#include "indcpa.c"
#include "symmetric-shake.c"
#include "kem.c"
