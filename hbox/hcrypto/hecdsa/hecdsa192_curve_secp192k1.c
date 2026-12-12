/***************************************************************
 * Name:      hecdsa192_curve_secp192k1.c
 * Purpose:   实现secp192k1曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa192_curve_secp192k1.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa192_curve_t hecdsa192_curve_secp192k1=
{
    /* p */
    { 0xFFFFFFFEFFFFEE37ull, 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull },
    /* a的相反数 */
    { 0x0000000000000000ull, 0x0000000000000000ull, 0x0000000000000000ull },
    /* b */
    { 0x0000000000000003ull, 0x0000000000000000ull, 0x0000000000000000ull },
    /* n */
    { 0x0F69466A74DEFD8Dull, 0xFFFFFFFE26F2FC17ull, 0xFFFFFFFFFFFFFFFFull },
    /* x */
    { 0x1DA5D1B1EAE06C7Dull, 0x26B07D0280B7F434ull, 0xDB4FF10EC057E9AEull },
    /* y */
    { 0x4082AA88D95E2F9Dull, 0x844163D015BE8634ull, 0x9B2F2F6D9C5628A7ull }
};
