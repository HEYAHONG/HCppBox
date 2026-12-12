/***************************************************************
 * Name:      hcrypto.c
 * Purpose:   实现hcrypto接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-04-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/

#define HCRYPTO_IMPLEMENTATION  1

#include "hcrypto.h"

#include "hcrypto/hbignum.c"

#include "hcrypto/hbase16.c"
#include "hcrypto/hbase64.c"
#include "hcrypto/hasn1.c"
#include "hcrypto/hblockmode.c"
#include "hcrypto/haead.c"
#include "hcrypto/hascon.c"
#include "hcrypto/haes.c"
#include "hcrypto/haes_ocb.c"
#include "hcrypto/haes_siv.c"
#include "hcrypto/haes_gcm_siv.c"
#include "hcrypto/haes_wrap.c"
#include "hcrypto/haes_cts.c"
#include "hcrypto/haes_cbc_hmac.c"
#include "hcrypto/hdes.c"
#include "hcrypto/hdesx.c"
#include "hcrypto/hdes3_wrap.c"
#include "hcrypto/hblowfish.c"
#include "hcrypto/hcast5.c"
#include "hcrypto/hidea.c"
#include "hcrypto/hrc5.c"
#include "hcrypto/hseed.c"
#include "hcrypto/hccm.c"
#include "hcrypto/hnull.c"
#include "hcrypto/hpkcs12.c"
#include "hcrypto/hrc4.c"
#include "hcrypto/hrc4_hmac_md5.c"
#include "hcrypto/hchacha20.c"
#include "hcrypto/hbcc.c"
#include "hcrypto/hlrc.c"
#include "hcrypto/hcrc.c"
#include "hcrypto/hmd5.c"
#include "hcrypto/hmd5sha1.c"
#include "hcrypto/hsha.c"
#include "hcrypto/hblake2.c"
#include "hcrypto/hripemd160.c"
#include "hcrypto/hsm3.c"
#include "hcrypto/hmd4.c"
#include "hcrypto/hsm4.c"
#include "hcrypto/haria.c"
#include "hcrypto/hcamellia.c"
#include "hcrypto/hrc2.c"
#include "hcrypto/hhpke.c"
#include "hcrypto/hmlkem.c"
#include "hcrypto/hmldsa.c"
#include "hcrypto/hlms.c"
#include "hcrypto/hslhdsa.c"
#include "hcrypto/hhmac.c"
#include "hcrypto/hpoly1305.c"
#include "hcrypto/hecdsa.c"
#include "hcrypto/hdsa.c"
#include "hcrypto/hsm2.c"
#include "hcrypto/heddsa.c"
#include "hcrypto/hx25519.c"
#include "hcrypto/hx448.c"
#include "hcrypto/hrsa.c"
#include "hcrypto/hx509.c"
#include "hcrypto/hrng.c"

