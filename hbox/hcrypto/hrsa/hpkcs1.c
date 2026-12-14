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

/*
 * 常量时间辅助函数:条件/掩码均为0或1,不使用依赖数据内容的分支。
 */
static inline uint32_t hpkcs1_ct_u8_is_zero(uint8_t value)
{
    uint32_t difference=(uint32_t)value;
    uint32_t nonzero=(difference | (0u-difference)) >> 31;
    return nonzero ^ 1u;
}

static inline uint32_t hpkcs1_ct_size_eq(size_t left,size_t right)
{
    size_t difference=left^right;
    size_t nonzero=(difference | ((size_t)0-difference)) >> (sizeof(size_t)*8-1);
    return (uint32_t)(nonzero ^ 1u);
}

static inline uint32_t hpkcs1_ct_size_le(size_t left,size_t right)
{
    /*
     * left/right 均来自数据块长度与索引,差值远小于2^(位宽-1),
     * 因此无符号减法的最高位可表示是否产生借位(left<right)。
     */
    size_t difference=left-right;
    uint32_t less=(uint32_t)(difference >> (sizeof(size_t)*8-1));
    return less | hpkcs1_ct_size_eq(left,right);
}

static inline size_t hpkcs1_ct_select_size(uint32_t condition,size_t if_true,size_t if_false)
{
    size_t mask=(size_t)0-(size_t)(condition & 1u);
    return if_false ^ ((if_true^if_false)&mask);
}

/*
 * BT=2用于解密路径,填充内容来自解密结果,必须常量时间检查。
 *
 * 固定扫描data_block[2..data_block_length-1],不因内容提前退出;
 * 用掩码选择首个0x00的位置(分隔符),并在扫描结束后一次性判定
 * 前缀、分隔符位置与PS最小长度。仅当判定合法时写入输出,
 * 非法时不修改调用者提供的data_ptr/length_ptr。
 *
 * 调用者保证data_block非NULL且data_block_length>3+HPKCS1_PS_MIN_LENGTH,
 * 故data_block_length-2不会下溢。data_block[1]可能不是BT=2,
 * 其判定已纳入合法性掩码,调用者无需在分派处检查。
 */
static bool hpkcs1_check_padding_type2_constant_time(const uint8_t *data_block,size_t data_block_length,const uint8_t **data_ptr,size_t *length_ptr,bool require_min_ps)
{
    uint32_t found=0;
    size_t separator=0;
    for(size_t i=2; i<data_block_length; i++)
    {
        uint32_t is_zero=hpkcs1_ct_u8_is_zero(data_block[i]);
        /*
         * 仅第一次出现的0x00生效,后续0x00不会覆盖分隔符位置。
         */
        uint32_t select=is_zero & (found^1u);
        separator=hpkcs1_ct_select_size(select,i,separator);
        found|=is_zero;
    }

    /*
     * 合法条件:首字节为0、BT=2、存在0x00分隔符、
     * 分隔符不位于最后一个字节(至少1字节数据)。
     */
    uint32_t valid=hpkcs1_ct_u8_is_zero(data_block[0])
                   & hpkcs1_ct_size_eq((size_t)data_block[1],(size_t)HPKCS1_BT_TYPE_2)
                   & found
                   & hpkcs1_ct_size_le(separator,data_block_length-2);
    if(require_min_ps)
    {
        /*
         * 仅在要求时检查PS长度下限(分隔符位置>=2+HPKCS1_PS_MIN_LENGTH)。
         */
        valid&=hpkcs1_ct_size_le((size_t)(2+HPKCS1_PS_MIN_LENGTH),separator);
    }

    if(valid==0)
    {
        return false;
    }

    if(data_ptr!=NULL)
    {
        (*data_ptr)=&data_block[separator+1];
    }
    if(length_ptr!=NULL)
    {
        (*length_ptr)=data_block_length-(separator+1);
    }
    return true;
}

static bool hpkcs1_check_padding_internal(const uint8_t *data_block,size_t data_block_length,const uint8_t **data_ptr,size_t *length_ptr,uint8_t expected_bt,bool require_min_ps,bool any_bt)
{
    bool ret=false;
    if(data_block==NULL || hpkcs1_data_block_max_data_length(data_block_length)==0 )
    {
        return ret;
    }

    /*
     * 指定expected_bt为BT=2时无条件走常量时间路径,分派不读取解密后的data_block[1];
     * 若实际BT不是2,由常量时间函数内部将其纳入合法性掩码,避免通过分支泄漏BT值。
     * any_bt模式(多类型公开数据校验)保持原语义:实际为BT=2时走常量时间路径,
     * 否则走旧路径。BT=0/BT=1用于签名/验签,数据公开,逻辑与结果不变。
     */
    if(!any_bt)
    {
        if(expected_bt==HPKCS1_BT_TYPE_2)
        {
            return hpkcs1_check_padding_type2_constant_time(data_block,data_block_length,data_ptr,length_ptr,require_min_ps);
        }
    }
    else if(data_block[1]==HPKCS1_BT_TYPE_2)
    {
        return hpkcs1_check_padding_type2_constant_time(data_block,data_block_length,data_ptr,length_ptr,require_min_ps);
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
