/***************************************************************
 * Name:      hecdsa160_curve_secp160r2.c
 * Purpose:   实现secp160r2曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa160_curve_secp160r2.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa160_curve_t hecdsa160_curve_secp160r2=
{
    /* p */
    { 0xFFFFFFFEFFFFAC73ull, 0xFFFFFFFFFFFFFFFFull, 0x00000000FFFFFFFFull },
    /* a的相反数 */
    { 0x0000000000000003ull, 0x0000000000000000ull, 0x0000000000000000ull },
    /* b */
    { 0x04664D5AF50388BAull, 0xFB59EB8BAB572749ull, 0x00000000B4E134D3ull },
    /* n */
    { 0xE786A818F3A1A16Bull, 0x000000000000351Eull, 0x0000000100000000ull },
    /* x */
    { 0x30F7199D3144CE6Dull, 0x293A117E1F4FF11Bull, 0x0000000052DCB034ull },
    /* y */
    { 0xF9982CFEA7D43F2Eull, 0xE331F296E071FA0Dull, 0x00000000FEAFFEF2ull }
};
