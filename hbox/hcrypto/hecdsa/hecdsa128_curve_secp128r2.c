/***************************************************************
 * Name:      hecdsa128_curve_secp128r2.c
 * Purpose:   实现secp128r2曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa128_curve_secp128r2.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa128_curve_t hecdsa128_curve_secp128r2=
{
    /* p */
    { 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFDFFFFFFFFull },
    /* a的相反数 */
    { 0x40A633644006511Eull, 0x29FCE6652E4C4401ull },
    /* b */
    { 0xDC2C6558BB6D8A5Dull, 0x5EEEFCA380D02919ull },
    /* n */
    { 0xBE0024720613B5A3ull, 0x3FFFFFFF7FFFFFFFull },
    /* x */
    { 0xE6FB32A7CDEBC140ull, 0x7B6AA5D85E572983ull },
    /* y */
    { 0x7106FE805FC34B44ull, 0x27B6916A894D3AEEull }
};
