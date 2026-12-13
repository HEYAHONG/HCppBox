/***************************************************************
 * Name:      hecdsa192_curve_brainpoolP192r1.c
 * Purpose:   实现brainpoolP192r1曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa192_curve_brainpoolP192r1.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa192_curve_t hecdsa192_curve_brainpoolP192r1=
{
    /* p */
    { 0x8FCE476DE1A86297ull, 0xA7A3463093D18DB7ull, 0xC302F41D932A36CDull },
    /* a的相反数 */
    { 0xC4EE06881B0E39A8ull, 0x0B6985FE954B07F5ull, 0x5871DCDD1C7855ECull },
    /* b */
    { 0xCA7EF4146FBF25C9ull, 0xDC721D044F4496BCull, 0x469A28EF7C28CCA3ull },
    /* n */
    { 0x5BE8F1029AC4ACC1ull, 0xA7A3462F9E9E916Bull, 0xC302F41D932A36CDull },
    /* x */
    { 0x0A2F5C4853375FD6ull, 0x53B033C56CB0F090ull, 0xC0A0647EAAB6A487ull },
    /* y */
    { 0xE6773FA2FA299B8Full, 0x8B5F4828C1490002ull, 0x14B690866ABD5BB8ull }
};
