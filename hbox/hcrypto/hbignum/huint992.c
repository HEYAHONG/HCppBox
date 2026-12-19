/***************************************************************
 * Name:      huint992.c
 * Purpose:   实现huint992接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2025-04-23
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "huint992.h"

void huint992_load(huint992_t *num,const uint8_t *bytes,size_t bytes_count)
{
    if(num==NULL || bytes==NULL)
    {
        return;
    }
    size_t max_index=0;
    //将已有字节赋值
    for(size_t i=0; i<bytes_count;)
    {
        uint32_t val=0;
        size_t bytes_remain=bytes_count-i;
        if(bytes_remain >= 4)
        {
            val<<=8;
            val+=bytes[i+3];
        }
        if(bytes_remain >= 3)
        {
            val<<=8;
            val+=bytes[i+2];
        }
        if(bytes_remain >= 2)
        {
            val<<=8;
            val+=bytes[i+1];
        }
        if(bytes_remain >= 1)
        {
            val<<=8;
            val+=bytes[i+0];
        }
        {
            size_t index=(i/sizeof(num->val[0]));
            if(index < (sizeof(num->val)/sizeof(num->val[0])))
            {
                num->val[index]=val;
            }
            max_index=index;
        }
        if(bytes_remain >= sizeof(num->val[0]))
        {
            i+=sizeof(num->val[0]);
        }
        else
        {
            i+=bytes_remain;
        }
    }

    //清零剩余值
    size_t clear_start=(bytes_count==0)?0:(max_index+1);
    for(size_t i=clear_start; i< (sizeof(num->val)/sizeof(num->val[0])); i++)
    {
        num->val[i]=0;
    }
}

void huint992_load_be(huint992_t *num,const uint8_t *bytes,size_t bytes_count)
{
    if(num==NULL || bytes==NULL)
    {
        return;
    }
    size_t max_index=0;
    if(bytes_count > sizeof(num->val))
    {
        //丢弃高位
        size_t bytes_overflow=bytes_count-sizeof(huint992_t);
        bytes+=bytes_overflow;
        bytes_count-=bytes_overflow;
    }
    //将已有字节赋值
    for(size_t i=0; i<bytes_count;)
    {
        uint32_t val=0;
        size_t bytes_remain=bytes_count-i;
        if(bytes_remain >= 4)
        {
            val<<=8;
            val+=bytes[(bytes_count-1-i)-3];
        }
        if(bytes_remain >= 3)
        {
            val<<=8;
            val+=bytes[(bytes_count-1-i)-2];
        }
        if(bytes_remain >= 2)
        {
            val<<=8;
            val+=bytes[(bytes_count-1-i)-1];
        }
        if(bytes_remain >= 1)
        {
            val<<=8;
            val+=bytes[(bytes_count-1-i)-0];
        }
        {
            size_t index=(i/sizeof(num->val[0]));
            if(index < (sizeof(num->val)/sizeof(num->val[0])))
            {
                num->val[index]=val;
            }
            max_index=index;
        }
        if(bytes_remain >= sizeof(num->val[0]))
        {
            i+=sizeof(num->val[0]);
        }
        else
        {
            i+=bytes_remain;
        }
    }

    //清零剩余值
    size_t clear_start=(bytes_count==0)?0:(max_index+1);
    for(size_t i=clear_start; i< (sizeof(num->val)/sizeof(num->val[0])); i++)
    {
        num->val[i]=0;
    }
}

void huint992_load_uint32(huint992_t *num,uint32_t uint32_num)
{
    if(num==NULL)
    {
        return;
    }
    num->val[0]=uint32_num;

    //清零剩余值
    for(size_t i=(1); i< (sizeof(num->val)/sizeof(num->val[0])); i++)
    {
        num->val[i]=0;
    }
}

void huint992_load_uint64(huint992_t *num,uint64_t uint64_num)
{
    if(num==NULL)
    {
        return;
    }
    num->val[0]=((uint64_num>>0)&0xFFFFFFFF);
    num->val[1]=((uint64_num>>32)&0xFFFFFFFF);

    //清零剩余值
    for(size_t i=(2); i< (sizeof(num->val)/sizeof(num->val[0])); i++)
    {
        num->val[i]=0;
    }
}

void huint992_store(huint992_t *num,uint8_t *bytes,size_t bytes_count)
{
    if(num==NULL || bytes==NULL)
    {
        return;
    }
    for(size_t i=0; i< (sizeof(num->val)/sizeof(num->val[0])); i++)
    {
        if(sizeof(num->val[0])*i >= bytes_count)
        {
            break;
        }
        size_t bytes_remain=bytes_count-sizeof(num->val[0])*i;
        if(bytes_remain >=1)
        {
            bytes[sizeof(num->val[0])*i+0]=((num->val[i] >> 0)&0xFF);
        }
        if(bytes_remain >=2)
        {
            bytes[sizeof(num->val[0])*i+1]=((num->val[i] >> 8)&0xFF);
        }
        if(bytes_remain >=3)
        {
            bytes[sizeof(num->val[0])*i+2]=((num->val[i] >> 16)&0xFF);
        }
        if(bytes_remain >=4)
        {
            bytes[sizeof(num->val[0])*i+3]=((num->val[i] >> 24)&0xFF);
        }
    }
}

void huint992_store_be(huint992_t *num,uint8_t *bytes,size_t bytes_count)
{
    if(num==NULL || bytes==NULL)
    {
        return;
    }
    if(bytes_count > sizeof(num->val))
    {
        //高位置零
        size_t bytes_overflow=bytes_count-sizeof(huint992_t);
        memset(bytes,0,bytes_overflow);
        bytes+=bytes_overflow;
        bytes_count-=bytes_overflow;
    }
    for(size_t i=0; i< (sizeof(num->val)/sizeof(num->val[0])); i++)
    {
        if(sizeof(num->val[0])*i >= bytes_count)
        {
            break;
        }
        size_t bytes_remain=bytes_count-sizeof(num->val[0])*i;
        if(bytes_remain >=1)
        {
            bytes[(bytes_count-1)-sizeof(num->val[0])*i-0]=((num->val[i] >> 0)&0xFF);
        }
        if(bytes_remain >=2)
        {
            bytes[(bytes_count-1)-sizeof(num->val[0])*i-1]=((num->val[i] >> 8)&0xFF);
        }
        if(bytes_remain >=3)
        {
            bytes[(bytes_count-1)-sizeof(num->val[0])*i-2]=((num->val[i] >> 16)&0xFF);
        }
        if(bytes_remain >=4)
        {
            bytes[(bytes_count-1)-sizeof(num->val[0])*i-3]=((num->val[i] >> 24)&0xFF);
        }
    }
}

void huint992_store_uint32(const huint992_t *num,uint32_t* uint32_num)
{
    if(num==NULL || uint32_num ==NULL)
    {
        return;
    }
    (*uint32_num)=num->val[0];
}

void huint992_store_uint64(const huint992_t *num,uint64_t* uint64_num)
{
    if(num==NULL || uint64_num ==NULL)
    {
        return;
    }
    (*uint64_num)=num->val[0]+(((uint64_t)num->val[1]) << 32);
}

void huint992_copy(huint992_t *dst,const huint992_t *src)
{
    if(dst==NULL || src==NULL)
    {
        return;
    }
    for(size_t i=0; i< (sizeof(dst->val)/sizeof(dst->val[0])); i++)
    {
        dst->val[i]=src->val[i];
    }
}

void huint992_bitwise_not(huint992_t *dst,const huint992_t *src)
{
    if(dst==NULL || src==NULL)
    {
        return;
    }
    for(size_t i=0; i< (sizeof(dst->val)/sizeof(dst->val[0])); i++)
    {
        dst->val[i]=(~src->val[i]);
    }
}

void huint992_bitwise_and(huint992_t *dst,const huint992_t *src1,const huint992_t *src2)
{
    if(dst==NULL || src1==NULL || src2==NULL)
    {
        return;
    }
    for(size_t i=0; i< (sizeof(dst->val)/sizeof(dst->val[0])); i++)
    {
        dst->val[i]=(src1->val[i] & src2->val[i]);
    }
}

void huint992_bitwise_or(huint992_t *dst,const huint992_t *src1,const huint992_t *src2)
{
    if(dst==NULL || src1==NULL || src2==NULL)
    {
        return;
    }
    for(size_t i=0; i< (sizeof(dst->val)/sizeof(dst->val[0])); i++)
    {
        dst->val[i]=(src1->val[i] | src2->val[i]);
    }
}

void huint992_bitwise_xor(huint992_t *dst,const huint992_t *src1,const huint992_t *src2)
{
    if(dst==NULL || src1==NULL || src2==NULL)
    {
        return;
    }
    for(size_t i=0; i< (sizeof(dst->val)/sizeof(dst->val[0])); i++)
    {
        dst->val[i]=(src1->val[i] ^ src2->val[i]);
    }
}

int huint992_compare(const huint992_t *src1,const huint992_t *src2)
{
    if(src1==NULL || src2==NULL)
    {
        return -2;
    }
    for(int i=((sizeof(src1->val)/sizeof(src2->val[0]))-1); i>=0 ; i--)
    {
        if(src1->val[i] > src2->val[i])
        {
            return 1;
        }
        if(src1->val[i] < src2->val[i])
        {
            return -1;
        }
    }
    return 0;
}

void huint992_complement(huint992_t *dst,const huint992_t *src)
{
    if(dst==NULL || src==NULL)
    {
        return;
    }
    //取反
    huint992_bitwise_not(dst,src);

    //加1
    uint64_t temp=0;
    for(size_t i=0; i< (sizeof(dst->val)/sizeof(dst->val[0])); i++)
    {
        if(i==0)
        {
            temp+=((uint64_t)dst->val[i])+1;
            dst->val[i]=(uint32_t)temp;
            temp>>=32;
        }
        else
        {
            temp+=((uint64_t)dst->val[i]);
            dst->val[i]=(uint32_t)temp;
            temp>>=32;
        }
    }
}

static size_t huint992_left_shift_internal(huint992_t *dst,const huint992_t *src,size_t bits)
{
    if(dst==NULL || src==NULL)
    {
        return 0;
    }

    size_t bit_shift=sizeof(uint32_t)*8;
    if(bit_shift>bits)
    {
        bit_shift=bits;
    }

    uint64_t temp=0;
    for(size_t i=0; i< (sizeof(dst->val)/sizeof(dst->val[0])); i++)
    {
        temp=((((uint64_t)src->val[i]) << (bit_shift)) | temp);
        dst->val[i]=(uint32_t)temp;
        temp >>= (sizeof(uint32_t)*8);
    }

    return bit_shift;
}

void huint992_left_shift(huint992_t *dst,const huint992_t *src,size_t bits)
{
    if(dst==NULL || src==NULL)
    {
        return;
    }

    if(bits >= HUINT992_BITS_COUNT)
    {
        //大于等于大数的位数，直接置0
        huint992_load_uint32(dst,0);
        return;
    }

    huint992_copy(dst,src);

    while(bits > 0)
    {
        bits-=huint992_left_shift_internal(dst,dst,bits);
    }
}

static size_t huint992_right_shift_internal(huint992_t *dst,const huint992_t *src,size_t bits)
{
    if(dst==NULL || src==NULL)
    {
        return 0;
    }

    size_t bit_shift=sizeof(uint32_t)*8;
    if(bit_shift>bits)
    {
        bit_shift=bits;
    }

    uint64_t temp=0;
    for(int i=((sizeof(dst->val)/sizeof(dst->val[0]))-1); i>=0 ; i--)
    {
        temp = (((((uint64_t)src->val[i]) << (sizeof(uint32_t)*8)) >> (bit_shift)) | temp);
        dst->val[i]=(uint32_t)(temp >> (sizeof(uint32_t)*8));
        temp <<= (sizeof(uint32_t)*8);
    }

    return bit_shift;
}


void huint992_right_shift(huint992_t *dst,const huint992_t *src,size_t bits)
{
    if(dst==NULL || src==NULL)
    {
        return;
    }

    if(bits >= HUINT992_BITS_COUNT)
    {
        //大于等于大数的位数，直接置0
        huint992_load_uint32(dst,0);
        return;
    }

    huint992_copy(dst,src);

    while(bits > 0)
    {
        bits-=huint992_right_shift_internal(dst,dst,bits);
    }
}

void huint992_bit_set(huint992_t *dst,size_t bits)
{
    if(dst!=NULL)
    {
        if(bits >= HUINT992_BITS_COUNT)
        {
            return;
        }

        dst->val[bits/(sizeof(dst->val[0])*8)] |= (1ULL << (bits%(sizeof(dst->val[0])*8)));
    }
}

void huint992_bit_clear(huint992_t *dst,size_t bits)
{
    if(dst!=NULL)
    {
        if(bits >= HUINT992_BITS_COUNT)
        {
            return;
        }

        dst->val[bits/(sizeof(dst->val[0])*8)] &= (~(1ULL << (bits%(sizeof(dst->val[0])*8))));
    }
}

bool huint992_bit(const huint992_t *dst,size_t bits)
{
    if(dst!=NULL)
    {
        if(bits >= HUINT992_BITS_COUNT)
        {
            return false;
        }

        return 0!=(dst->val[bits/(sizeof(dst->val[0])*8)] & (1ULL << (bits%(sizeof(dst->val[0])*8))));
    }

    return false;
}

size_t huint992_clz(const huint992_t *dst)
{
    if(dst!=NULL)
    {
        size_t index_start=0;
        for(size_t i=0; i<sizeof(dst->val)/sizeof(dst->val[0]); i++)
        {
            if(dst->val[sizeof(dst->val)/sizeof(dst->val[0])-1-i]!=0)
            {
                break;
            }
            index_start+=(sizeof(dst->val[0])*8);
        }

        for(size_t i=index_start; i < HUINT992_BITS_COUNT; i++)
        {
            if(huint992_bit(dst,HUINT992_BITS_COUNT-1-i))
            {
                return i;
            }
        }
    }

    return HUINT992_BITS_COUNT;
}

size_t huint992_ctz(const huint992_t *dst)
{
    if(dst!=NULL)
    {
        size_t index_start=0;
        for(size_t i=0; i<sizeof(dst->val)/sizeof(dst->val[0]); i++)
        {
            if(dst->val[i]!=0)
            {
                break;
            }
            index_start+=(sizeof(dst->val[0])*8);
        }

        for(size_t i=index_start; i < HUINT992_BITS_COUNT; i++)
        {
            if(huint992_bit(dst,i))
            {
                return i;
            }
        }
    }

    return HUINT992_BITS_COUNT;
}

bool huint992_t_is_zero(const huint992_t * src)
{
    bool ret=false;
    if(src==NULL)
    {
        return ret;
    }
    for(size_t i=0; i< sizeof(src->val)/sizeof(src->val[0]); i++)
    {
        if(i==0)
        {
            ret=(src->val[0]==0);
        }
        else
        {
            ret=(src->val[i]==0);
        }

        if(!ret)
        {
            break;
        }
    }

    return ret;
}

bool huint992_t_is_one(const huint992_t * src)
{
    bool ret=false;
    if(src==NULL)
    {
        return ret;
    }
    for(size_t i=0; i< sizeof(src->val)/sizeof(src->val[0]); i++)
    {
        if(i==0)
        {
            ret=(src->val[0]==1);
        }
        else
        {
            ret=(src->val[i]==0);
        }

        if(!ret)
        {
            break;
        }
    }

    return ret;
}

void huint992_add(huint992_t *dst,const huint992_t *src1,const huint992_t *src2)
{
    if(dst==NULL || src1==NULL || src2 == NULL)
    {
        return;
    }

    uint64_t temp=0;
    for(size_t i=0; i< (sizeof(dst->val)/sizeof(dst->val[0])); i++)
    {
        temp=((uint64_t)src1->val[i])+src2->val[i]+temp;
        dst->val[i]=(uint32_t)temp;
        temp>>=32;
    }
}

void huint992_sub(huint992_t *dst,const huint992_t *src1,const huint992_t *src2)
{
    if(dst==NULL || src1==NULL || src2 == NULL)
    {
        return;
    }

    //求补码
    huint992_complement(dst,src2);

    //对补码进行加
    huint992_add(dst,dst,src1);
}

void huint992_mul(huint992_t *state,huint992_t *dst,const huint992_t *src1,const huint992_t *src2)
{
    if(state == NULL || dst==NULL || src1==NULL || src2 == NULL)
    {
        return;
    }

    huint992_load_uint32(dst,0);
    size_t max_index=0;
    size_t min_index=0;
    for(size_t i=0; i<sizeof(src2->val)/sizeof(src2->val[0]); i++)
    {
        if(src2->val[i]!=0)
        {
            min_index=i;
            break;
        }
    }
    for(size_t i=0; i<sizeof(src2->val)/sizeof(src2->val[0]); i++)
    {
        if(src2->val[sizeof(src2->val)/sizeof(src2->val[0])-1-i]!=0)
        {
            max_index=sizeof(src2->val)/sizeof(src2->val[0])-1-i;
            break;
        }
    }
    for(size_t i=min_index; i<=max_index; i++)
    {
        uint64_t temp=0;
        for(size_t k=0; k<i; k++)
        {
            state->val[k]=0;
        }
        for(size_t j=0; j<(sizeof(src1->val)/sizeof(src1->val[0])); j++)
        {
            if(i+j >= (sizeof(state->val)/sizeof(state->val[0])))
            {
                break;
            }
            temp+=src1->val[j]*((uint64_t)src2->val[i]);
            state->val[i+j]=temp;
            temp>>=(sizeof(state->val[0])*8);
        }
        huint992_add(dst,dst,state);
    }
}

void huint992_mul_with_stack(huint992_t *dst,const huint992_t *src1,const huint992_t *src2)
{
    huint992_t state;

    huint992_mul(&state,dst,src1,src2);
}

void huint992_mul_with_external_state(huint992_state_t *state,huint992_t *dst,const huint992_t *src1,const huint992_t *src2)
{
    if(state==NULL)
    {
        return;
    }

    huint992_mul(&state->state[0],dst,src1,src2);
}

void huint992_div(huint992_t *state,huint992_t *state1,huint992_t *state2,huint992_t *dst,const huint992_t *src1,const huint992_t *src2)
{
    if(state == NULL || state1==NULL || state2== NULL || dst==NULL || src1==NULL || src2 == NULL)
    {
        return;
    }


    huint992_load_uint32(dst,0);
    if(huint992_compare(src2,dst)==0 )
    {
        huint992_load_uint32(state,0);
        //除0错误
        return;
    }

    if(huint992_compare(src2,src1) > 0)
    {
        //除数大于被除数
        huint992_copy(state,src1);
        huint992_load_uint32(dst,0);
        return;
    }

    size_t clz1=huint992_clz(src1);
    size_t clz2=huint992_clz(src2);
    if(clz1 > clz2)
    {
        //除数大于被除数
        huint992_copy(state,src1);
        huint992_load_uint32(dst,0);
        return;
    }

    huint992_copy(state,src1);
    size_t last_index=0;
    huint992_left_shift(state1,src2,(clz2-clz1)-last_index);
    for(size_t i=0; i<= clz2-clz1; i++)
    {
        huint992_right_shift_internal(state1,state1,i-last_index);
        last_index=i;
        if(huint992_compare(state,state1) >= 0)
        {
            //被除数大于左移后的除数，直接相减并将相应位置1
            {
                //求补码
                huint992_complement(state2,state1);
                //对补码进行加
                huint992_add(state,state,state2);
            }
            huint992_bit_set(dst,(clz2-clz1)-i);
        }
    }

}

void huint992_div_with_stack(huint992_t *mod,huint992_t *dst,const huint992_t *src1,const huint992_t *src2)
{
    huint992_t state[3]= {0};
    huint992_div(&state[0],&state[1],&state[2],dst,src1,src2);
    if(mod!=NULL)
    {
        huint992_copy(mod,&state[0]);
    }
}

void huint992_div_with_external_state(huint992_state_t * state,huint992_t *mod,huint992_t *dst,const huint992_t *src1,const huint992_t *src2)
{
    if(state==NULL)
    {
        return;
    }
    huint992_div(&state->state[0],&state->state[1],&state->state[2],dst,src1,src2);
    if(mod!=NULL)
    {
        huint992_copy(mod,&state->state[0]);
    }
}

void huint992_power(huint992_t *state,huint992_t *state1,huint992_t *state2,huint992_t *dst,const huint992_t *src1,const huint992_t *src2)
{
    if(state == NULL || state1==NULL || state2== NULL || dst==NULL || src1==NULL || src2 == NULL)
    {
        return;
    }

    huint992_load_uint32(state,0);
    huint992_load_uint32(dst,1);
    if(huint992_compare(src1,state)==0 )
    {
        //底数为0
        huint992_load_uint32(dst,0);
        return;
    }
    if(huint992_compare(src2,state)==0 )
    {
        //任意数的0次方=1
        huint992_load_uint32(dst,1);
        return;
    }

    size_t clz2=huint992_clz(src2);
    huint992_copy(state,src1);
    for(size_t i=0; i<(HUINT992_BITS_COUNT - clz2); i++)
    {
        if(huint992_bit(src2,i))
        {
            //,结果应当乘上当前state的值(将幂函数的指数按照2进制进行拆分成乘法表达式)
            huint992_mul(state1,state2,dst,state);
            huint992_copy(dst,state2);
        }
        //计算state的平方（state的平方相当于state的指数乘2，正好对应src2下一个二进制位）
        huint992_mul(state1,state2,state,state);
        huint992_copy(state,state2);
    }

}

void huint992_power_with_stack(huint992_t *dst,const huint992_t *src1,const huint992_t *src2)
{
    huint992_t state[3]= {0};
    huint992_power(&state[0],&state[1],&state[2],dst,src1,src2);
}

void huint992_power_with_external_state(huint992_state_t * state,huint992_t *dst,const huint992_t *src1,const huint992_t *src2)
{
    if(state==NULL)
    {
        return;
    }
    huint992_power(&state->state[0],&state->state[1],&state->state[2],dst,src1,src2);
}

static bool huint992_mul_checked(huint992_t *dst,const huint992_t *src1,const huint992_t *src2)
{
    if(dst==NULL || src1==NULL || src2==NULL)
    {
        return false;
    }
    const size_t words=sizeof(dst->val)/sizeof(dst->val[0]);
    huint992_t result;
    huint992_load_uint32(&result,0);
    for(size_t i=0; i<words; i++)
    {
        uint32_t factor=src2->val[i];
        if(factor==0)
        {
            continue;
        }
        uint64_t carry=0;
        for(size_t j=0; (i+j)<words; j++)
        {
            uint64_t cur=(uint64_t)src1->val[j]*factor + result.val[i+j] + carry;
            result.val[i+j]=(uint32_t)cur;
            carry=cur>>32;
        }
        if(carry!=0)
        {
            return false;
        }
        for(size_t j=words-i; j<words; j++)
        {
            if(src1->val[j]!=0)
            {
                return false;
            }
        }
    }
    huint992_copy(dst,&result);
    return true;
}

static bool huint992_power_checked(huint992_t *state,huint992_t *state1,huint992_t *state2,huint992_t *dst,const huint992_t *src1,const huint992_t *src2)
{
    if(state==NULL || state1==NULL || state2==NULL || dst==NULL || src1==NULL || src2==NULL)
    {
        return false;
    }

    huint992_load_uint32(state,0);
    huint992_load_uint32(dst,1);
    if(huint992_compare(src1,state)==0)
    {
        huint992_load_uint32(dst,0);
        return true;
    }
    if(huint992_compare(src2,state)==0)
    {
        huint992_load_uint32(dst,1);
        return true;
    }

    size_t exponent_bits=HUINT992_BITS_COUNT-huint992_clz(src2);
    huint992_copy(state,src1);
    for(size_t i=0; i<exponent_bits; i++)
    {
        if(huint992_bit(src2,i))
        {
            if(!huint992_mul_checked(state1,dst,state))
            {
                return false;
            }
            huint992_copy(dst,state1);
        }
        if((i+1)<exponent_bits)
        {
            if(!huint992_mul_checked(state2,state,state))
            {
                return false;
            }
            huint992_copy(state,state2);
        }
    }
    return true;
}

void huint992_root(huint992_t *state,huint992_t *state1,huint992_t *state2,huint992_t *state3,huint992_t *state4,huint992_t *dst,const huint992_t *src,size_t index)
{
    if(state==NULL || state1==NULL || state2==NULL || state3==NULL || state4==NULL || dst==NULL || src==NULL || index == 0)
    {
        return;
    }

    if(index==1)
    {
        huint992_copy(dst,src);
        return;
    }

    huint992_load_uint32(dst,0);
    huint992_load_uint64(state4,index);

    size_t bit_length=HUINT992_BITS_COUNT-huint992_clz(src);
    size_t dst_max_bit=bit_length/index;
    if((bit_length%index)!=0)
    {
        dst_max_bit++;
    }

    if(dst_max_bit>(HUINT992_BITS_COUNT/index))
    {
        if(dst_max_bit>0)
        {
            dst_max_bit--;
        }
    }

    for(size_t i=0; i<=dst_max_bit; i++)
    {
        huint992_bit_set(dst,dst_max_bit-i);
        bool overflow=!huint992_power_checked(state,state1,state2,state3,dst,state4);
        int compare_ret=overflow?1:huint992_compare(state3,src);
        if(compare_ret == 0)
        {
            break;
        }
        if(compare_ret > 0)
        {
            huint992_bit_clear(dst,dst_max_bit-i);
        }
    }

}

void huint992_root_with_stack(huint992_t *dst,const huint992_t *src,size_t index)
{
    huint992_t state[5];
    huint992_root(&state[0],&state[1],&state[2],&state[3],&state[4],dst,src,index);
}

void huint992_root_with_external_state(huint992_state_t * state,huint992_t *dst,const huint992_t *src,size_t index)
{
    if(state==NULL)
    {
        return;
    }
    huint992_root(&state->state[0],&state->state[1],&state->state[2],&state->state[3],&state->state[4],dst,src,index);
}

#define HUINT992_WORDS_COUNT (HUINT992_BITS_COUNT/32)

static uint32_t huint992_mont_n0(uint32_t modulus_low)
{
    uint32_t inv=1;
    for(uint32_t i=0; i<5; i++)
    {
        inv*=(uint32_t)(2U-modulus_low*inv);
    }
    return (uint32_t)(0U-inv);
}

static bool huint992_words_ge(const huint992_t *value,const huint992_t *modulus,size_t words)
{
    for(size_t i=words; i>0; i--)
    {
        if(value->val[i-1]>modulus->val[i-1])
        {
            return true;
        }
        if(value->val[i-1]<modulus->val[i-1])
        {
            return false;
        }
    }
    return true;
}

static void huint992_mod_sub_cond(huint992_t *value,const huint992_t *modulus,bool force,size_t words)
{
    if(!force && !huint992_words_ge(value,modulus,words))
    {
        return;
    }
    uint64_t borrow=0;
    for(size_t i=0; i<words; i++)
    {
        uint64_t sub=(uint64_t)modulus->val[i]+borrow;
        uint64_t cur=value->val[i];
        if(cur<sub)
        {
            value->val[i]=(uint32_t)(cur+0x100000000ULL-sub);
            borrow=1;
        }
        else
        {
            value->val[i]=(uint32_t)(cur-sub);
            borrow=0;
        }
    }
}

static void huint992_mod_double(huint992_t *value,const huint992_t *modulus,size_t words)
{
    uint32_t carry=(uint32_t)(value->val[words-1]>>31);
    for(size_t i=words-1; i>0; i--)
    {
        value->val[i]=(value->val[i]<<1)|(value->val[i-1]>>31);
    }
    value->val[0]<<=1;
    huint992_mod_sub_cond(value,modulus,carry!=0,words);
}

static void huint992_mod_add(huint992_t *value,const huint992_t *addend,const huint992_t *modulus,size_t words)
{
    uint64_t carry=0;
    for(size_t i=0; i<words; i++)
    {
        uint64_t sum=(uint64_t)value->val[i]+addend->val[i]+carry;
        value->val[i]=(uint32_t)sum;
        carry=sum>>32;
    }
    huint992_mod_sub_cond(value,modulus,carry!=0,words);
}

static void huint992_mod_reduce(huint992_t *out,const huint992_t *value,const huint992_t *modulus,size_t words)
{
    for(size_t i=0; i<HUINT992_WORDS_COUNT; i++)
    {
        out->val[i]=0;
    }
    size_t bits=HUINT992_BITS_COUNT-huint992_clz(value);
    for(size_t k=bits; k>0; k--)
    {
        size_t bit_index=k-1;
        uint32_t bit=(value->val[bit_index/32]>>(bit_index%32))&1U;
        uint32_t carry=(uint32_t)(out->val[words-1]>>31);
        for(size_t i=words-1; i>0; i--)
        {
            out->val[i]=(out->val[i]<<1)|(out->val[i-1]>>31);
        }
        out->val[0]=(out->val[0]<<1)|bit;
        huint992_mod_sub_cond(out,modulus,carry!=0,words);
    }
}

static void huint992_mod_mul(huint992_t *out,const huint992_t *a,const huint992_t *b,const huint992_t *modulus,size_t words)
{
    for(size_t i=0; i<HUINT992_WORDS_COUNT; i++)
    {
        out->val[i]=0;
    }
    size_t bits=HUINT992_BITS_COUNT-huint992_clz(b);
    for(size_t k=bits; k>0; k--)
    {
        huint992_mod_double(out,modulus,words);
        if(huint992_bit(b,k-1))
        {
            huint992_mod_add(out,a,modulus,words);
        }
    }
}

static void huint992_mont_enter(huint992_t *value,const huint992_t *modulus,size_t words)
{
    size_t bits=words*32;
    for(size_t i=0; i<bits; i++)
    {
        huint992_mod_double(value,modulus,words);
    }
}

static void huint992_mont_mul(huint992_t *out,const huint992_t *a,const huint992_t *b,const huint992_t *modulus,uint32_t n0,size_t words)
{
    for(size_t i=0; i<HUINT992_WORDS_COUNT; i++)
    {
        out->val[i]=0;
    }
    uint32_t t_high=0;
    for(size_t i=0; i<words; i++)
    {
        uint64_t carry=0;
        uint32_t bi=b->val[i];
        for(size_t j=0; j<words; j++)
        {
            uint64_t sum=(uint64_t)out->val[j]+(uint64_t)a->val[j]*(uint64_t)bi+carry;
            out->val[j]=(uint32_t)sum;
            carry=sum>>32;
        }
        uint64_t high_sum=(uint64_t)t_high+carry;
        t_high=(uint32_t)high_sum;
        uint32_t extra=(uint32_t)(high_sum>>32);

        uint32_t m=(uint32_t)(out->val[0]*n0);
        uint64_t reduce=(uint64_t)out->val[0]+(uint64_t)m*(uint64_t)modulus->val[0];
        carry=reduce>>32;
        for(size_t j=1; j<words; j++)
        {
            uint64_t sum=(uint64_t)out->val[j]+(uint64_t)m*(uint64_t)modulus->val[j]+carry;
            out->val[j-1]=(uint32_t)sum;
            carry=sum>>32;
        }
        uint64_t top=(uint64_t)t_high+carry;
        out->val[words-1]=(uint32_t)top;
        t_high=extra+(uint32_t)(top>>32);
    }
    while(t_high!=0 || huint992_words_ge(out,modulus,words))
    {
        uint64_t borrow=0;
        for(size_t j=0; j<words; j++)
        {
            uint64_t sub=(uint64_t)modulus->val[j]+borrow;
            uint64_t cur=out->val[j];
            if(cur<sub)
            {
                out->val[j]=(uint32_t)(cur+0x100000000ULL-sub);
                borrow=1;
            }
            else
            {
                out->val[j]=(uint32_t)(cur-sub);
                borrow=0;
            }
        }
        if(t_high>=borrow)
        {
            t_high-=(uint32_t)borrow;
        }
        else
        {
            break;
        }
    }
}

static void huint992_power_mod_core(huint992_t *state,huint992_t *state1,huint992_t *state2,huint992_t *state3,huint992_t *dst,const huint992_t *src1,const huint992_t *src2,const huint992_t *src3)
{
    if(state == NULL || state1==NULL || state2== NULL || state3 == NULL || dst==NULL || src1==NULL || src2 == NULL || src3==NULL)
    {
        return;
    }

    huint992_t *base=state;
    huint992_t *modulus=state1;
    huint992_t *result=state2;
    huint992_t *temp=state3;
    huint992_copy(base,src1);
    huint992_copy(modulus,src3);

    if(huint992_t_is_zero(base))
    {
        //底数为0
        huint992_load_uint32(dst,0);
        return;
    }
    if(huint992_t_is_zero(src2))
    {
        //任意非零数的0次方=1
        huint992_load_uint32(dst,1);
        return;
    }
    if(huint992_t_is_zero(modulus) || huint992_t_is_one(modulus))
    {
        //模数为0或1时，非零数正次方取模结果为0
        huint992_load_uint32(dst,0);
        return;
    }

    size_t words=HUINT992_WORDS_COUNT;
    while(words>1 && modulus->val[words-1]==0)
    {
        words--;
    }
    if(huint992_compare(base,modulus)>=0)
    {
        huint992_mod_reduce(temp,base,modulus,words);
        huint992_copy(base,temp);
    }
    if(huint992_t_is_one(base))
    {
        huint992_load_uint32(dst,1);
        return;
    }

    size_t exp_bits=HUINT992_BITS_COUNT-huint992_clz(src2);
    if((modulus->val[0]&1U)!=0)
    {
        //奇数模数：使用CIOS Montgomery模乘
        uint32_t n0=huint992_mont_n0(modulus->val[0]);
        huint992_mont_enter(base,modulus,words);
        huint992_copy(result,base);
        for(size_t k=exp_bits-1; k>0; k--)
        {
            huint992_mont_mul(temp,result,result,modulus,n0,words);
            huint992_copy(result,temp);
            if(huint992_bit(src2,k-1))
            {
                huint992_mont_mul(temp,result,base,modulus,n0,words);
                huint992_copy(result,temp);
            }
        }
        huint992_load_uint32(base,1);
        huint992_mont_mul(temp,result,base,modulus,n0,words);
        huint992_copy(dst,temp);
        return;
    }

    //偶数模数：逐位模乘回退路径
    huint992_copy(result,base);
    for(size_t k=exp_bits-1; k>0; k--)
    {
        huint992_mod_mul(temp,result,result,modulus,words);
        huint992_copy(result,temp);
        if(huint992_bit(src2,k-1))
        {
            huint992_mod_mul(temp,result,base,modulus,words);
            huint992_copy(result,temp);
        }
    }
    huint992_copy(dst,result);
}

#if defined(_MSC_VER)
#define H_HUINT_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define H_HUINT_NOINLINE __attribute__((noinline))
#else
#define H_HUINT_NOINLINE
#endif
static H_HUINT_NOINLINE void huint992_power_mod_with_local_state(huint992_t *dst,const huint992_t *src1,const huint992_t *src2,const huint992_t *src3)
{
    huint992_t state[4]= {0};
    huint992_power_mod_core(&state[0],&state[1],&state[2],&state[3],dst,src1,src2,src3);
}
#undef H_HUINT_NOINLINE

void huint992_power_mod(huint992_t *state,huint992_t *state1,huint992_t *state2,huint992_t *state3,huint992_t *dst,const huint992_t *src1,const huint992_t *src2,const huint992_t *src3)
{
    if(state == NULL || state1==NULL || state2== NULL || state3 == NULL || dst==NULL || src1==NULL || src2 == NULL || src3==NULL)
    {
        return;
    }

    if(state==state1 || state==state2 || state==state3 ||
       state1==state2 || state1==state3 || state2==state3 ||
       state==src1 || state==src2 || state==src3 ||
       state1==src1 || state1==src2 || state1==src3 ||
       state2==src1 || state2==src2 || state2==src3 ||
       state3==src1 || state3==src2 || state3==src3)
    {
        //状态槽相互别名或与输入别名时使用独立状态存储
        huint992_power_mod_with_local_state(dst,src1,src2,src3);
        return;
    }

    huint992_power_mod_core(state,state1,state2,state3,dst,src1,src2,src3);
}

void huint992_power_mod_with_stack(huint992_t *dst,const huint992_t *src1,const huint992_t *src2,const huint992_t *src3)
{
    huint992_t state[4]= {0};
    huint992_power_mod_core(&state[0],&state[1],&state[2],&state[3],dst,src1,src2,src3);
}

void huint992_power_mod_with_external_state(huint992_state_t * state,huint992_t *dst,const huint992_t *src1,const huint992_t *src2,const huint992_t *src3)
{
    if(state==NULL)
    {
        return;
    }
    huint992_power_mod(&state->state[0],&state->state[1],&state->state[2],&state->state[3],dst,src1,src2,src3);
}

void huint992_gcd(huint992_state_t * state,huint992_t *dst,const huint992_t *src1,const huint992_t *src2)
{
    if(state==NULL || dst==NULL || src1==NULL || src2==NULL)
    {
        return;
    }
    /*
     * 寄存器6,7分别存储除数与被除数
     */
    if(huint992_compare(src1,src2) >=0)
    {
        huint992_copy(&state->state[7],src1);
        huint992_copy(&state->state[6],src2);
    }
    else
    {
        huint992_copy(&state->state[6],src1);
        huint992_copy(&state->state[7],src2);
    }
    /*
     * 寄存器4,5分别存储商与余数
     */
    huint992_load_uint32(&state->state[5],1);//初始时余数不为0
    /*
     * 寄存器3为0寄存器
     */
    huint992_load_uint32(&state->state[3],0);
    if(huint992_compare(&state->state[3],&state->state[6])==0)
    {
        /*
         * 当其中一个数为0时,返回较大的数
         */
        huint992_copy(dst,&state->state[7]);
        return;
    }

    do
    {
        huint992_div(&state->state[5],&state->state[0],&state->state[1],&state->state[4],&state->state[7],&state->state[6]);
        /*
         * 重新设置被除数与除数
         */
        huint992_copy(&state->state[7],&state->state[6]);
        huint992_copy(&state->state[6],&state->state[5]);
    }
    while(huint992_compare(&state->state[3],&state->state[5])!=0);

    /*
     * 返回剩余的数
     */
    huint992_copy(dst,&state->state[7]);

}

size_t huint992_dec_number_count(huint992_state_t * state,const huint992_t *src)
{
    size_t dec_number_count=0;
    if(state==NULL || src==NULL)
    {
        return dec_number_count;
    }

    dec_number_count=0;

    bool is_ok=false;
    while(!is_ok)
    {
        /*
         * 寄存器6存储10，寄存器7存储10的指数
         */
        huint992_load_uint32(&state->state[6],10);
        huint992_load_uint32(&state->state[7],dec_number_count);
        /*
         * 寄存器5存储10的指数的结果
         */
        huint992_power_with_external_state(state,&state->state[5],&state->state[6],&state->state[7]);

        /*
         * 比较大小
         */
        switch(huint992_compare(&state->state[5],src))
        {
        case 1:
        {
            is_ok=true;
        }
        break;
        case 0:
        {
            dec_number_count++;
            is_ok=true;
        }
        break;
        case -1:
        {
            dec_number_count++;
        }
        break;
        case -2:
        {
            is_ok=true;
        }
        break;
        default:
        {

        }
        break;
        }
    }

    return dec_number_count;
}

size_t huint992_dec_number(huint992_state_t * state,const huint992_t *src,size_t index)
{
    size_t dec_number=0;
    if(state==NULL || src==NULL)
    {
        return dec_number;
    }

    /*
     * 寄存器6存储10，寄存器7存储10的指数
     */
    huint992_load_uint32(&state->state[6],10);
    huint992_load_uint32(&state->state[7],index);
    /*
     * 寄存器5存储10的指数的结果
     */
    huint992_power_with_external_state(state,&state->state[5],&state->state[6],&state->state[7]);
    /*
     * 第一次除法
     */
    huint992_copy(&state->state[7],&state->state[5]);
    huint992_div_with_external_state(state,&state->state[4],&state->state[5],src,&state->state[7]);

    huint992_copy(&state->state[4],&state->state[5]);

    /*
     * 寄存器6存储10，寄存器7存储10的指数
     */
    huint992_load_uint32(&state->state[7],1);
    huint992_power_with_external_state(state,&state->state[5],&state->state[6],&state->state[7]);

    /*
     * 第二次除法
     */
    huint992_copy(&state->state[6],&state->state[4]);
    huint992_copy(&state->state[7],&state->state[5]);
    huint992_div_with_external_state(state,&state->state[4],&state->state[5],&state->state[6],&state->state[7]);

    uint32_t result=0;
    huint992_store_uint32(&state->state[4],&result);
    dec_number=result;

    return dec_number;
}
