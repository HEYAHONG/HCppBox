/***************************************************************
 * Name:      hecdsa192_curve_prime192v1.c
 * Purpose:   实现prime192v1曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa192_curve_prime192v1.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa192_curve_t hecdsa192_curve_prime192v1=
{
    /* p */
    { 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFEull, 0xFFFFFFFFFFFFFFFFull },
    /* a的相反数 */
    { 0x0000000000000003ull, 0x0000000000000000ull, 0x0000000000000000ull },
    /* b */
    { 0xFEB8DEECC146B9B1ull, 0x0FA7E9AB72243049ull, 0x64210519E59C80E7ull },
    /* n */
    { 0x146BC9B1B4D22831ull, 0xFFFFFFFF99DEF836ull, 0xFFFFFFFFFFFFFFFFull },
    /* x */
    { 0xF4FF0AFD82FF1012ull, 0x7CBF20EB43A18800ull, 0x188DA80EB03090F6ull },
    /* y */
    { 0x73F977A11E794811ull, 0x631011ED6B24CDD5ull, 0x07192B95FFC8DA78ull }
};
