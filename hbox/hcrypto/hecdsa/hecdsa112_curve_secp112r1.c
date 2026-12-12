/***************************************************************
 * Name:      hecdsa112_curve_secp112r1.c
 * Purpose:   实现secp112r1曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa112_curve_secp112r1.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa112_curve_t hecdsa112_curve_secp112r1=
{
    /* p */
    { 0x5E668076BEAD208Bull, 0x0000DB7C2ABF62E3ull },
    /* a的相反数 */
    { 0x0000000000000003ull, 0x0000000000000000ull },
    /* b */
    { 0x16EEDE8911702B22ull, 0x0000659EF8BA0439ull },
    /* n */
    { 0x5E7628DFAC6561C5ull, 0x0000DB7C2ABF62E3ull },
    /* x */
    { 0x5EE76B55F9C2F098ull, 0x000009487239995Aull },
    /* y */
    { 0xC0A23E0E0FF77500ull, 0x0000A89CE5AF8724ull }
};
