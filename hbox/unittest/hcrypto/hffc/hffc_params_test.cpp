/*
 * hbox 单元测试
 * DSA/DH(FFC)参数生成与校验。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "hbox.h"

/*
 * 慢测试(3072/4096位生成与8192位完整素数校验)默认跳过,
 * 设置环境变量HBOX_UNITTEST_SLOW=1后执行。
 */
static bool hffc_test_slow_mode(void)
{
    const char *value=getenv("HBOX_UNITTEST_SLOW");
    return (value!=NULL) && (value[0]!=0) && (strcmp(value,"0")!=0);
}

/*
 * 8192位完整素数校验需要数十秒以上,仅由HBOX_UNITTEST_VERY_SLOW显式开启。
 */
static bool hffc_test_very_slow_mode(void)
{
    const char *value=getenv("HBOX_UNITTEST_VERY_SLOW");
    return (value!=NULL) && (value[0]!=0) && (strcmp(value,"0")!=0);
}

static bool hffc_test_top_bit_set(const uint8_t *value,size_t value_length)
{
    return (value_length>0) && ((value[0]&0x80)!=0);
}

static bool hffc_test_hex(const char *hex,uint8_t *value,size_t value_length)
{
    if((hex==NULL) || (value==NULL) || (strlen(hex)!=value_length*2))
    {
        return false;
    }
    for(size_t i=0; i<value_length; i++)
    {
        unsigned int byte=0;
        if(sscanf(&hex[i*2],"%02x",&byte)!=1)
        {
            return false;
        }
        value[i]=(uint8_t)byte;
    }
    return true;
}

/*
 * 独立于实现的结构校验(使用huint8224直接做大数运算,可覆盖4096位p)。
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
    huint8224_t p;
    huint8224_t q;
    huint8224_t g;
    huint8224_t one;
    huint8224_t nm1;
    huint8224_t rem;
    huint8224_t quot;
    huint8224_t value;
    huint8224_load_be(&p,key->p,key->p_length);
    huint8224_load_be(&q,key->q,key->q_length);
    huint8224_load_be(&g,key->g,key->g_length);
    huint8224_load_uint32(&one,1);
    bool ret=(huint8224_compare(&g,&one)>0)
             && (huint8224_compare(&g,&p)<0)
             && (huint8224_compare(&q,&p)<0);
    if(ret)
    {
        huint8224_sub(&nm1,&p,&one);
        huint8224_div_with_stack(&rem,&quot,&nm1,&q);
        ret=huint8224_t_is_zero(&rem);
    }
    if(ret)
    {
        huint8224_power_mod_with_stack(&value,&g,&q,&p);
        ret=huint8224_t_is_one(&value);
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
    huint8224_t p;
    huint8224_t g;
    huint8224_t one;
    huint8224_t nm1;
    huint8224_t half;
    huint8224_t value;
    huint8224_load_be(&p,params->p,params->p_length);
    huint8224_load_be(&g,params->g,params->g_length);
    huint8224_load_uint32(&one,1);
    bool ret=(huint8224_compare(&g,&one)>0) && (huint8224_compare(&g,&p)<0);
    if(ret)
    {
        huint8224_sub(&nm1,&p,&one);
        huint8224_power_mod_with_stack(&value,&g,&nm1,&p);
        ret=huint8224_t_is_one(&value);
    }
    if(ret)
    {
        huint8224_right_shift(&half,&nm1,1);
        huint8224_power_mod_with_stack(&value,&g,&half,&p);
        ret=huint8224_t_is_one(&value);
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

/*
 * DSA参数位长规则:q不得小于160位,L/N必须是允许的组合。
 * p=7,q=2,g=6满足旧实现的结构条件(q|p-1且g^q mod p=1),但q过短必须拒绝。
 */
static bool hffc_test_dsa_bits_rules(void)
{
    hdsa_key_t key;

    memset(&key,0,sizeof(key));
    key.p[0]=0x07;
    key.p_length=1;
    key.q[0]=0x02;
    key.q_length=1;
    key.g[0]=0x06;
    key.g_length=1;
    if(hdsa_params_is_ok(&key))
    {
        printf("hcrypto ffc: dsa q=2 should be invalid!\r\n");
        return false;
    }

    memset(&key,0,sizeof(key));
    key.p[0]=0x07;
    key.p_length=1;
    key.q[0]=0x03;
    key.q_length=1;
    key.g[0]=0x02;
    key.g_length=1;
    if(hdsa_params_is_ok(&key))
    {
        printf("hcrypto ffc: dsa short q should be invalid!\r\n");
        return false;
    }

    /*
     * q以20字节保存但实际只有2位,应按实际位长拒绝。
     */
    memset(&key,0,sizeof(key));
    key.p[0]=0x07;
    key.p_length=1;
    key.q[19]=0x02;
    key.q_length=20;
    key.g[0]=0x06;
    key.g_length=1;
    if(hdsa_params_is_ok(&key))
    {
        printf("hcrypto ffc: dsa short q with padding should be invalid!\r\n");
        return false;
    }

    /*
     * 非FIPS 186允许的L/N组合。
     */
    static const uint16_t invalid_combinations[][2]=
    {
        {1024,224},
        {1024,256},
        {2048,160},
        {2048,192},
        {3072,224},
    };
    for(size_t i=0; i<sizeof(invalid_combinations)/sizeof(invalid_combinations[0]); i++)
    {
        memset(&key,0,sizeof(key));
        size_t p_length=invalid_combinations[i][0]/8;
        size_t q_length=invalid_combinations[i][1]/8;
        if(p_length>sizeof(key.p) || q_length>sizeof(key.q))
        {
            continue;
        }
        key.p[0]=0x80;
        key.p[p_length-1]=0x01;
        key.p_length=p_length;
        key.q[0]=0x80;
        key.q[q_length-1]=0x01;
        key.q_length=q_length;
        key.g[0]=0x02;
        key.g_length=1;
        if(hdsa_params_is_ok(&key))
        {
            printf("hcrypto ffc: dsa invalid L/N %u/%u should be invalid!\r\n",
                   (unsigned int)invalid_combinations[i][0],(unsigned int)invalid_combinations[i][1]);
            return false;
        }
    }
    return true;
}

/*
 * DH参数位长规则:提供q时q不得小于160位且必须小于p。
 */
static bool hffc_test_dh_q_rules(void)
{
    hdh_params_t params;

    memset(&params,0,sizeof(params));
    params.p[0]=0x07;
    params.p_length=1;
    params.q[0]=0x02;
    params.q_length=1;
    params.g[0]=0x06;
    params.g_length=1;
    if(hdh_params_is_ok(&params) || hdh_params_is_ok_ex(&params,false))
    {
        printf("hcrypto ffc: dh q=2 should be invalid!\r\n");
        return false;
    }

    memset(&params,0,sizeof(params));
    params.p[0]=0x07;
    params.p_length=1;
    params.q[0]=0x03;
    params.q_length=1;
    params.g[0]=0x02;
    params.g_length=1;
    if(hdh_params_is_ok(&params) || hdh_params_is_ok_ex(&params,false))
    {
        printf("hcrypto ffc: dh short q should be invalid!\r\n");
        return false;
    }

    /*
     * q以20字节保存但实际只有2位,应按实际位长拒绝。
     */
    memset(&params,0,sizeof(params));
    params.p[0]=0x07;
    params.p_length=1;
    params.q[19]=0x02;
    params.q_length=20;
    params.g[0]=0x06;
    params.g_length=1;
    if(hdh_params_is_ok_ex(&params,false))
    {
        printf("hcrypto ffc: dh short q with padding should be invalid!\r\n");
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

/*
 * 8192位DH参数(p=q*k+1,q为256位素数,g为q阶生成元)。
 * 该组参数用于覆盖大p+q时按p长度选择的宽类型分派;
 * 素数性由生成过程保证,这里以check_primality=false检查q路径与结构,
 * 完整素数校验在HBOX_UNITTEST_SLOW模式下执行。
 */
static const char hffc_test_dh_8192_p_hex[]="8AD51CB8EDD5F46B28485D734E2E6F8AF4370F6D412925DB5064D9ABBFDB4AA23AD5CAE49666DDB1D9E8ED43979CD2C87656AD25970AAB93C897D5E831FC403934154C9FBB5751B1C12E004AC60BC8C306F06777CCB8DBC71A069CA08E1F9110E55CE4A3AE51FDBA7DF44FABA9906C7166E7E1056A77DF66B34C9BD2413F25C1C70BC0129615780B01CE8893553197286F459909285C451F78C8CBCAA777587ECD3411AC407ECE2ECC87980DDF866A43CEA88086B6DFE943DC49256FBB5DDA1776681DD28A9147BFF767DF945EF39D780E9629C15D3A263AD992BF2F634DB456027B1FFEF9DFFA719BFEAE94FF15D2F27BEDDB1AD37B466A52DF78AA6BC195E849D615BD0110ABD1215D6BC62A10BD6B60B07E1C0B1BC514E397E8C04BCB3FBD8B46A6DBB7C678DF927E888DA316C8AE43454CA5C419A031B90B5AFA00093322188BB7E5E83FCED09E8402F69C522707E6A1856A8EDABDA39F6CD04FD128AF919E743BC13C50D42DF1976189E08CA758EA7AB827A16F7E31057CBC3056B922642AFE657B0CE8C182FEA9B43B504C45E937DD49212560A40F8B43E6C0771B4A68C5277EE9D052128E54A27B414754F4842D72A4100AF6823419673B2FD869F0362E570F9ABD166B064BB62BD7930D51A37E9055E7D2C85F2017D36C9DF1BD72C83C1FB1C0D16D1EADA4FEB5E51CB14FA90B8CB3E85713C31C2544AEBA6C0B3A1B219AD77D4D9BCACECD875461E9C1274A74A6A46E36E29837B05E806918CF1947C97D5B7941385335F673F86664AAC252FA55326DFE6C7C5D7E475F19B9549A6398BC8D50D53B0681C30CD0BD60B2F77067B8CF5C5A32D7799FC54572DE812FDCFF44FD0B5038E0F177988FB616A7F74FAC8F2A0F053995AD04F7EFB893F4CA52D926A3230AFF6386D7D6BFFCF90A21095C67AE31F9E0C0E784E581EE990290871243AB3597A7E1EBCAFECE6E7C26FE7218C056269B9AFF3A2A6C04259ED1EECFA2F1ABE4E00C601775ED8DEA333DEE45A35D25AFFC0805E37EA0B04FE766E22B6B8C3435148390A17074526964AF15E2CC1F2ACA0FED27DFF496411A367E3EC6BA54259EE7D79BD64E40592041A15FEA55E9B5E0F17DB944BC2BD20486592B7BB47DFFD25C3437B3DF8BA015D0DC65BDE17C10394CAFFB9FD8EAED21FC6A5434A6CB53C98E13B5329FA0E99B95D4C25FD4BECE94740A35F62AFBCACD12FC91DD066C810EF665795B5707EDE209B7CE41CD968E654B3E0941F3969949C264256AD0991A821445CF66F5F978755603875B926E4FFE54C7F4F300FD579D1D1CE509B12FBF9759453F23100A761574C33C8DC8ABC01A29DEDDC6DF5628B73084E761554A4A0952625A0E79E8C2F0D54A0E7989056500681B7895D5D9A46F8C3220388490CFD1E6B11D745483D54DD0637CEFAD7B4A2918BFE3EF931924B70457E1A7";
static const char hffc_test_dh_8192_q_hex[]="E939DC3B92B974F49B21AF0BCFFD00FF389155FDBC01EABAA19ED06DEF6302C1";
static const char hffc_test_dh_8192_g_hex[]="26D31DAB3D212CF90FA1B24B3195F7795B08FD07F01870E2EF163903EB406E865A3E12BDF730008406D26FFB69025A20406762DB82E4E9BFEAB124496E34C4541CB042E1E28F6CFEE0D1B4CE564B0DA2B96FFF319D401485C0F5A9D7782F49ECAAF75206AD98C402D874A83F19E148EBF86E3815773D8A10C5FFEDD75A9EBDD53859E1D65F2765D82F072DB93B3C0101ACD659B18460F9736B1FB31903B11A30BFCCF6C34672EF7FF34DF39A9896503C952935F790B50078F632B01FD3B89CF4FC73E471462D31B97C40C1240B980A3B8C9CAD4DF28B3313FD4CCF8569E50F2A9833E8FB47AAE24E5478452C5AE75E378135C3A354107494390F4D4A7FE341FC9E69CDF3E9D8E87097D9F1DC362CE4CED93C43CC675523EDB4BADD100751C3E5ABB0259B9781DA1E7DB867548B8E25677B293E07247F822E1C42349E2481C4F4A19B44989CFE459CFA308774152A1761EF313C929D7FE169CAF762583DE6C141D23BCB01F220C4830B2D21F4AFE6B59F0B95622954E42399D485DD2E5F80D677423AA309381058419BDCAAED764C0D0DBE116D4DFE5F15388E1037B72BFCB6C5408EE5F30955CA3BB4DABA8F765767891D3D830DA9FE085B784D936AEBEB7506F145A0CA78CF768CABAA933A05ED6F557245365B05305F82D080A70C9EA6EDFD82E226CE381807A724FAC0C1BE87BCB3A025CCBE0D66D6FBC91E2B21F33FEE120E928ECF4C560C8570BBA31DCC14E223DD16FE26AF13720837A5AB320A68E825FFC4458986C99F2B8CC17C19D30BAB80A38CB4226FD8A63A9518EE54F056CE0C48680EA53E384185E8B7EC2063567C3C6ECA162066C340E3EB119D68CFA5845DF14D388EB0734DD463ED729AD2BA2268800BC2DEAD8344899F54D8D209564EE4C592C242BDB83EFFA6A2B4C0972CDC8614B57D5AB83A03E61E4CB6B8A87D53C65E9632F7CF9CAC1DE0312AA3CA5F0DB9E76CA604128B6252D02912F08D6447067C4C9072DE3CBD957A5CA7F1DEC9E8732C53BF6506CA1F4FD5E4B0A65593D9B3192E26392CA94D3C4FE5593ED17EE4D43E057F514F815B1D6185F50384D9E00D2F40F55B688741E4708D505EC034D96359E86443402E82891F0BFDE69F6A092E3F9DAEEFCBD4FB668BF7C2AD144A157B3930194AE7E2AE743905CB6A29FCB08375B7F24F8D0D6CD7515B1F6F1ACBCB8F831A8B277EF266B28F51F997B067CE4EFB2E247716603EE52645471A4D9BE226E11068FE94C402DDF3560A998871578CDECE70D7CF7E6FE04C4C41D112DAF358142D4EF1909F775845ED65955C70747BB4786AE6D02AD2B9DD82096E1E5471E4E9C47CA965DEA6DAC2E6FA98FB499038040BE98875E546095BABED2BE339B18013C0043DA761F692C9F3AE639B593E14AC4E1E645A761A9FE368692E7CDFB58784DC9A1B4132712F2EC005B408A707F7";

static bool hffc_test_dh_8192_q_path(bool check_primality)
{
    hdh_params_t params;
    memset(&params,0,sizeof(params));
    if(!hffc_test_hex(hffc_test_dh_8192_p_hex,params.p,1024)
            || !hffc_test_hex(hffc_test_dh_8192_q_hex,params.q,32)
            || !hffc_test_hex(hffc_test_dh_8192_g_hex,params.g,1024))
    {
        printf("hcrypto ffc: dh 8192 hex parse failed!\r\n");
        return false;
    }
    params.p_length=1024;
    params.q_length=32;
    params.g_length=1024;
    if(hdh_params_bits(&params)!=8192)
    {
        printf("hcrypto ffc: dh 8192 bits check failed!\r\n");
        return false;
    }
    bool valid=check_primality?hdh_params_is_ok(&params):hdh_params_is_ok_ex(&params,false);
    if(!valid)
    {
        printf("hcrypto ffc: dh 8192 q path should be valid!\r\n");
        return false;
    }
    return true;
}

/*
 * 随机数源失败注入:参数生成与参数校验必须返回失败而不是死循环或误判。
 */
#if defined(HDEFAULTS_OS_LINUX_SYSCALL32_getrandom) || defined(HDEFAULTS_OS_LINUX_SYSCALL64_getrandom) || defined(HDEFAULTS_OS_FREEBSD_SYSCALL_getrandom)
#define HFFC_TEST_RNG_INJECTION_SUPPORTED 1
#if defined(HDEFAULTS_OS_LINUX_SYSCALL32_getrandom)
#define HFFC_TEST_GETRANDOM_NUMBER HDEFAULTS_OS_LINUX_SYSCALL32_getrandom
#elif defined(HDEFAULTS_OS_LINUX_SYSCALL64_getrandom)
#define HFFC_TEST_GETRANDOM_NUMBER HDEFAULTS_OS_LINUX_SYSCALL64_getrandom
#else
#define HFFC_TEST_GETRANDOM_NUMBER HDEFAULTS_OS_FREEBSD_SYSCALL_getrandom
#endif
#else
#define HFFC_TEST_RNG_INJECTION_SUPPORTED 0
#endif

#if HFFC_TEST_RNG_INJECTION_SUPPORTED
static const hdefaults_api_table_t *hffc_test_saved_api_table=NULL;

typedef enum
{
    HFFC_TEST_RNG_MODE_FAIL=0,      /**< 随机数源失败 */
    HFFC_TEST_RNG_MODE_LIAR=1       /**< 前4次返回强伪素数 liar底数,之后返回可判定底数 */
}   hffc_test_rng_mode_t;

static hffc_test_rng_mode_t hffc_test_rng_mode=HFFC_TEST_RNG_MODE_FAIL;
static size_t hffc_test_rng_liar_calls=0;

static intptr_t hffc_test_rng_failure_usercall(uintptr_t number,...)
{
    va_list va;
    va_start(va,number);
    intptr_t ret_value=0;
    if(number==HFFC_TEST_GETRANDOM_NUMBER)
    {
        intptr_t *ret=(intptr_t *)va_arg(va,intptr_t *);
        void *buffer=va_arg(va,void *);
        size_t length=va_arg(va,size_t);
        (void)va_arg(va,unsigned int);
        if(hffc_test_rng_mode==HFFC_TEST_RNG_MODE_LIAR)
        {
            if((buffer!=NULL) && (length>0))
            {
                memset(buffer,0,length);
                /*
                 * hffc_is_prime使用的随机底数为(random mod (n-3))+2。
                 * 前4次使用2(该合数的强liar),之后使用14(非liar)。
                 */
                if(hffc_test_rng_liar_calls>=4)
                {
                    ((uint8_t *)buffer)[length-1]=0x0C;
                }
                hffc_test_rng_liar_calls++;
                if(ret!=NULL)
                {
                    *ret=(intptr_t)length;
                }
            }
        }
        else if(ret!=NULL)
        {
            *ret=-1;
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_TICK)
    {
        hdefaults_tick_t *ret=(hdefaults_tick_t *)va_arg(va,hdefaults_tick_t *);
        if(ret!=NULL)
        {
            *ret=hffc_test_saved_api_table->tick_get();
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_MALLOC)
    {
        void **ret=(void **)va_arg(va,void **);
        size_t nBytes=va_arg(va,size_t);
        void *usr=va_arg(va,void *);
        if(ret!=NULL)
        {
            *ret=hffc_test_saved_api_table->mem_alloc(nBytes,usr);
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_FREE)
    {
        int *ret=(int *)va_arg(va,int *);
        void *ptr=va_arg(va,void *);
        void *usr=va_arg(va,void *);
        hffc_test_saved_api_table->mem_free(ptr,usr);
        if(ret!=NULL)
        {
            *ret=0;
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_GLOCK)
    {
        int *ret=(int *)va_arg(va,int *);
        void *usr=va_arg(va,void *);
        hffc_test_saved_api_table->mutex_lock(usr);
        if(ret!=NULL)
        {
            *ret=0;
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_GUNLOCK)
    {
        int *ret=(int *)va_arg(va,int *);
        void *usr=va_arg(va,void *);
        hffc_test_saved_api_table->mutex_unlock(usr);
        if(ret!=NULL)
        {
            *ret=0;
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_SYMBOL_FIND)
    {
        void **ret=(void **)va_arg(va,void **);
        const char *symbol_name=va_arg(va,const char *);
        if(ret!=NULL)
        {
            *ret=hffc_test_saved_api_table->symbol_find(symbol_name);
        }
    }
    va_end(va);
    return ret_value;
}

static void hffc_test_rng_failure_install(void)
{
    static hdefaults_api_table_t table;
    hffc_test_saved_api_table=hdefaults_get_api_table();
    table=*hffc_test_saved_api_table;
    table.usercall=hffc_test_rng_failure_usercall;
    hffc_test_rng_mode=HFFC_TEST_RNG_MODE_FAIL;
    hdefaults_set_api_table(&table);
}

static void hffc_test_rng_failure_restore(void)
{
    if(hffc_test_saved_api_table!=NULL)
    {
        hdefaults_set_api_table(hffc_test_saved_api_table);
        hffc_test_saved_api_table=NULL;
    }
}

static void hffc_test_rng_liar_install(void)
{
    static hdefaults_api_table_t table;
    hffc_test_saved_api_table=hdefaults_get_api_table();
    table=*hffc_test_saved_api_table;
    table.usercall=hffc_test_rng_failure_usercall;
    hffc_test_rng_mode=HFFC_TEST_RNG_MODE_LIAR;
    hffc_test_rng_liar_calls=0;
    hdefaults_set_api_table(&table);
}
#endif

/*
 * 校验轮数检测:318665857834031151167461是前12个素数底数的强伪素数,
 * 并且4^(p-1)与4^((p-1)/2)均模p为1。注入前4个随机轮为liar底数2、
 * 其余随机轮为非liar底数14后,16轮校验会误判为素数,64轮校验必须拒绝。
 */
static bool hffc_test_validation_rounds(void)
{
#if HFFC_TEST_RNG_INJECTION_SUPPORTED
    static const uint8_t composite[]=
    {
        0x43,0x7a,0xe9,0x28,0x17,0xf9,0xfc,0x85,0xb7,0xe5
    };
    hdh_params_t params;
    memset(&params,0,sizeof(params));
    memcpy(params.p,composite,sizeof(composite));
    params.p_length=sizeof(composite);
    params.g[0]=0x04;
    params.g_length=1;

    hffc_test_rng_liar_install();
    bool valid=hdh_params_is_ok(&params);
    hffc_test_rng_failure_restore();
    if(valid)
    {
        printf("hcrypto ffc: strong pseudoprime accepted, validation rounds too low!\r\n");
        return false;
    }
    return true;
#else
    printf("hcrypto ffc: validation rounds injection not supported, skip!\r\n");
    return true;
#endif
}

static bool hffc_test_rng_failure(void)
{
#if HFFC_TEST_RNG_INJECTION_SUPPORTED
    hdsa_key_t dsa_key;
    hdh_params_t dh_params;
    memset(&dsa_key,0,sizeof(dsa_key));
    memset(&dh_params,0,sizeof(dh_params));

    hffc_test_rng_failure_install();
    bool dsa_generate=hdsa_params_generate(&dsa_key,1024,160);
    bool dh_generate=hdh_params_generate(&dh_params,1024);

    /*
     * 使用已知FFDHE2048素数与非2生成元,强制走素数判定路径;
     * 随机底数获取失败时按错误返回(参数无效),不能误判为有效。
     */
    hdh_params_t group;
    bool group_ok=hdh_get_group_params(HDH_GROUP_FFDHE2048,&group);
    bool group_valid=false;
    if(group_ok)
    {
        group.g[0]=0x03;
        group.g_length=1;
        group_valid=hdh_params_is_ok(&group);
    }
    hffc_test_rng_failure_restore();

    if(!group_ok)
    {
        return false;
    }
    if(dsa_generate || dh_generate || group_valid)
    {
        printf("hcrypto ffc: rng failure should fail generation/validation!\r\n");
        return false;
    }
    return true;
#else
    printf("hcrypto ffc: rng failure injection not supported, skip!\r\n");
    return true;
#endif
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
                || hdh_params_generate(&dh_params,1536))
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

    /*
     * 位长规则:q最小位长与L/N组合。
     */
    {
        printf("hcrypto ffc: parameter bit-length rules start!\r\n");
        if(hffc_test_dsa_bits_rules() && hffc_test_dh_q_rules())
        {
            printf("hcrypto ffc: parameter bit-length rules ok!\r\n");
        }
        else
        {
            printf("hcrypto ffc: parameter bit-length rules failed!\r\n");
            ok=false;
        }
    }

    /*
     * 8192位DH参数:覆盖大p+q的宽类型分派与q路径。
     */
    {
        printf("hcrypto ffc: dh 8192 q path start!\r\n");
        clock_t start=clock();
        bool valid=hffc_test_dh_8192_q_path(false);
        double elapsed=(double)(clock()-start)/CLOCKS_PER_SEC;
        printf("hcrypto ffc: dh 8192 q path%s (%.3fs)\r\n",valid?" ok":" failed",elapsed);
        if(!valid)
        {
            ok=false;
        }
    }

    /*
     * 随机数失败注入与校验轮数。
     */
    {
        printf("hcrypto ffc: rng failure start!\r\n");
        if(hffc_test_rng_failure())
        {
            printf("hcrypto ffc: rng failure ok!\r\n");
        }
        else
        {
            printf("hcrypto ffc: rng failure failed!\r\n");
            ok=false;
        }
        printf("hcrypto ffc: validation rounds start!\r\n");
        clock_t start=clock();
        bool valid=hffc_test_validation_rounds();
        double elapsed=(double)(clock()-start)/CLOCKS_PER_SEC;
        printf("hcrypto ffc: validation rounds%s (%.3fs)\r\n",valid?" ok":" failed",elapsed);
        if(!valid)
        {
            ok=false;
        }
    }

    /*
     * 慢测试:3072/4096位生成与8192位完整素数校验。
     */
    if(hffc_test_slow_mode())
    {
        printf("hcrypto ffc: slow tests start!\r\n");
        if(!hffc_test_dsa_generate(3072,256,false))
        {
            ok=false;
        }
        if(!hffc_test_dh_generate(3072,false))
        {
            ok=false;
        }
        if(!hffc_test_dh_generate(4096,false))
        {
            ok=false;
        }
    }

    /*
     * 8192位完整素数校验(极慢)。
     */
    if(hffc_test_very_slow_mode())
    {
        printf("hcrypto ffc: dh 8192 full params_is_ok start!\r\n");
        clock_t start=clock();
        bool valid=hffc_test_dh_8192_q_path(true);
        double elapsed=(double)(clock()-start)/CLOCKS_PER_SEC;
        printf("hcrypto ffc: dh 8192 params_is_ok%s (%.3fs)\r\n",valid?" ok":" failed",elapsed);
        if(!valid)
        {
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
