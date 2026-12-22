/*
 * hbox 单元测试
 * XMSS (RFC 8391) 已知答案、状态性、负样本与边界测试。
 * 向量来源: RFC 8391 参考实现 xmss-reference (CC0) test/vectors.c 与
 * 固定种子确定性签名输出(seed=0..3n-1, idx=2^(h-1), message={37}),
 * 摘要为对pk(不含OID)与签名做SHAKE128取前10字节。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"
#include "hxmss_test_vectors.h"

static bool hxmss_test_hex_parse(const char *hex,uint8_t *out,size_t out_size)
{
    size_t length=strlen(hex);
    if((length%2)!=0 || (length/2)!=out_size)
    {
        return false;
    }
    for(size_t i=0; i<out_size; i++)
    {
        unsigned int value=0;
        if(sscanf(&hex[i*2],"%02x",&value)!=1)
        {
            return false;
        }
        out[i]=(uint8_t)value;
    }
    return true;
}

static bool hxmss_test_digest_matches(const uint8_t *data,size_t length,const char *expected_hex)
{
    uint8_t digest[16];
    uint8_t expected[10];
    if(hsha3_shake128(data,length,digest,10)!=0)
    {
        return false;
    }
    return hxmss_test_hex_parse(expected_hex,expected,sizeof(expected)) && (memcmp(digest,expected,sizeof(expected))==0);
}

static uint32_t hxmss_test_load_be32(const uint8_t *input)
{
    return ((uint32_t)input[0]<<24)|((uint32_t)input[1]<<16)|((uint32_t)input[2]<<8)|input[3];
}

static void hxmss_test_store_be32(uint8_t *output,uint32_t value)
{
    output[0]=(uint8_t)(value>>24);
    output[1]=(uint8_t)(value>>16);
    output[2]=(uint8_t)(value>>8);
    output[3]=(uint8_t)value;
}

int hxmss_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    static const struct
    {
        uint32_t oid;
        const char *pk_digest;
        const char *sig_digest;
    } vectors[]=
    {
        {HXMSS_OID_SHA2_10_256, "7de72d192121f414d4bb", "8b6cb278d50a3694ca38"}
    };
    bool ok=true;

    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        uint32_t oid=vectors[i].oid;
        size_t pk_len=hxmss_public_key_size(oid);
        size_t sk_len=hxmss_private_key_size(oid);
        size_t sig_len=hxmss_signature_size(oid);
        uint8_t pk[HXMSS_MAX_PUBLIC_KEY_BYTES];
        uint8_t sk[HXMSS_MAX_PRIVATE_KEY_BYTES];
        uint8_t sig[HXMSS_MAX_SIGNATURE_BYTES];
        uint8_t seed[3*HXMSS_MAX_N];
        size_t n=(pk_len-4)/2;
        for(size_t j=0; j<3*n; j++)
        {
            seed[j]=(uint8_t)j;
        }
        bool vector_ok=(pk_len==4+2*n) && (sk_len==8+4*n) && (sig_len>0);
        vector_ok=vector_ok && hxmss_keypair_derand(oid,pk,pk_len,sk,sk_len,seed);
        vector_ok=vector_ok && hxmss_test_digest_matches(pk+4,pk_len-4,vectors[i].pk_digest);
        if(vector_ok)
        {
            uint32_t mid=1u<<9;
            hxmss_test_store_be32(sk+4,mid);
            const uint8_t message[1]= {37};
            vector_ok=vector_ok && hxmss_sign(sig,sig_len,message,1,sk,sk_len);
            vector_ok=vector_ok && hxmss_test_digest_matches(sig,sig_len,vectors[i].sig_digest);
            vector_ok=vector_ok && hxmss_verify(sig,sig_len,message,1,pk,pk_len);
            vector_ok=vector_ok && (hxmss_test_load_be32(sk+4)==mid+1);
            if(vector_ok)
            {
                vector_ok=vector_ok && hxmss_verify(sig,sig_len,message,1,pk,pk_len);
                sig[sig_len-1]^=1;
                vector_ok=vector_ok && (!hxmss_verify(sig,sig_len,message,1,pk,pk_len));
                sig[sig_len-1]^=1;
                uint8_t tampered_message[1]= {38};
                vector_ok=vector_ok && (!hxmss_verify(sig,sig_len,tampered_message,1,pk,pk_len));
                pk[4]^=1;
                vector_ok=vector_ok && (!hxmss_verify(sig,sig_len,message,1,pk,pk_len));
                pk[4]^=1;
                /* 叶序号耗尽后拒绝签名 */
                hxmss_test_store_be32(sk+4,1024);
                vector_ok=vector_ok && (!hxmss_sign(sig,sig_len,message,1,sk,sk_len));
                vector_ok=vector_ok && (hxmss_test_load_be32(sk+4)==1024);
            }
        }
        printf("hcrypto xmss oid %u: %s\r\n",(unsigned)oid,vector_ok?"ok":"failed");
        ok=ok && vector_ok;
        if(!vector_ok)
        {
            return 1;
        }
    }

    {
        /* OID7 (SHAKE_10_256) 固定公钥/签名验证向量 */
        static const char expected_pk_digest[]="764614ee2ce5e4bf0114";
        uint32_t oid=HXMSS_OID_SHAKE_10_256;
        size_t pk_len=hxmss_public_key_size(oid);
        size_t sig_len=hxmss_signature_size(oid);
        uint8_t pk[HXMSS_MAX_PUBLIC_KEY_BYTES];
        uint8_t sig[HXMSS_MAX_SIGNATURE_BYTES];
        bool vector_ok=(pk_len==68) && (sig_len==2500);
        vector_ok=vector_ok && hxmss_test_hex_parse(hxmss_test_oid7_pk_hex,pk+4,pk_len-4);
        hxmss_test_store_be32(pk,oid);
        vector_ok=vector_ok && hxmss_test_digest_matches(pk+4,pk_len-4,expected_pk_digest);
        vector_ok=vector_ok && hxmss_test_hex_parse(hxmss_test_oid7_sig_hex,sig,sig_len);
        const uint8_t message[1]= {37};
        vector_ok=vector_ok && hxmss_verify(sig,sig_len,message,1,pk,pk_len);
        sig[10]^=1;
        vector_ok=vector_ok && (!hxmss_verify(sig,sig_len,message,1,pk,pk_len));
        printf("hcrypto xmss oid 7 verify: %s\r\n",vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }

    {
        /* OID4 (SHA2_10_512) 固定公钥/签名验证向量 */
        static const char expected_pk_digest[]="74ee7c42b4e42a424ed9";
        uint32_t oid=HXMSS_OID_SHA2_10_512;
        size_t pk_len=hxmss_public_key_size(oid);
        size_t sig_len=hxmss_signature_size(oid);
        uint8_t pk[HXMSS_MAX_PUBLIC_KEY_BYTES];
        uint8_t sig[HXMSS_MAX_SIGNATURE_BYTES];
        bool vector_ok=(pk_len==132) && (sig_len==9092);
        vector_ok=vector_ok && hxmss_test_hex_parse(hxmss_test_oid4_pk_hex,pk+4,pk_len-4);
        hxmss_test_store_be32(pk,oid);
        vector_ok=vector_ok && hxmss_test_digest_matches(pk+4,pk_len-4,expected_pk_digest);
        vector_ok=vector_ok && hxmss_test_hex_parse(hxmss_test_oid4_sig_hex,sig,sig_len);
        const uint8_t message[1]= {37};
        vector_ok=vector_ok && hxmss_verify(sig,sig_len,message,1,pk,pk_len);
        sig[sig_len-1]^=1;
        vector_ok=vector_ok && (!hxmss_verify(sig,sig_len,message,1,pk,pk_len));
        printf("hcrypto xmss oid 4 verify: %s\r\n",vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }

    {
        /* 参数集/长度/边界/负样本 */
        bool boundary_ok=true;
        uint32_t supported[]=
        {
            HXMSS_OID_SHA2_10_256,HXMSS_OID_SHA2_16_256,HXMSS_OID_SHA2_20_256,
            HXMSS_OID_SHA2_10_512,HXMSS_OID_SHA2_16_512,HXMSS_OID_SHA2_20_512,
            HXMSS_OID_SHAKE_10_256,HXMSS_OID_SHAKE_16_256,HXMSS_OID_SHAKE_20_256,
            HXMSS_OID_SHAKE_10_512,HXMSS_OID_SHAKE_16_512,HXMSS_OID_SHAKE_20_512
        };
        for(size_t i=0; i<(sizeof(supported)/sizeof(supported[0])); i++)
        {
            boundary_ok=boundary_ok && hxmss_oid_is_supported(supported[i]);
            boundary_ok=boundary_ok && (hxmss_public_key_size(supported[i])>0);
            boundary_ok=boundary_ok && (hxmss_private_key_size(supported[i])>0);
            boundary_ok=boundary_ok && (hxmss_signature_size(supported[i])>0);
        }
        boundary_ok=boundary_ok && !hxmss_oid_is_supported(0);
        boundary_ok=boundary_ok && !hxmss_oid_is_supported(13);
        boundary_ok=boundary_ok && !hxmss_oid_is_supported(0xFFFFFFFFu);
        boundary_ok=boundary_ok && (hxmss_public_key_size(0)==0);
        boundary_ok=boundary_ok && (hxmss_signature_size(99)==0);
        boundary_ok=boundary_ok && (hxmss_private_key_size(99)==0);
        boundary_ok=boundary_ok && (hxmss_public_key_size(HXMSS_OID_SHA2_10_256)==68);
        boundary_ok=boundary_ok && (hxmss_private_key_size(HXMSS_OID_SHA2_10_256)==136);
        boundary_ok=boundary_ok && (hxmss_signature_size(HXMSS_OID_SHA2_10_256)==2500);
        boundary_ok=boundary_ok && (hxmss_public_key_size(HXMSS_OID_SHA2_20_512)==132);
        boundary_ok=boundary_ok && (hxmss_private_key_size(HXMSS_OID_SHA2_20_512)==264);
        boundary_ok=boundary_ok && (hxmss_signature_size(HXMSS_OID_SHA2_20_512)==9732);

        uint8_t pk[HXMSS_MAX_PUBLIC_KEY_BYTES]= {0};
        uint8_t sk[HXMSS_MAX_PRIVATE_KEY_BYTES]= {0};
        uint8_t sig[HXMSS_MAX_SIGNATURE_BYTES]= {0};
        uint8_t seed[3*HXMSS_MAX_N]= {0};
        size_t pk_len=hxmss_public_key_size(HXMSS_OID_SHA2_10_256);
        size_t sk_len=hxmss_private_key_size(HXMSS_OID_SHA2_10_256);
        size_t sig_len=hxmss_signature_size(HXMSS_OID_SHA2_10_256);
        const uint8_t message[3]= {1,2,3};
        hxmss_test_store_be32(pk,HXMSS_OID_SHA2_10_256);
        hxmss_test_store_be32(sk,HXMSS_OID_SHA2_10_256);
        boundary_ok=boundary_ok && !hxmss_keypair_derand(HXMSS_OID_SHA2_10_256,NULL,pk_len,sk,sk_len,seed);
        boundary_ok=boundary_ok && !hxmss_keypair_derand(HXMSS_OID_SHA2_10_256,pk,pk_len,NULL,sk_len,seed);
        boundary_ok=boundary_ok && !hxmss_keypair_derand(HXMSS_OID_SHA2_10_256,pk,pk_len,sk,sk_len,NULL);
        boundary_ok=boundary_ok && !hxmss_keypair_derand(HXMSS_OID_SHA2_10_256,pk,pk_len-1,sk,sk_len,seed);
        boundary_ok=boundary_ok && !hxmss_keypair_derand(HXMSS_OID_SHA2_10_256,pk,pk_len,sk,sk_len-1,seed);
        boundary_ok=boundary_ok && !hxmss_keypair_derand(0,pk,pk_len,sk,sk_len,seed);

        /* 无效签名/公钥长度与参数 */
        boundary_ok=boundary_ok && !hxmss_sign(sig,sig_len,message,sizeof(message),NULL,sk_len);
        boundary_ok=boundary_ok && !hxmss_sign(NULL,sig_len,message,sizeof(message),sk,sk_len);
        boundary_ok=boundary_ok && !hxmss_sign(sig,sig_len-1,message,sizeof(message),sk,sk_len);
        boundary_ok=boundary_ok && (hxmss_test_load_be32(sk+4)==0);
        boundary_ok=boundary_ok && !hxmss_sign(sig,sig_len,NULL,1,sk,sk_len);
        boundary_ok=boundary_ok && !hxmss_sign(sig,sig_len,message,sizeof(message),sk,sk_len-1);
        /* 短私钥缓冲区在读取OID前拒绝并清零签名输出 */
        for(size_t short_len=0; short_len<4U; short_len++)
        {
            uint8_t short_key[4]={0};
            hxmss_test_store_be32(short_key,HXMSS_OID_SHA2_10_256);
            memset(sig,0xA5,sig_len);
            boundary_ok=boundary_ok && !hxmss_sign(sig,sig_len,message,sizeof(message),short_key,short_len);
            bool zeroed=true;
            for(size_t j=0; j<sig_len; j++) zeroed=zeroed && (sig[j]==0U);
            boundary_ok=boundary_ok && zeroed;
        }
        memset(sig,0xA5,sig_len);
        boundary_ok=boundary_ok && !hxmss_sign(sig,sig_len,message,sizeof(message),sk,4U);
        bool short_zeroed=true;
        for(size_t j=0; j<sig_len; j++) short_zeroed=short_zeroed && (sig[j]==0U);
        boundary_ok=boundary_ok && short_zeroed;
        /* 全零签名/full length与正确公钥长度应验签失败 */
        boundary_ok=boundary_ok && !hxmss_verify(sig,sig_len,message,sizeof(message),pk,pk_len);
        boundary_ok=boundary_ok && !hxmss_verify(NULL,sig_len,message,sizeof(message),pk,pk_len);
        boundary_ok=boundary_ok && !hxmss_verify(sig,sig_len,message,sizeof(message),NULL,pk_len);
        boundary_ok=boundary_ok && !hxmss_verify(sig,sig_len-1,message,sizeof(message),pk,pk_len);
        boundary_ok=boundary_ok && !hxmss_verify(sig,sig_len,message,sizeof(message),pk,pk_len-1);
        printf("hcrypto xmss boundary: %s\r\n",boundary_ok?"ok":"failed");
        ok=ok && boundary_ok;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hxmss_test(argc,argv);
}
