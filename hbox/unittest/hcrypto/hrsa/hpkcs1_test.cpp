/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

/*
 * 使用非0字节填充PS:0x00是分隔符,PS内不能包含0x00。
 * 不同pattern覆盖低位、高位以及混合分布的字节值。
 */
static void hpkcs1_test_fill_ps(uint8_t *block,size_t separator,unsigned int pattern)
{
    for(size_t i=2; i<separator; i++)
    {
        uint8_t value=0;
        switch(pattern%3)
        {
        case 0:
        {
            value=(uint8_t)(1u+(unsigned int)((i-2)%255u));
        }
        break;
        case 1:
        {
            value=(uint8_t)(255u-(unsigned int)((i-2)%255u));
        }
        break;
        default:
        {
            value=(uint8_t)(1u+(unsigned int)(((i-2)*37u)%255u));
        }
        break;
        }
        block[i]=value;
    }
}

static bool hpkcs1_test_build(uint8_t *block,size_t block_length,size_t separator,size_t data_length,unsigned int pattern)
{
    if(separator<2 || separator+1+data_length>block_length)
    {
        return false;
    }
    memset(block,0xA5,block_length);
    block[0]=0;
    block[1]=HPKCS1_BT_TYPE_2;
    hpkcs1_test_fill_ps(block,separator,pattern);
    block[separator]=0;
    for(size_t i=0; i<data_length; i++)
    {
        block[separator+1+i]=(uint8_t)(0x30u+i);
    }
    return true;
}

static bool hpkcs1_test_expect_valid_ex(const uint8_t *block,size_t block_length,uint8_t bt,bool require_min_ps,size_t separator,size_t data_length)
{
    uint8_t sentinel=0x5A;
    const uint8_t *data=&sentinel;
    size_t length=0xDEADBEEFu;
    bool ok=hpkcs1_check_padding_ex(block,block_length,&data,&length,bt,require_min_ps);
    ok=ok && (data==&block[separator+1]) && (length==data_length);
    /*
     * 输出参数为NULL时也必须返回成功。
     */
    ok=ok && hpkcs1_check_padding_ex(block,block_length,NULL,NULL,bt,require_min_ps);
    return ok;
}

static bool hpkcs1_test_expect_valid_any(const uint8_t *block,size_t block_length,size_t separator,size_t data_length)
{
    uint8_t sentinel=0x5A;
    const uint8_t *data=&sentinel;
    size_t length=0xDEADBEEFu;
    bool ok=hpkcs1_check_padding(block,block_length,&data,&length);
    ok=ok && (data==&block[separator+1]) && (length==data_length);
    ok=ok && hpkcs1_check_padding(block,block_length,NULL,NULL);
    return ok;
}

static bool hpkcs1_test_expect_invalid_ex(const uint8_t *block,size_t block_length,uint8_t bt,bool require_min_ps)
{
    uint8_t sentinel=0x5A;
    const uint8_t *data=&sentinel;
    size_t length=0xDEADBEEFu;
    bool ok=!hpkcs1_check_padding_ex(block,block_length,&data,&length,bt,require_min_ps);
    /*
     * 非法时不得写入部分结果。
     */
    ok=ok && (data==&sentinel) && (length==0xDEADBEEFu);
    ok=ok && !hpkcs1_check_padding_ex(block,block_length,NULL,NULL,bt,require_min_ps);
    return ok;
}

static bool hpkcs1_test_expect_invalid_any(const uint8_t *block,size_t block_length)
{
    uint8_t sentinel=0x5A;
    const uint8_t *data=&sentinel;
    size_t length=0xDEADBEEFu;
    bool ok=!hpkcs1_check_padding(block,block_length,&data,&length);
    ok=ok && (data==&sentinel) && (length==0xDEADBEEFu);
    ok=ok && !hpkcs1_check_padding(block,block_length,NULL,NULL);
    return ok;
}

/*
 * BT=2合法填充矩阵:512/256字节块。
 * 覆盖PS长度8/16/100(此时数据长度取块内最大值),
 * 以及数据长度1/48(此时分隔符前移、PS相应变长)。
 * 检查器返回的数据长度恒为分隔符后的全部剩余字节。
 */
static bool hpkcs1_test_type2_valid_matrix(void)
{
    static const size_t block_lengths[]= {256,512};
    static const size_t ps_lengths[]= {8,16,100};
    static const size_t data_lengths[]= {1,48};
    uint8_t block[512];
    bool ok=true;
    for(size_t b=0; b<sizeof(block_lengths)/sizeof(block_lengths[0]); b++)
    {
        size_t block_length=block_lengths[b];

        for(size_t p=0; p<sizeof(ps_lengths)/sizeof(ps_lengths[0]); p++)
        {
            size_t separator=2+ps_lengths[p];
            size_t data_length=block_length-separator-1;
            for(unsigned int pattern=0; pattern<3; pattern++)
            {
                if(!hpkcs1_test_build(block,block_length,separator,data_length,pattern))
                {
                    ok=false;
                    continue;
                }
                ok=hpkcs1_test_expect_valid_ex(block,block_length,HPKCS1_BT_TYPE_2,true,separator,data_length) && ok;
                ok=hpkcs1_test_expect_valid_any(block,block_length,separator,data_length) && ok;
            }
        }

        for(size_t d=0; d<sizeof(data_lengths)/sizeof(data_lengths[0]); d++)
        {
            size_t data_length=data_lengths[d];
            size_t separator=block_length-data_length-1;
            for(unsigned int pattern=0; pattern<3; pattern++)
            {
                if(!hpkcs1_test_build(block,block_length,separator,data_length,pattern))
                {
                    ok=false;
                    continue;
                }
                ok=hpkcs1_test_expect_valid_ex(block,block_length,HPKCS1_BT_TYPE_2,true,separator,data_length) && ok;
                ok=hpkcs1_test_expect_valid_any(block,block_length,separator,data_length) && ok;
            }
        }
    }
    return ok;
}

/*
 * 分隔符位于最早/最晚合法位置。
 * require_min_ps=true时最早位置为10(PS长度8);
 * require_min_ps=false时最早位置为2(允许空PS)。
 */
static bool hpkcs1_test_type2_separator_bounds(void)
{
    static const size_t block_lengths[]= {256,512};
    uint8_t block[512];
    bool ok=true;
    for(size_t b=0; b<sizeof(block_lengths)/sizeof(block_lengths[0]); b++)
    {
        size_t block_length=block_lengths[b];

        /*
         * 最早合法位置(要求PS下限)。
         */
        if(hpkcs1_test_build(block,block_length,10,block_length-11,0))
        {
            ok=hpkcs1_test_expect_valid_ex(block,block_length,HPKCS1_BT_TYPE_2,true,10,block_length-11) && ok;
            ok=hpkcs1_test_expect_valid_any(block,block_length,10,block_length-11) && ok;
        }
        else
        {
            ok=false;
        }

        /*
         * 不要求PS下限时,分隔符可位于索引2(空PS)。
         */
        if(hpkcs1_test_build(block,block_length,2,block_length-3,1))
        {
            ok=hpkcs1_test_expect_valid_ex(block,block_length,HPKCS1_BT_TYPE_2,false,2,block_length-3) && ok;
            ok=hpkcs1_test_expect_valid_any(block,block_length,2,block_length-3) && ok;
        }
        else
        {
            ok=false;
        }

        /*
         * 最晚合法位置:分隔符位于倒数第二个字节,数据长度为1。
         */
        size_t separator=block_length-2;
        if(hpkcs1_test_build(block,block_length,separator,1,2))
        {
            ok=hpkcs1_test_expect_valid_ex(block,block_length,HPKCS1_BT_TYPE_2,true,separator,1) && ok;
            ok=hpkcs1_test_expect_valid_any(block,block_length,separator,1) && ok;
        }
        else
        {
            ok=false;
        }
    }
    return ok;
}

/*
 * PS覆盖0x01..0xFF全部非0字节值。
 */
static bool hpkcs1_test_type2_ps_byte_values(void)
{
    uint8_t block[512];
    size_t block_length=sizeof(block);
    size_t separator=2+255;
    size_t data_length=block_length-separator-1;
    bool ok=hpkcs1_test_build(block,block_length,separator,data_length,0);
    if(!ok)
    {
        return false;
    }
    for(size_t i=0; i<255; i++)
    {
        block[2+i]=(uint8_t)(i+1);
    }
    ok=hpkcs1_test_expect_valid_ex(block,block_length,HPKCS1_BT_TYPE_2,true,separator,data_length);
    ok=hpkcs1_test_expect_valid_any(block,block_length,separator,data_length) && ok;
    return ok;
}

/*
 * 非法填充:无分隔符、分隔符在末字节、PS<8、首字节非0、BT不匹配。
 * 同时验证非法时不修改输出参数。
 */
static bool hpkcs1_test_type2_invalid(void)
{
    static const size_t block_lengths[]= {256,512};
    uint8_t block[512];
    bool ok=true;
    for(size_t b=0; b<sizeof(block_lengths)/sizeof(block_lengths[0]); b++)
    {
        size_t block_length=block_lengths[b];
        size_t separator=10;

        /*
         * 无分隔符:PS与数据区域全部为非0字节。
         */
        if(hpkcs1_test_build(block,block_length,separator,block_length-separator-1,0))
        {
            for(size_t i=2; i<block_length; i++)
            {
                block[i]=(uint8_t)(1u+(unsigned int)(i%255u));
            }
            ok=hpkcs1_test_expect_invalid_ex(block,block_length,HPKCS1_BT_TYPE_2,true) && ok;
            ok=hpkcs1_test_expect_invalid_ex(block,block_length,HPKCS1_BT_TYPE_2,false) && ok;
            ok=hpkcs1_test_expect_invalid_any(block,block_length) && ok;
        }
        else
        {
            ok=false;
        }

        /*
         * 分隔符位于最后一个字节(数据为空)。
         */
        if(hpkcs1_test_build(block,block_length,separator,block_length-separator-1,0))
        {
            for(size_t i=2; i<block_length-1; i++)
            {
                block[i]=(uint8_t)(1u+(unsigned int)(i%255u));
            }
            block[block_length-1]=0;
            ok=hpkcs1_test_expect_invalid_ex(block,block_length,HPKCS1_BT_TYPE_2,true) && ok;
            ok=hpkcs1_test_expect_invalid_ex(block,block_length,HPKCS1_BT_TYPE_2,false) && ok;
            ok=hpkcs1_test_expect_invalid_any(block,block_length) && ok;
        }
        else
        {
            ok=false;
        }

        /*
         * PS长度7:要求下限时非法,不要求下限时合法。
         */
        if(hpkcs1_test_build(block,block_length,9,block_length-10,0))
        {
            ok=hpkcs1_test_expect_invalid_ex(block,block_length,HPKCS1_BT_TYPE_2,true) && ok;
            ok=hpkcs1_test_expect_valid_ex(block,block_length,HPKCS1_BT_TYPE_2,false,9,block_length-10) && ok;
            ok=hpkcs1_test_expect_valid_any(block,block_length,9,block_length-10) && ok;
        }
        else
        {
            ok=false;
        }

        /*
         * 首字节非0。
         */
        if(hpkcs1_test_build(block,block_length,separator,block_length-separator-1,0))
        {
            block[0]=1;
            ok=hpkcs1_test_expect_invalid_ex(block,block_length,HPKCS1_BT_TYPE_2,true) && ok;
            ok=hpkcs1_test_expect_invalid_any(block,block_length) && ok;
        }
        else
        {
            ok=false;
        }

        /*
         * BT不匹配:指定expected_bt=BT2时,实际BT为0/1/3/0xFF均不能接受。
         * 此时分派不得读取data_block[1],由常量时间检查内部判定并保持输出不变。
         */
        if(hpkcs1_test_build(block,block_length,separator,block_length-separator-1,0))
        {
            static const uint8_t mismatched_bts[]= {HPKCS1_BT_TYPE_0,HPKCS1_BT_TYPE_1,0x03,0xFF};
            for(size_t i=0; i<sizeof(mismatched_bts)/sizeof(mismatched_bts[0]); i++)
            {
                block[1]=mismatched_bts[i];
                ok=hpkcs1_test_expect_invalid_ex(block,block_length,HPKCS1_BT_TYPE_2,true) && ok;
                ok=hpkcs1_test_expect_invalid_ex(block,block_length,HPKCS1_BT_TYPE_2,false) && ok;
            }

            /*
             * 非法BT值在任何模式下都不能通过。
             */
            block[1]=0x03;
            ok=hpkcs1_test_expect_invalid_any(block,block_length) && ok;

            /*
             * 合法BT=2仍然通过,确认上述失败不是分派改坏所致。
             */
            block[1]=HPKCS1_BT_TYPE_2;
            ok=hpkcs1_test_expect_valid_ex(block,block_length,HPKCS1_BT_TYPE_2,true,separator,block_length-separator-1) && ok;
        }
        else
        {
            ok=false;
        }
    }
    return ok;
}

/*
 * BT=0/BT=1用于签名/验签,保持原有行为。
 */
static bool hpkcs1_test_public_bt_unchanged(void)
{
    uint8_t block[128];
    bool ok=true;

    memset(block,0,sizeof(block));
    block[0]=0;
    block[1]=HPKCS1_BT_TYPE_0;
    for(size_t i=11; i<sizeof(block); i++)
    {
        block[i]=(uint8_t)(i+1);
    }
    ok=hpkcs1_test_expect_valid_any(block,sizeof(block),10,sizeof(block)-11) && ok;
    ok=hpkcs1_test_expect_valid_ex(block,sizeof(block),HPKCS1_BT_TYPE_0,false,10,sizeof(block)-11) && ok;

    memset(block,0,sizeof(block));
    block[0]=0;
    block[1]=HPKCS1_BT_TYPE_1;
    memset(&block[2],0xFF,77);
    block[79]=0;
    for(size_t i=0; i<48; i++)
    {
        block[80+i]=(uint8_t)(0x40+i);
    }
    ok=hpkcs1_test_expect_valid_any(block,sizeof(block),79,48) && ok;
    ok=hpkcs1_test_expect_valid_ex(block,sizeof(block),HPKCS1_BT_TYPE_1,true,79,48) && ok;

    return ok;
}

int hpkcs1_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    bool matrix_ok=hpkcs1_test_type2_valid_matrix();
    printf("hcrypto pkcs1: type2 valid matrix %s\r\n",matrix_ok?"ok":"failed");
    ok=matrix_ok && ok;

    bool bounds_ok=hpkcs1_test_type2_separator_bounds();
    printf("hcrypto pkcs1: type2 separator bounds %s\r\n",bounds_ok?"ok":"failed");
    ok=bounds_ok && ok;

    bool bytes_ok=hpkcs1_test_type2_ps_byte_values();
    printf("hcrypto pkcs1: type2 ps byte values %s\r\n",bytes_ok?"ok":"failed");
    ok=bytes_ok && ok;

    bool invalid_ok=hpkcs1_test_type2_invalid();
    printf("hcrypto pkcs1: type2 invalid padding %s\r\n",invalid_ok?"ok":"failed");
    ok=invalid_ok && ok;

    bool public_ok=hpkcs1_test_public_bt_unchanged();
    printf("hcrypto pkcs1: public bt behavior %s\r\n",public_ok?"ok":"failed");
    ok=public_ok && ok;

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpkcs1_test(argc,argv);
}
