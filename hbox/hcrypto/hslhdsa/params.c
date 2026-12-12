/*
 * SLH-DSA(FIPS 205 Section 11 Table 2)参数集。
 */
#ifndef HSLHDSA_PARAMS_C
#define HSLHDSA_PARAMS_C
#include "params.h"

static const hslhdsa_params_t hslhdsa_params_sha2_128s=
{
    16,63,7,9,12,14,30,false,true,
    32,64,48,7856,21,7,2,35
};

static const hslhdsa_params_t hslhdsa_params_sha2_128f=
{
    16,66,22,3,6,33,34,false,true,
    32,64,48,17088,25,8,1,35
};

static const hslhdsa_params_t hslhdsa_params_sha2_192s=
{
    24,63,7,9,14,17,39,false,true,
    48,96,72,16224,30,7,2,51
};

static const hslhdsa_params_t hslhdsa_params_sha2_192f=
{
    24,66,22,3,8,33,42,false,true,
    48,96,72,35664,33,8,1,51
};

static const hslhdsa_params_t hslhdsa_params_sha2_256s=
{
    32,64,8,8,14,22,47,false,true,
    64,128,96,29792,39,7,1,67
};

static const hslhdsa_params_t hslhdsa_params_sha2_256f=
{
    32,68,17,4,9,35,49,false,true,
    64,128,96,49856,40,8,1,67
};

static const hslhdsa_params_t hslhdsa_params_shake_128s=
{
    16,63,7,9,12,14,30,true,false,
    32,64,48,7856,21,7,2,35
};

static const hslhdsa_params_t hslhdsa_params_shake_128f=
{
    16,66,22,3,6,33,34,true,false,
    32,64,48,17088,25,8,1,35
};

static const hslhdsa_params_t hslhdsa_params_shake_192s=
{
    24,63,7,9,14,17,39,true,false,
    48,96,72,16224,30,7,2,51
};

static const hslhdsa_params_t hslhdsa_params_shake_192f=
{
    24,66,22,3,8,33,42,true,false,
    48,96,72,35664,33,8,1,51
};

static const hslhdsa_params_t hslhdsa_params_shake_256s=
{
    32,64,8,8,14,22,47,true,false,
    64,128,96,29792,39,7,1,67
};

static const hslhdsa_params_t hslhdsa_params_shake_256f=
{
    32,68,17,4,9,35,49,true,false,
    64,128,96,49856,40,8,1,67
};

#endif /* HSLHDSA_PARAMS_C */
