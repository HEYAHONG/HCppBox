/***************************************************************
 * Name:      hecdsa192_curve_prime192v3.c
 * Purpose:   实现prime192v3曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa192_curve_prime192v3.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa192_curve_t hecdsa192_curve_prime192v3=
{
    /* p */
    { 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFEull, 0xFFFFFFFFFFFFFFFFull },
    /* a的相反数 */
    { 0x0000000000000003ull, 0x0000000000000000ull, 0x0000000000000000ull },
    /* b */
    { 0xA7D462256BD56916ull, 0xA7423DAECCC94760ull, 0x22123DC2395A05CAull },
    /* n */
    { 0xC83F4294F640EC13ull, 0xFFFFFFFF7A62D031ull, 0xFFFFFFFFFFFFFFFFull },
    /* x */
    { 0x8B4AEE8E228F1896ull, 0xA1783716588DCE2Bull, 0x7D29778100C65A1Dull },
    /* y */
    { 0x978ACA7648A943B0ull, 0x4B49DCB66A6DC8F9ull, 0x38A90F2263733733ull }
};
