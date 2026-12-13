/***************************************************************
 * Name:      hecdsa160_curve_brainpoolP160r1.c
 * Purpose:   实现brainpoolP160r1曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa160_curve_brainpoolP160r1.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa160_curve_t hecdsa160_curve_brainpoolP160r1=
{
    /* p */
    { 0x95B3D8139515620Full, 0x737059DC60DFC7ADull, 0x00000000E95E4A5Full },
    /* a的相反数 */
    { 0xBB3F7A7BAC1D9F0Full, 0xD0EF6E677E2165F2ull, 0x00000000B54FCE7Cull },
    /* b */
    { 0xBDEC95C8D8675E58ull, 0x95423412134FAA2Dull, 0x000000001E589A85ull },
    /* n */
    { 0xD45029409E60FC09ull, 0x737059DC60DF5991ull, 0x00000000E95E4A5Full },
    /* x */
    { 0x31EB5AF7BDBCDBC3ull, 0xEA3F6A4F62938C46ull, 0x00000000BED5AF16ull },
    /* y */
    { 0x669C976316DA6321ull, 0x7A1A8EC338F94741ull, 0x000000001667CB47ull }
};
