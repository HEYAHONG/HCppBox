/***************************************************************
 * Name:      hecdsa128_curve_secp128r1.c
 * Purpose:   实现secp128r1曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa128_curve_secp128r1.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa128_curve_t hecdsa128_curve_secp128r1=
{
    /* p */
    { 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFDFFFFFFFFull },
    /* a的相反数 */
    { 0x0000000000000003ull, 0x0000000000000000ull },
    /* b */
    { 0xD824993C2CEE5ED3ull, 0xE87579C11079F43Dull },
    /* n */
    { 0x75A30D1B9038A115ull, 0xFFFFFFFE00000000ull },
    /* x */
    { 0x0C28607CA52C5B86ull, 0x161FF7528B899B2Dull },
    /* y */
    { 0xC02DA292DDED7A83ull, 0xCF5AC8395BAFEB13ull }
};
