/***************************************************************
 * Name:      hecdsa192_curve_prime192v2.c
 * Purpose:   实现prime192v2曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa192_curve_prime192v2.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa192_curve_t hecdsa192_curve_prime192v2=
{
    /* p */
    { 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFEull, 0xFFFFFFFFFFFFFFFFull },
    /* a的相反数 */
    { 0x0000000000000003ull, 0x0000000000000000ull, 0x0000000000000000ull },
    /* b */
    { 0x0C393AA21668D953ull, 0xE49C0D6364A4E598ull, 0xCC22D6DFB95C6B25ull },
    /* n */
    { 0xDC80418648D8DD31ull, 0xFFFFFFFE5FB1A724ull, 0xFFFFFFFFFFFFFFFFull },
    /* x */
    { 0xC072AD696F48034Aull, 0xF2DE7769CFE9C989ull, 0xEEA2BAE7E1497842ull },
    /* y */
    { 0xB0847DE970B2DE15ull, 0x672BB82A083DF2F2ull, 0x6574D11D69B6EC7Aull }
};
