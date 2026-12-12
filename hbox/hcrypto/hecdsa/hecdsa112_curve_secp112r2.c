/***************************************************************
 * Name:      hecdsa112_curve_secp112r2.c
 * Purpose:   实现secp112r2曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa112_curve_secp112r2.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa112_curve_t hecdsa112_curve_secp112r2=
{
    /* p */
    { 0x5E668076BEAD208Bull, 0x0000DB7C2ABF62E3ull },
    /* a的相反数 */
    { 0xD45BD580629E305Full, 0x00007A5468735CEFull },
    /* b */
    { 0xED74FCC34C85D709ull, 0x000051DEF1815DB5ull },
    /* n */
    { 0xD7597CA10520D04Bull, 0x000036DF0AAFD8B8ull },
    /* x */
    { 0xB4E1649DD0928643ull, 0x00004BA30AB5E892ull },
    /* y */
    { 0x3747DEF36E956E97ull, 0x0000ADCD46F5882Eull }
};
