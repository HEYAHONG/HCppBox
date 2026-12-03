/***************************************************************
 * Name:      hecdsa256_secp256k1.c
 * Purpose:   实现secp256k1曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa256_secp256k1.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa256_curve_t hecdsa256_curve_secp256k1=
{
    /*
     * p，低位在前
     */
    {
        0xFFFFFFFEFFFFFC2Full, 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull
    },
    /*
     * a的相反数
     */
    {
        0x0000000000000000ull, 0x0000000000000000ull, 0x0000000000000000ull, 0x0000000000000000ull
    },
    /*
     * b,低位在前
     */
    {
        0x0000000000000007ull, 0x0000000000000000ull, 0x0000000000000000ull, 0x0000000000000000ull
    },
    /*
     * n,低位在前
     */
    {
        0xBFD25E8CD0364141ull, 0xBAAEDCE6AF48A03Bull, 0xFFFFFFFFFFFFFFFEull, 0xFFFFFFFFFFFFFFFFull
    },
    /*
     * x,低位在前
     */
    {
        0x59F2815B16F81798ull, 0x029BFCDB2DCE28D9ull, 0x55A06295CE870B07ull, 0x79BE667EF9DCBBACull
    },
    /*
     * y,低位在前
     */
    {
        0x9C47D08FFB10D4B8ull, 0xFD17B448A6855419ull, 0x5DA4FBFC0E1108A8ull, 0x483ADA7726A3C465ull
    }
};
