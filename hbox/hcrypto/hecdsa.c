/***************************************************************
 * Name:      hecdsa.c
 * Purpose:   实现hecdsa接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-08-13
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hecdsa.h"

#include "hecdsa/hecdsa112.c"
#include "hecdsa/hecdsa112_curve_secp112r1.c"
#include "hecdsa/hecdsa112_curve_secp112r2.c"
#include "hecdsa/hecdsa128.c"
#include "hecdsa/hecdsa128_curve_secp128r1.c"
#include "hecdsa/hecdsa128_curve_secp128r2.c"
#include "hecdsa/hecdsa160.c"
#include "hecdsa/hecdsa160_curve_secp160k1.c"
#include "hecdsa/hecdsa160_curve_secp160r1.c"
#include "hecdsa/hecdsa160_curve_secp160r2.c"
#include "hecdsa/hecdsa160_curve_brainpoolP160r1.c"
#include "hecdsa/hecdsa192.c"
#include "hecdsa/hecdsa192_curve_secp192k1.c"
#include "hecdsa/hecdsa192_curve_secp192r1.c"
#include "hecdsa/hecdsa192_curve_prime192v1.c"
#include "hecdsa/hecdsa192_curve_brainpoolP192r1.c"
#include "hecdsa/hecdsa192_curve_prime192v2.c"
#include "hecdsa/hecdsa192_curve_prime192v3.c"
#include "hecdsa/hecdsa239.c"
#include "hecdsa/hecdsa239_curve_prime239v1.c"
#include "hecdsa/hecdsa239_curve_prime239v2.c"
#include "hecdsa/hecdsa239_curve_prime239v3.c"
#include "hecdsa/hecdsa256.c"
#include "hecdsa/hecdsa224.c"
#include "hecdsa/hecdsa224_curve_secp224r1.c"
#include "hecdsa/hecdsa224_curve_secp224k1.c"
#include "hecdsa/hecdsa224_curve_brainpoolP224r1.c"
#include "hecdsa/hecdsa320.c"
#include "hecdsa/hecdsa320_curve_brainpoolP320r1.c"
#include "hecdsa/hecdsa384.c"
#include "hecdsa/hecdsa384_curve_secp384r1.c"
#include "hecdsa/hecdsa384_curve_brainpoolP384r1.c"
#include "hecdsa/hecdsa521.c"
#include "hecdsa/hecdsa521_curve_secp521r1.c"
#include "hecdsa/hecdsa512.c"
#include "hecdsa/hecdsa512_curve_brainpoolP512r1.c"

#include "hecdsa/hecdsa256_secp256k1.c"
#include "hecdsa/hecdsa256_brainpool256r1.c"
#include "hecdsa/hecdsa_bin.c"
#include "hecdsa/hecdsa_bin_curve.c"
