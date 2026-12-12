/***************************************************************
 * Name:      hecdsa239_curve_prime239v1.c
 * Purpose:   实现prime239v1曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa239_curve_prime239v1.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa239_curve_t hecdsa239_curve_prime239v1=
{
    /* p */
    { 0x00007FFFFFFFFFFFull, 0xFFFFFFFF80000000ull, 0xFFFFFFFFFFFF7FFFull, 0x00007FFFFFFFFFFFull },
    /* a的相反数 */
    { 0x0000000000000003ull, 0x0000000000000000ull, 0x0000000000000000ull, 0x0000000000000000ull },
    /* b */
    { 0x37796185C2942C0Aull, 0xCA71A9DB2FB27D1Dull, 0x8941D0D654921475ull, 0x00006B016C3BDCF1ull },
    /* n */
    { 0xFBD1522688909D0Bull, 0xFF9E5E9A9F5D9071ull, 0xFFFFFFFFFFFF7FFFull, 0x00007FFFFFFFFFFFull },
    /* x */
    { 0x27FBBD3B3CB9AAAFull, 0xF905C3D358573D3Full, 0x816CCC33B8642BEDull, 0x00000FFA963CDCA8ull },
    /* y */
    { 0x6B39FCCB7B02F1AEull, 0xA04654B36818CE22ull, 0x5DAE6E4054CA530Bull, 0x00007DEBE8E4E90Aull }
};
