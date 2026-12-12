/***************************************************************
 * Name:      hecdsa224_curve_secp224k1.c
 * Purpose:   实现secp224k1曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa224_curve_secp224k1.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa224_curve_t hecdsa224_curve_secp224k1=
{
    /* p */
    { 0xFFFFFFFEFFFFE56Dull, 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull, 0x00000000FFFFFFFFull },
    /* a的相反数 */
    { 0x0000000000000000ull, 0x0000000000000000ull, 0x0000000000000000ull, 0x0000000000000000ull },
    /* b */
    { 0x0000000000000005ull, 0x0000000000000000ull, 0x0000000000000000ull, 0x0000000000000000ull },
    /* n */
    { 0xCAF0A971769FB1F7ull, 0x0001DCE8D2EC6184ull, 0x0000000000000000ull, 0x0000000100000000ull },
    /* x */
    { 0x0F7E650EB6B7A45Cull, 0x69A467E9E47075A9ull, 0x4DF099DF30FC28A1ull, 0x00000000A1455B33ull },
    /* y */
    { 0xE2CA4BDB556D61A5ull, 0xF7E319F7C0B0BD59ull, 0x7FBA344282CAFBD6ull, 0x000000007E089FEDull }
};
