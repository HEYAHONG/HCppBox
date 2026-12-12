/***************************************************************
 * Name:      hecdsa160_curve_secp160k1.c
 * Purpose:   实现secp160k1曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa160_curve_secp160k1.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa160_curve_t hecdsa160_curve_secp160k1=
{
    /* p */
    { 0xFFFFFFFEFFFFAC73ull, 0xFFFFFFFFFFFFFFFFull, 0x00000000FFFFFFFFull },
    /* a的相反数 */
    { 0x0000000000000000ull, 0x0000000000000000ull, 0x0000000000000000ull },
    /* b */
    { 0x0000000000000007ull, 0x0000000000000000ull, 0x0000000000000000ull },
    /* n */
    { 0x16DFAB9ACA16B6B3ull, 0x000000000001B8FAull, 0x0000000100000000ull },
    /* x */
    { 0x3036F4F5DD4D7EBBull, 0xE37AA192A4019E76ull, 0x000000003B4C382Cull },
    /* y */
    { 0x531733C3F03C4FEEull, 0x318FDCED6BC28286ull, 0x00000000938CF935ull }
};
