/***************************************************************
 * Name:      hecdsa224_curve_brainpoolP224r1.c
 * Purpose:   实现brainpoolP224r1曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa224_curve_brainpoolP224r1.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa224_curve_t hecdsa224_curve_brainpoolP224r1=
{
    /* p */
    { 0x97DA89F57EC8C0FFull, 0x75D1D787B09F0757ull, 0x264366862A183025ull, 0x00000000D7C134AAull },
    /* a的相反数 */
    { 0xE7D65F9BB3F621BCull, 0xB47ECC366286DC7Eull, 0x7C74FA6A00802C7Eull, 0x000000006F1B4E7Dull },
    /* b */
    { 0x66DBB372386C400Bull, 0xA92369E33E2135D2ull, 0xCFE44138870713B1ull, 0x000000002580F63Cull },
    /* n */
    { 0x6DDEBCA3A5A7939Full, 0x75D0FB98D116BC4Bull, 0x264366862A183025ull, 0x00000000D7C134AAull },
    /* x */
    { 0x4C1E6EFDEE12C07Dull, 0xA87DC68C9E4CE317ull, 0x2C7E5CF4340823B2ull, 0x000000000D9029ADull },
    /* y */
    { 0xCAA3F6D3761402CDull, 0x4ECDAC24354B9E99ull, 0x72C0726F24C6B89Eull, 0x0000000058AA56F7ull }
};
