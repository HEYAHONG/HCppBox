/***************************************************************
 * Name:      hecdsa160_curve_secp160r1.c
 * Purpose:   实现secp160r1曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa160_curve_secp160r1.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa160_curve_t hecdsa160_curve_secp160r1=
{
    /* p */
    { 0xFFFFFFFF7FFFFFFFull, 0xFFFFFFFFFFFFFFFFull, 0x00000000FFFFFFFFull },
    /* a的相反数 */
    { 0x0000000000000003ull, 0x0000000000000000ull, 0x0000000000000000ull },
    /* b */
    { 0x81D4D4ADC565FA45ull, 0x54BD7A8B65ACF89Full, 0x000000001C97BEFCull },
    /* n */
    { 0xF927AED3CA752257ull, 0x000000000001F4C8ull, 0x0000000100000000ull },
    /* x */
    { 0x68C38BB913CBFC82ull, 0x8EF5732846646989ull, 0x000000004A96B568ull },
    /* y */
    { 0x042351377AC5FB32ull, 0x3168947D59DCC912ull, 0x0000000023A62855ull }
};
