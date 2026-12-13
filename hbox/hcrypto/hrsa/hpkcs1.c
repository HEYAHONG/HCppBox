/***************************************************************
 * Name:      hpkcs1.c
 * Purpose:   实现hpkcs1接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-08-22
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hpkcs1.h"
#include "../hsecurezero.h"

#ifndef HPKCS1_RAND
#define HPKCS1_RAND hpkcs1_rand
#include "hdefaults.h"
static int hpkcs1_rand(void)
{
    uint32_t value=0;
    if(hgetrandom(&value,sizeof(value),0) != (hgetrandom_ssize_t)sizeof(value))
    {
        return -1;
    }
    return (int)(value % 0x100u);
}
#endif // HPKCS1_RAND

size_t hpkcs1_data_block_max_data_length(size_t data_block_length)
{
    if(data_block_length <= (3+HPKCS1_PS_MIN_LENGTH))
    {
        return 0;
    }
    return data_block_length- (3+HPKCS1_PS_MIN_LENGTH);
}

bool hpkcs1_padding(uint8_t *data_block,size_t data_block_length,const uint8_t *data,size_t data_length,uint8_t bt_type)
{
    bool ret=false;
    if(data_block==NULL || data==NULL || data_length==0 || data_length > hpkcs1_data_block_max_data_length(data_block_length))
    {
        return ret;
    }
    ret=true;
    data_block[0]=0;
    data_block[1]=bt_type;
    size_t ps_length=data_block_length-3-data_length;
    switch(bt_type)
    {
    case HPKCS1_BT_TYPE_0:
    {
        memset(&data_block[2],0,ps_length);
        if(data[0]==0)
        {
            /*
             * 第一个字节为0,填充将失败
             */
            ret=false;
            break;
        }
    }
    break;
    case HPKCS1_BT_TYPE_1:
    {
        for(size_t i=0; i<ps_length; i++)
        {
            data_block[2+i]=0xFF;
        }
    }
    break;
    case HPKCS1_BT_TYPE_2:
    default:
    {
        for(size_t i=0; i<ps_length;)
        {
            int rand_value=HPKCS1_RAND();
            if(rand_value<0)
            {
                hsecure_zero(data_block,data_block_length);
                return false;
            }
            uint8_t temp=(uint8_t)rand_value;
            if(temp==0)
            {
                continue;
            }
            data_block[2+i]=temp;
            i++;
        }
    }
    break;
    }
    data_block[2+ps_length]=0;
    memcpy(&data_block[3+ps_length],data,data_length);

    return ret;
}

static bool hpkcs1_check_padding_internal(const uint8_t *data_block,size_t data_block_length,const uint8_t **data_ptr,size_t *length_ptr,uint8_t expected_bt,bool require_min_ps,bool any_bt)
{
    bool ret=false;
    if(data_block==NULL || hpkcs1_data_block_max_data_length(data_block_length)==0 )
    {
        return ret;
    }

    if(data_block[0]!=0)
    {
        return ret;
    }

    if(!any_bt && data_block[1]!=expected_bt)
    {
        return ret;
    }

    if(!(data_block[1]==HPKCS1_BT_TYPE_0 || data_block[1]==HPKCS1_BT_TYPE_1 || data_block[1]==HPKCS1_BT_TYPE_2))
    {
        return ret;
    }

    switch(data_block[1])
    {
    case HPKCS1_BT_TYPE_0:
    {
        for(size_t i=2; i<data_block_length; i++)
        {
            if(data_block[i]!=0)
            {
                if(data_ptr!=NULL)
                {
                    (*data_ptr)=&data_block[i];
                }
                if(length_ptr!=NULL)
                {
                    (*length_ptr)=data_block_length-i;
                }
                ret=true;
                break;
            }
        }
    }
    break;
    case HPKCS1_BT_TYPE_1:
    {
        /*
         * BT=1要求PS全部为0xFF,遇到首个非0xFF字节后必须紧跟0x00作为结束符,
         * 否则视为非法填充。
         */
        size_t i=2;
        while((i<data_block_length) && (data_block[i]==0xFF))
        {
            i++;
        }
        if(i>=data_block_length-1)
        {
            /*
             * 未找到0x00结束符,或者结束符位于最后一个字节(数据为空)
             */
            break;
        }
        if(data_block[i]!=0)
        {
            /*
             * PS中包含非0xFF字节
             */
            break;
        }
        if(require_min_ps && ((i-2)<HPKCS1_PS_MIN_LENGTH))
        {
            break;
        }
        i++;
        if(data_ptr!=NULL)
        {
            (*data_ptr)=&data_block[i];
        }
        if(length_ptr!=NULL)
        {
            (*length_ptr)=data_block_length-i;
        }
        ret=true;
    }
    break;
    case HPKCS1_BT_TYPE_2:
    default:
    {
        for(size_t i=2; i<data_block_length; i++)
        {
            if(i==data_block_length-1)
            {
                break;
            }

            if(data_block[i]==0)
            {
                /*
                 * 找到0x00作为填充内容的结束,PS中的非0字节不受限制
                 */
                if(require_min_ps && ((i-2)<HPKCS1_PS_MIN_LENGTH))
                {
                    break;
                }
                i++;
                if(data_ptr!=NULL)
                {
                    (*data_ptr)=&data_block[i];
                }
                if(length_ptr!=NULL)
                {
                    (*length_ptr)=data_block_length-i;
                }
                ret=true;
                break;
            }
        }
    }
    break;
    }

    return ret;
}

bool hpkcs1_check_padding(const uint8_t *data_block,size_t data_block_length,const uint8_t **data_ptr,size_t *length_ptr)
{
    return hpkcs1_check_padding_internal(data_block,data_block_length,data_ptr,length_ptr,0,false,true);
}

bool hpkcs1_check_padding_ex(const uint8_t *data_block,size_t data_block_length,const uint8_t **data_ptr,size_t *length_ptr,uint8_t expected_bt,bool require_min_ps)
{
    if(!(expected_bt==HPKCS1_BT_TYPE_0 || expected_bt==HPKCS1_BT_TYPE_1 || expected_bt==HPKCS1_BT_TYPE_2))
    {
        return false;
    }
    return hpkcs1_check_padding_internal(data_block,data_block_length,data_ptr,length_ptr,expected_bt,require_min_ps,false);
}
