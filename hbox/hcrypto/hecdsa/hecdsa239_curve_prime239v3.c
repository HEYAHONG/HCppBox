/***************************************************************
 * Name:      hecdsa239_curve_prime239v3.c
 * Purpose:   实现prime239v3曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa239_curve_prime239v3.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa239_curve_t hecdsa239_curve_prime239v3=
{
    /* p */
    { 0x00007FFFFFFFFFFFull, 0xFFFFFFFF80000000ull, 0xFFFFFFFFFFFF7FFFull, 0x00007FFFFFFFFFFFull },
    /* a的相反数 */
    { 0x0000000000000003ull, 0x0000000000000000ull, 0x0000000000000000ull, 0x0000000000000000ull },
    /* b */
    { 0x8717D9BA15AB6D3Eull, 0x50A30C250102D498ull, 0x6654B1F4CB03D6A7ull, 0x0000255705FA2A30ull },
    /* n */
    { 0x7C3C432146526551ull, 0xFF975DEB41B3A605ull, 0xFFFFFFFFFFFF7FFFull, 0x00007FFFFFFFFFFFull },
    /* x */
    { 0xF854B1C9505FE95Aull, 0xC6D94853D0E660BBull, 0x92CFCF005C949AA2ull, 0x00006768AE8E18BBull },
    /* y */
    { 0x8499AF18E3ED6CF3ull, 0x6F3B6FCFE48B6E81ull, 0x0C06BC1D552BAD22ull, 0x00001607E6898F39ull }
};
