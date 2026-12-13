/***************************************************************
 * Name:      hecdsa320_curve_brainpoolP320r1.c
 * Purpose:   实现brainpoolP320r1曲线参数
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa320_curve_brainpoolP320r1.h"

HDEFAULTS_RO_ATTRIBUTE
const hecdsa320_curve_t hecdsa320_curve_brainpoolP320r1=
{
    /* p */
    { 0xFCD412B1F1B32E27ull, 0x4F92B9EC7893EC28ull, 0xF98FCFA6F6F40DEFull, 0xE13C785ED201E065ull, 0xD35E472036BC4FB7ull },
    /* a的相反数 */
    { 0x69E09D08742D1F73ull, 0xE979AB3BF2944234ull, 0x56E89A9301089414ull, 0x5D6F8C8A64C2A4ADull, 0x947B3BC9A7019EBFull },
    /* b */
    { 0x6F5EB4AC8FB1F1A6ull, 0xCC31DCCD88453981ull, 0xE13F41349554B49Aull, 0xD3AD198640688A6Full, 0x520883949DFDBC42ull },
    /* n */
    { 0x8691555B44C59311ull, 0x2D482EC7EE8658E9ull, 0xF98FCFA5B68F12A3ull, 0xE13C785ED201E065ull, 0xD35E472036BC4FB7ull },
    /* x */
    { 0x10AF8D0D39E20611ull, 0xE7871E2A10A599C7ull, 0xF20137D10A087EB6ull, 0x5289BCC48EE5BFE6ull, 0x43BD7E9AFB53D8B8ull },
    /* y */
    { 0xD35245D1692E8EE1ull, 0xA9C77877AAAC6AC7ull, 0x0743FFED117182EAull, 0xAB4093247F77275Eull, 0x14FDD05545EC1CC8ull }
};
