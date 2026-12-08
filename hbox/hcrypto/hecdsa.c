/***************************************************************
 * Name:      hecdsa.c
 * Purpose:   实现hecdsa接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-08-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa.h"

#include "hecdsa/hecdsa256.c"
#include "hecdsa/hecdsa224.c"
#include "hecdsa/hecdsa224_curve_secp224r1.c"
#include "hecdsa/hecdsa384.c"
#include "hecdsa/hecdsa384_curve_secp384r1.c"
#include "hecdsa/hecdsa384_curve_brainpoolP384r1.c"
#include "hecdsa/hecdsa521.c"
#include "hecdsa/hecdsa521_curve_secp521r1.c"
#include "hecdsa/hecdsa512.c"
#include "hecdsa/hecdsa512_curve_brainpoolP512r1.c"

#include "hecdsa/hecdsa256_secp256k1.c"
#include "hecdsa/hecdsa256_brainpool256r1.c"
