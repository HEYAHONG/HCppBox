/***************************************************************
 * Name:      hrsa.c
 * Purpose:   实现hrsa接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-08-21
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hrsa.h"

#include "hrsa/hrsa1024.c"
#include "hrsa/hrsa2048.c"
#include "hrsa/hrsa3072.c"
#include "hrsa/hrsa4096.c"
#include "hrsa/hrsa_key.c"
#include "hrsa/hpkcs1.c"
#include "hrsa/hpss.c"
#include "hrsa/hoaep.c"
#include "hrsa/hrsa_kem.c"
#include "hrsa/hrsa_keygen.c"
#include "hrsa/hrsa_dynamic.c"
