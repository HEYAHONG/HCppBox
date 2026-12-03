/***************************************************************
 * Name:      hecdsa224_curve_secp224r1.c
 * Purpose:   实现secp224r1曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa224_curve_secp224r1.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa224_curve_t hecdsa224_curve_secp224r1=
{
    { 0x0000000000000001ull, 0xFFFFFFFF00000000ull, 0xFFFFFFFFFFFFFFFFull, 0x00000000FFFFFFFFull },
    { 0x0000000000000003ull, 0x0000000000000000ull, 0x0000000000000000ull, 0x0000000000000000ull },
    { 0x270B39432355FFB4ull, 0x5044B0B7D7BFD8BAull, 0x0C04B3ABF5413256ull, 0x00000000B4050A85ull },
    { 0x13DD29455C5C2A3Dull, 0xFFFF16A2E0B8F03Eull, 0xFFFFFFFFFFFFFFFFull, 0x00000000FFFFFFFFull },
    { 0x343280D6115C1D21ull, 0x4A03C1D356C21122ull, 0x6BB4BF7F321390B9ull, 0x00000000B70E0CBDull },
    { 0x44D5819985007E34ull, 0xCD4375A05A074764ull, 0xB5F723FB4C22DFE6ull, 0x00000000BD376388ull }
};
