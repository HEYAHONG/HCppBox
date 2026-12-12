/***************************************************************
 * Name:      hecdsa239_curve_prime239v2.c
 * Purpose:   实现prime239v2曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa239_curve_prime239v2.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa239_curve_t hecdsa239_curve_prime239v2=
{
    /* p */
    { 0x00007FFFFFFFFFFFull, 0xFFFFFFFF80000000ull, 0xFFFFFFFFFFFF7FFFull, 0x00007FFFFFFFFFFFull },
    /* a的相反数 */
    { 0x0000000000000003ull, 0x0000000000000000ull, 0x0000000000000000ull, 0x0000000000000000ull },
    /* b */
    { 0x8C7AE84C8C832F2Cull, 0x9C3FEE58B94BA003ull, 0x6CBBFED50D99F024ull, 0x0000617FAB683257ull },
    /* n */
    { 0x14C03821BC582063ull, 0x00CFA7E8594377D4ull, 0xFFFFFFFFFFFF8000ull, 0x00007FFFFFFFFFFFull },
    /* x */
    { 0x57A0EAFD87B830E7ull, 0x26296A3CDCF2F357ull, 0x705120C921BB5E9Eull, 0x000038AF09D98727ull },
    /* y */
    { 0xF460237DFF8BE4BAull, 0xB081329FB555DE6Eull, 0x0EC7206DA0FC01D9ull, 0x00005B0125E4DBEAull }
};
