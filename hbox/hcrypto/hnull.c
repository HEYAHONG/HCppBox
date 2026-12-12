/***************************************************************
 * Name:      hnull.c
 * Purpose:   实现hnull接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* NULL密码：直接复制，兼容OpenSSL NULL cipher。 */
#include "hnull.h"
#include "string.h"

static int hnull_cipher(const uint8_t *in,uint8_t *out,size_t length)
{
    if(length==0)
    {
        return 0;
    }
    if((in==NULL) || (out==NULL))
    {
        return -1;
    }
    memmove(out,in,length);
    return 0;
}

int hnull_encrypt(const uint8_t *in,uint8_t *out,size_t length)
{
    return hnull_cipher(in,out,length);
}

int hnull_decrypt(const uint8_t *in,uint8_t *out,size_t length)
{
    return hnull_cipher(in,out,length);
}
