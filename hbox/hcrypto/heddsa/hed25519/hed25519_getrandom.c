/***************************************************************
 * Name:      hed25519_getrandom.c
 * Purpose:   实现hed25519_getrandom接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-08-19
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hed25519_getrandom.h"
#include "../../hsecurezero.h"

bool hed25519_rand_bytes(void *buffer,size_t length)
{
    if((buffer==NULL) || (length==0))
    {
        return false;
    }
    if((intptr_t)HED25519_GETRANDOM(buffer,length,0) != (intptr_t)length)
    {
        hsecure_zero(buffer,length);
        return false;
    }
    return true;
}

int hed25519_rand(void)
{
    uint32_t value=0;
    if(!hed25519_rand_bytes(&value,sizeof(value)))
    {
        return -1;
    }
    return (int)(value%(uint32_t)HED25519_RAND_MAX);
}


