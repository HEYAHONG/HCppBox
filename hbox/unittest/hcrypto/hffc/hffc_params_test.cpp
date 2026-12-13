/*
 * hbox 单元测试
 * DSA/DH(FFC)参数生成与校验。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "hbox.h"

static bool hffc_test_top_bit_set(const uint8_t *value,size_t value_length)
{
    return (value_length>0) && ((value[0]&0x80)!=0);
}

/*
 * 独立于实现的结构校验(使用huint4128直接做大数运算)。
 */
static bool hffc_test_dsa_structure(const hdsa_key_t *key,size_t p_bits,size_t q_bits)
{
    size_t p_length=p_bits/8;
    size_t q_length=q_bits/8;
    if((key==NULL) || (key->p_length!=p_length) || (key->q_length!=q_length) || (key->g_length!=p_length))
    {
        return false;
    }
    if(!hffc_test_top_bit_set(key->p,key->p_length) || !hffc_test_top_bit_set(key->q,key->q_length))
    {
        return false;
    }
    huint4128_t p;
    huint4128_t q;
    huint4128_t g;
    huint4128_t one;
    huint4128_t nm1;
    huint4128_t rem;
    huint4128_t quot;
    huint4128_t value;
    huint4128_load_be(&p,key->p,key->p_length);
    huint4128_load_be(&q,key->q,key->q_length);
    huint4128_load_be(&g,key->g,key->g_length);
    huint4128_load_uint32(&one,1);
    bool ret=(huint4128_compare(&g,&one)>0)
             && (huint4128_compare(&g,&p)<0)
             && (huint4128_compare(&q,&p)<0);
    if(ret)
    {
        huint4128_sub(&nm1,&p,&one);
        huint4128_div_with_stack(&rem,&quot,&nm1,&q);
        ret=huint4128_t_is_zero(&rem);
    }
    if(ret)
    {
        huint4128_power_mod_with_stack(&value,&g,&q,&p);
        ret=huint4128_t_is_one(&value);
    }
    return ret;
}

static bool hffc_test_dh_structure(const hdh_params_t *params,size_t bits)
{
    size_t p_length=bits/8;
    if((params==NULL) || (params->p_length!=p_length) || (params->g_length!=p_length))
    {
        return false;
    }
    if(!hffc_test_top_bit_set(params->p,params->p_length))
    {
        return false;
    }
    huint4128_t p;
    huint4128_t g;
    huint4128_t one;
    huint4128_t nm1;
    huint4128_t half;
    huint4128_t value;
    huint4128_load_be(&p,params->p,params->p_length);
    huint4128_load_be(&g,params->g,params->g_length);
    huint4128_load_uint32(&one,1);
    bool ret=(huint4128_compare(&g,&one)>0) && (huint4128_compare(&g,&p)<0);
    if(ret)
    {
        huint4128_sub(&nm1,&p,&one);
        huint4128_power_mod_with_stack(&value,&g,&nm1,&p);
        ret=huint4128_t_is_one(&value);
    }
    if(ret)
    {
        huint4128_right_shift(&half,&nm1,1);
        huint4128_power_mod_with_stack(&value,&g,&half,&p);
        ret=huint4128_t_is_one(&value);
    }
    return ret;
}

static bool hffc_test_dsa_sign_verify(hdsa_key_t *key,size_t p_bits,size_t q_bits)
{
    static hdsa_context_t ctx;
    static const uint8_t message[]= {'f','f','c','-','d','s','a'};
    huint4128_t p;
    huint4128_t q;
    huint4128_t g;
    huint4128_t one;
    huint4128_t x;
    huint4128_t y;
    huint4128_load_be(&p,key->p,key->p_length);
    huint4128_load_be(&q,key->q,key->q_length);
    huint4128_load_be(&g,key->g,key->g_length);
    huint4128_load_uint32(&one,1);
    huint4128_sub(&x,&q,&one);
    huint4128_store_be(&x,key->x,key->q_length);
    key->x_length=key->q_length;
    huint4128_power_mod_with_stack(&y,&g,&x,&p);
    huint4128_store_be(&y,key->y,key->p_length);
    key->y_length=key->p_length;
    (void)p_bits;
    (void)q_bits;

    uint8_t signature[HDSA_SIGNATURE_SIZE];
    size_t signature_length=0;
    if(!hdsa_sign_message(&ctx,HDSA_HASH_SHA256,key,message,sizeof(message),signature,&signature_length))
    {
        return false;
    }
    if(!hdsa_verify_message(&ctx,HDSA_HASH_SHA256,key,message,sizeof(message),signature,signature_length))
    {
        return false;
    }
    if(hdsa_verify_message(&ctx,HDSA_HASH_SHA256,key,(const uint8_t *)"ffc-dsb",sizeof(message),signature,signature_length))
    {
        return false;
    }
    return true;
}

static bool hffc_test_dsa_params_invalid(void)
{
    hdsa_key_t key;
    memset(&key,0,sizeof(key));
    if(hdsa_params_is_ok(NULL))
    {
        return false;
    }
    /*
     * 合数p=2047=23*89,q=11,g=2: q|p-1且g^q mod p=1,
     * 只有Miller-Rabin素数判定能拒绝。
     */
    key.p[0]=0x07;
    key.p[1]=0xFF;
    key.p_length=2;
    key.q[0]=0x0B;
    key.q_length=1;
    key.g[0]=0x02;
    key.g_length=1;
    if(hdsa_params_is_ok(&key))
    {
        return false;
    }
    /*
     * p=21,q=3,g=4: g^q mod p=1,但q不整除p-1且p为合数。
     */
    memset(&key,0,sizeof(key));
    key.p[0]=0x15;
    key.p_length=1;
    key.q[0]=0x03;
    key.q_length=1;
    key.g[0]=0x04;
    key.g_length=1;
    if(hdsa_params_is_ok(&key))
    {
        return false;
    }
    return true;
}

static bool hffc_test_dh_params_invalid(void)
{
    hdh_params_t params;
    memset(&params,0,sizeof(params));
    if(hdh_params_is_ok(NULL))
    {
        return false;
    }
    /*
     * 合数p=2047=23*89,g=2: g^(p-1)=1且g^((p-1)/2)=1,
     * 只有Miller-Rabin素数判定能拒绝。
     */
    params.p[0]=0x07;
    params.p[1]=0xFF;
    params.p_length=2;
    params.g[0]=0x02;
    params.g_length=1;
    if(hdh_params_is_ok(&params))
    {
        return false;
    }
    return true;
}

static bool hffc_test_dsa_generate(uint16_t p_bits,uint16_t q_bits,bool with_sign)
{
    hdsa_key_t key;
    memset(&key,0,sizeof(key));
    key.x_length=20;
    key.y_length=128;
    memset(key.x,0x5A,key.x_length);
    memset(key.y,0xA5,key.y_length);
    uint8_t x_sentinel[20];
    uint8_t y_sentinel[128];
    memcpy(x_sentinel,key.x,sizeof(x_sentinel));
    memcpy(y_sentinel,key.y,sizeof(y_sentinel));
    printf("hcrypto ffc: dsa %u/%u generate start!\r\n",(unsigned int)p_bits,(unsigned int)q_bits);
    clock_t start=clock();
    bool generated=hdsa_params_generate(&key,p_bits,q_bits);
    double elapsed=(double)(clock()-start)/CLOCKS_PER_SEC;
    printf("hcrypto ffc: dsa %u/%u generate%s (%.3fs)\r\n",(unsigned int)p_bits,(unsigned int)q_bits,generated?" ok":" failed",elapsed);
    if(!generated)
    {
        return false;
    }
    if(memcmp(key.x,x_sentinel,sizeof(x_sentinel))!=0
            || memcmp(key.y,y_sentinel,sizeof(y_sentinel))!=0
            || key.x_length!=20 || key.y_length!=128)
    {
        printf("hcrypto ffc: dsa generate changed x/y!\r\n");
        return false;
    }
    if(!hffc_test_dsa_structure(&key,p_bits,q_bits))
    {
        printf("hcrypto ffc: dsa structure check failed!\r\n");
        return false;
    }
    start=clock();
    bool valid=hdsa_params_is_ok(&key);
    elapsed=(double)(clock()-start)/CLOCKS_PER_SEC;
    printf("hcrypto ffc: dsa %u/%u params_is_ok%s (%.3fs)\r\n",(unsigned int)p_bits,(unsigned int)q_bits,valid?" ok":" failed",elapsed);
    if(!valid)
    {
        return false;
    }
    if(with_sign)
    {
        start=clock();
        bool sign_ok=hffc_test_dsa_sign_verify(&key,p_bits,q_bits);
        elapsed=(double)(clock()-start)/CLOCKS_PER_SEC;
        printf("hcrypto ffc: dsa %u/%u sign/verify%s (%.3fs)\r\n",(unsigned int)p_bits,(unsigned int)q_bits,sign_ok?" ok":" failed",elapsed);
        if(!sign_ok)
        {
            return false;
        }
    }

    /*
     * 非法参数应被拒绝。
     */
    {
        hdsa_key_t bad;
        memcpy(&bad,&key,sizeof(bad));
        bad.p[bad.p_length-1]^=0x01;
        if(hdsa_params_is_ok(&bad))
        {
            printf("hcrypto ffc: dsa even p should be invalid!\r\n");
            return false;
        }
        memcpy(&bad,&key,sizeof(bad));
        bad.q[bad.q_length-1]^=0x01;
        if(hdsa_params_is_ok(&bad))
        {
            printf("hcrypto ffc: dsa even q should be invalid!\r\n");
            return false;
        }
        memcpy(&bad,&key,sizeof(bad));
        memset(bad.g,0,sizeof(bad.g));
        bad.g_length=1;
        if(hdsa_params_is_ok(&bad))
        {
            printf("hcrypto ffc: dsa g=0 should be invalid!\r\n");
            return false;
        }
        memcpy(&bad,&key,sizeof(bad));
        memcpy(bad.g,bad.p,bad.p_length);
        bad.g_length=bad.p_length;
        if(hdsa_params_is_ok(&bad))
        {
            printf("hcrypto ffc: dsa g=p should be invalid!\r\n");
            return false;
        }
    }
    return true;
}

static bool hffc_test_dh_generate(uint16_t bits,bool with_exchange)
{
    hdh_params_t params;
    memset(&params,0,sizeof(params));
    printf("hcrypto ffc: dh %u generate start!\r\n",(unsigned int)bits);
    clock_t start=clock();
    bool generated=hdh_params_generate(&params,bits);
    double elapsed=(double)(clock()-start)/CLOCKS_PER_SEC;
    printf("hcrypto ffc: dh %u generate%s (%.3fs)\r\n",(unsigned int)bits,generated?" ok":" failed",elapsed);
    if(!generated)
    {
        return false;
    }
    if((hdh_params_bits(&params)!=bits) || !hffc_test_dh_structure(&params,bits))
    {
        printf("hcrypto ffc: dh structure check failed!\r\n");
        return false;
    }
    start=clock();
    bool valid=hdh_params_is_ok(&params);
    elapsed=(double)(clock()-start)/CLOCKS_PER_SEC;
    printf("hcrypto ffc: dh %u params_is_ok%s (%.3fs)\r\n",(unsigned int)bits,valid?" ok":" failed",elapsed);
    if(!valid)
    {
        return false;
    }

    if(with_exchange)
    {
        hdh_key_t alice;
        hdh_key_t bob;
        uint8_t public_key[HDH_MAX_KEY_BYTES];
        uint8_t alice_secret[HDH_MAX_KEY_BYTES];
        uint8_t bob_secret[HDH_MAX_KEY_BYTES];
        size_t public_key_length=sizeof(public_key);
        size_t alice_secret_length=sizeof(alice_secret);
        size_t bob_secret_length=sizeof(bob_secret);
        start=clock();
        bool exchange_ok=hdh_keygen(&params,&alice) && hdh_keygen(&params,&bob);
        if(exchange_ok)
        {
            exchange_ok=hdh_compute_public_key(&params,alice.x,alice.x_length,public_key,&public_key_length)
                        && (public_key_length==alice.y_length)
                        && (memcmp(public_key,alice.y,alice.y_length)==0);
        }
        if(exchange_ok)
        {
            exchange_ok=hdh_shared_secret_ex(&params,&alice,bob.y,bob.y_length,alice_secret,&alice_secret_length,true)
                        && hdh_shared_secret_ex(&params,&bob,alice.y,alice.y_length,bob_secret,&bob_secret_length,true)
                        && (alice_secret_length==params.p_length)
                        && (bob_secret_length==params.p_length)
                        && (memcmp(alice_secret,bob_secret,params.p_length)==0);
        }
        bool nonzero=false;
        for(size_t i=0; exchange_ok && i<params.p_length; i++)
        {
            if(alice_secret[i]!=0)
            {
                nonzero=true;
                break;
            }
        }
        exchange_ok=exchange_ok && nonzero;
        elapsed=(double)(clock()-start)/CLOCKS_PER_SEC;
        printf("hcrypto ffc: dh %u keygen/exchange%s (%.3fs)\r\n",(unsigned int)bits,exchange_ok?" ok":" failed",elapsed);
        if(!exchange_ok)
        {
            return false;
        }
    }

    /*
     * 非法参数应被拒绝。
     */
    {
        hdh_params_t bad;
        memcpy(&bad,&params,sizeof(bad));
        bad.p[bad.p_length-1]^=0x01;
        if(hdh_params_is_ok(&bad))
        {
            printf("hcrypto ffc: dh even p should be invalid!\r\n");
            return false;
        }
        memcpy(&bad,&params,sizeof(bad));
        memset(bad.g,0,sizeof(bad.g));
        bad.g_length=1;
        if(hdh_params_is_ok(&bad))
        {
            printf("hcrypto ffc: dh g=0 should be invalid!\r\n");
            return false;
        }
        memcpy(&bad,&params,sizeof(bad));
        memcpy(bad.g,bad.p,bad.p_length);
        bad.g_length=bad.p_length;
        if(hdh_params_is_ok(&bad))
        {
            printf("hcrypto ffc: dh g=p should be invalid!\r\n");
            return false;
        }
    }
    return true;
}

int hffc_params_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    /*
     * 1024位: DSA(含签名验签)与DH(含双方密钥交换)。
     */
    if(!hffc_test_dsa_generate(1024,160,true))
    {
        ok=false;
    }
    if(!hffc_test_dh_generate(1024,true))
    {
        ok=false;
    }

    /*
     * 2048位: 覆盖更长的p/q与不同位宽分派。
     */
    if(!hffc_test_dsa_generate(2048,256,false))
    {
        ok=false;
    }
    if(!hffc_test_dh_generate(2048,true))
    {
        ok=false;
    }

    /*
     * 非法位数与NULL。
     */
    {
        hdsa_key_t dsa_key;
        hdh_params_t dh_params;
        memset(&dsa_key,0,sizeof(dsa_key));
        memset(&dh_params,0,sizeof(dh_params));
        printf("hcrypto ffc: invalid bits/NULL start!\r\n");
        if(hdsa_params_generate(NULL,1024,160)
                || hdsa_params_generate(&dsa_key,512,160)
                || hdsa_params_generate(&dsa_key,1024,224)
                || hdsa_params_generate(&dsa_key,2048,160)
                || hdsa_params_generate(&dsa_key,3072,224)
                || hdsa_params_generate(&dsa_key,4096,256)
                || hdsa_params_generate(&dsa_key,1024,0))
        {
            printf("hcrypto ffc: invalid dsa bits should fail!\r\n");
            ok=false;
        }
        if(hdh_params_generate(NULL,1024)
                || hdh_params_generate(&dh_params,0)
                || hdh_params_generate(&dh_params,512)
                || hdh_params_generate(&dh_params,1023)
                || hdh_params_generate(&dh_params,1536)
                || hdh_params_generate(&dh_params,8192))
        {
            printf("hcrypto ffc: invalid dh bits should fail!\r\n");
            ok=false;
        }
        if(hffc_test_dsa_params_invalid() && hffc_test_dh_params_invalid())
        {
            printf("hcrypto ffc: invalid composite params ok!\r\n");
        }
        else
        {
            printf("hcrypto ffc: invalid composite params failed!\r\n");
            ok=false;
        }
    }

    if(!ok)
    {
        printf("hcrypto ffc: failed!\r\n");
        return 1;
    }
    printf("hcrypto ffc: all ok!\r\n");
    return 0;
}

int main(int argc,const char *argv[])
{
    return hffc_params_test(argc,argv);
}
