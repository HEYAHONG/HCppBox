/*
 * hbox 单元测试
 * RC4-HMAC-MD5拼接模式已知答案、篡改与参数校验测试。
 * TLS向量来源: OpenSSL test/recipes/30-test_evp_data/evpciph_rc4_stitched.txt。
 * 非TLS向量来源: RFC 6229 RC4密钥流。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hrc4_hmac_md5_test_hex(const char *hex,uint8_t *value,size_t value_length)
{
    if(strlen(hex)!=value_length*2)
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

static bool hrc4_hmac_md5_test_stream(void)
{
    static const char key_hex[]="0102030405";
    static const char plain_hex[]="00000000000000000000000000000000";
    static const char cipher_hex[]="b2396305f03dc027ccc3524a0a1118a8";
    uint8_t key[5];
    uint8_t plain[16];
    uint8_t expected[16];
    uint8_t cipher[16]= {0};
    uint8_t roundtrip[16]= {0};
    hrc4_hmac_md5_context_t ctx;
    size_t cipher_length=0;
    size_t roundtrip_length=0;
    bool match=hrc4_hmac_md5_test_hex(key_hex,key,sizeof(key))
               && hrc4_hmac_md5_test_hex(plain_hex,plain,sizeof(plain))
               && hrc4_hmac_md5_test_hex(cipher_hex,expected,sizeof(expected))
               && (hrc4_hmac_md5_set_key(&ctx,key,sizeof(key),NULL,0)==0);
    if(match)
    {
        match=(hrc4_hmac_md5_encrypt(&ctx,plain,sizeof(plain),cipher,sizeof(cipher),&cipher_length)==0)
              && (cipher_length==sizeof(cipher))
              && (memcmp(cipher,expected,sizeof(expected))==0)
              && (hrc4_hmac_md5_decrypt(&ctx,cipher,cipher_length,roundtrip,sizeof(roundtrip),&roundtrip_length)==0)
              && (roundtrip_length==sizeof(plain))
              && (memcmp(roundtrip,plain,sizeof(plain))==0);
    }
    printf("hcrypto rc4-hmac-md5 stream kat: %s\r\n",match?"ok":"failed");
    return match;
}

static bool hrc4_hmac_md5_test_tls(void)
{
    static const char key_hex[]="d48ecc0a163a06626bd1b7e172dfb5b3";
    static const char mac_key_hex[]="5973581f63768353af37d3f51ec9f6ef";
    static const char aad_encrypt_hex[]="90a1b2c3e4f506172803010050";
    static const char aad_decrypt_hex[]="90a1b2c3e4f506172803010060";
    static const char plain_hex[]="000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f000102030405060708090a0b0c0d0e0f";
    static const char cipher_hex[]="eea8eba927d9b16c640958f922b3ca43b197eea520674aa1d059156dfd4c12249e2890e8f3c72676e20fe4a30848c1cc6c12f4596d6e290b5f84745ac36959645ea4acabc84e748b2fd5e4228a2fe4f8c5792501fca9d8455160d626dc1a9716";
    uint8_t key[16];
    uint8_t mac_key[16];
    uint8_t aad_encrypt[HRC4_HMAC_MD5_TLS_AAD_SIZE];
    uint8_t aad_decrypt[HRC4_HMAC_MD5_TLS_AAD_SIZE];
    uint8_t plain[80];
    uint8_t expected[96];
    uint8_t cipher[96]= {0};
    uint8_t roundtrip[80]= {0};
    hrc4_hmac_md5_context_t ctx;
    size_t cipher_length=0;
    size_t roundtrip_length=0;
    bool match=hrc4_hmac_md5_test_hex(key_hex,key,sizeof(key))
               && hrc4_hmac_md5_test_hex(mac_key_hex,mac_key,sizeof(mac_key))
               && hrc4_hmac_md5_test_hex(aad_encrypt_hex,aad_encrypt,sizeof(aad_encrypt))
               && hrc4_hmac_md5_test_hex(aad_decrypt_hex,aad_decrypt,sizeof(aad_decrypt))
               && hrc4_hmac_md5_test_hex(plain_hex,plain,sizeof(plain))
               && hrc4_hmac_md5_test_hex(cipher_hex,expected,sizeof(expected))
               && (hrc4_hmac_md5_set_key(&ctx,key,sizeof(key),mac_key,sizeof(mac_key))==0)
               && (hrc4_hmac_md5_set_tls_aad(&ctx,aad_encrypt)==0);
    if(match)
    {
        match=(hrc4_hmac_md5_encrypt(&ctx,plain,sizeof(plain),cipher,sizeof(cipher),&cipher_length)==0)
              && (cipher_length==sizeof(expected))
              && (memcmp(cipher,expected,sizeof(expected))==0);
    }
    if(match)
    {
        match=(hrc4_hmac_md5_set_tls_aad(&ctx,aad_decrypt)==0)
              && (hrc4_hmac_md5_decrypt(&ctx,cipher,sizeof(cipher),roundtrip,sizeof(roundtrip),&roundtrip_length)==0)
              && (roundtrip_length==sizeof(plain))
              && (memcmp(roundtrip,plain,sizeof(plain))==0);
    }
    printf("hcrypto rc4-hmac-md5 tls kat: %s\r\n",match?"ok":"failed");
    return match;
}

static bool hrc4_hmac_md5_test_tamper(void)
{
    static const char key_hex[]="d48ecc0a163a06626bd1b7e172dfb5b3";
    static const char mac_key_hex[]="5973581f63768353af37d3f51ec9f6ef";
    static const char aad_decrypt_hex[]="90a1b2c3e4f506172803010060";
    static const char cipher_hex[]="eea8eba927d9b16c640958f922b3ca43b197eea520674aa1d059156dfd4c12249e2890e8f3c72676e20fe4a30848c1cc6c12f4596d6e290b5f84745ac36959645ea4acabc84e748b2fd5e4228a2fe4f8c5792501fca9d8455160d626dc1a9716";
    uint8_t key[16];
    uint8_t mac_key[16];
    uint8_t aad_decrypt[HRC4_HMAC_MD5_TLS_AAD_SIZE];
    uint8_t expected[96];
    uint8_t tampered[96];
    uint8_t output[96];
    hrc4_hmac_md5_context_t ctx;
    size_t output_length=0;
    bool match=hrc4_hmac_md5_test_hex(key_hex,key,sizeof(key))
               && hrc4_hmac_md5_test_hex(mac_key_hex,mac_key,sizeof(mac_key))
               && hrc4_hmac_md5_test_hex(aad_decrypt_hex,aad_decrypt,sizeof(aad_decrypt))
               && hrc4_hmac_md5_test_hex(cipher_hex,expected,sizeof(expected))
               && (hrc4_hmac_md5_set_key(&ctx,key,sizeof(key),mac_key,sizeof(mac_key))==0)
               && (hrc4_hmac_md5_set_tls_aad(&ctx,aad_decrypt)==0);
    if(match)
    {
        memcpy(tampered,expected,sizeof(tampered));
        tampered[0]^=0x01;
        memset(output,0xA5,sizeof(output));
        bool rejected=(hrc4_hmac_md5_decrypt(&ctx,tampered,sizeof(tampered),output,sizeof(output),&output_length)!=0);
        bool zeroed=true;
        for(size_t i=0; i<sizeof(output)-HRC4_HMAC_MD5_DIGEST_SIZE; i++)
        {
            if(output[i]!=0)
            {
                zeroed=false;
            }
        }
        match=rejected && zeroed;
    }
    if(match)
    {
        memcpy(tampered,expected,sizeof(tampered));
        tampered[sizeof(tampered)-1]^=0x01;
        memset(output,0xA5,sizeof(output));
        match=(hrc4_hmac_md5_decrypt(&ctx,tampered,sizeof(tampered),output,sizeof(output),&output_length)!=0);
    }
    if(match)
    {
        hrc4_hmac_md5_context_t wrong_ctx;
        key[0]^=0x01;
        match=(hrc4_hmac_md5_set_key(&wrong_ctx,key,sizeof(key),mac_key,sizeof(mac_key))==0)
              && (hrc4_hmac_md5_set_tls_aad(&wrong_ctx,aad_decrypt)==0)
              && (hrc4_hmac_md5_decrypt(&wrong_ctx,expected,sizeof(expected),output,sizeof(output),&output_length)!=0);
    }
    printf("hcrypto rc4-hmac-md5 tamper: %s\r\n",match?"ok":"failed");
    return match;
}

static bool hrc4_hmac_md5_test_parameters(void)
{
    uint8_t key[16]= {0};
    uint8_t mac_key[16]= {0};
    uint8_t aad[HRC4_HMAC_MD5_TLS_AAD_SIZE]= {0};
    uint8_t input[32]= {0};
    uint8_t output[64]= {0};
    hrc4_hmac_md5_context_t ctx= {};
    size_t output_length=0;
    bool ok=true;
    bool reject=(hrc4_hmac_md5_set_key(NULL,key,sizeof(key),mac_key,sizeof(mac_key))!=0)
                && (hrc4_hmac_md5_set_key(&ctx,NULL,sizeof(key),mac_key,sizeof(mac_key))!=0)
                && (hrc4_hmac_md5_set_key(&ctx,key,0,mac_key,sizeof(mac_key))!=0)
                && (hrc4_hmac_md5_set_key(&ctx,key,sizeof(key),NULL,1)!=0)
                && (hrc4_hmac_md5_set_tls_aad(&ctx,aad)!=0);
    bool accept=(hrc4_hmac_md5_set_key(&ctx,key,sizeof(key),mac_key,sizeof(mac_key))==0);
    if(accept)
    {
        aad[11]=0;
        aad[12]=32;
        if(hrc4_hmac_md5_set_tls_aad(&ctx,NULL)!=0)
        {
            printf("hcrypto rc4-hmac-md5 null aad: ok\r\n");
        }
        else
        {
            ok=false;
        }
        if(hrc4_hmac_md5_set_tls_aad(&ctx,aad)!=0)
        {
            ok=false;
        }
        if((hrc4_hmac_md5_encrypt(&ctx,input,31,output,sizeof(output),&output_length)==0)
           || (hrc4_hmac_md5_encrypt(&ctx,input,32,output,40,&output_length)==0))
        {
            printf("hcrypto rc4-hmac-md5 length/outsize: failed\r\n");
            ok=false;
        }
        aad[11]=0;
        aad[12]=15;
        if((hrc4_hmac_md5_set_tls_aad(&ctx,aad)!=0)
           || (hrc4_hmac_md5_decrypt(&ctx,input,15,output,sizeof(output),&output_length)==0))
        {
            printf("hcrypto rc4-hmac-md5 short tls aad: failed\r\n");
            ok=false;
        }
    }
    printf("hcrypto rc4-hmac-md5 parameters: %s\r\n",(ok&&reject&&accept)?"ok":"failed");
    return ok && reject && accept;
}

/*
 * 可推进状态接口测试:
 *  - 非TLS模式下连续两次update等价于一次拼接加密;
 *  - TLS模式下两条记录连续加密/解密与固定向量一致(向量由OpenSSL 3.5.5
 *    RC4-HMAC-MD5语义计算,第二条记录沿用第一条之后的RC4密钥流);
 *  - 一次性接口不推进状态;
 *  - 解密失败不推进状态。
 */
static bool hrc4_hmac_md5_test_update_stream(void)
{
    static const char key_hex[]="0102030405";
    uint8_t key[5];
    uint8_t first[16];
    uint8_t second[21];
    uint8_t joined[37];
    uint8_t joined_cipher[37];
    uint8_t update_cipher[37];
    uint8_t first_out[16];
    uint8_t second_out[21];
    size_t joined_length=0,first_length=0,second_length=0,decrypt_first=0,decrypt_second=0;
    hrc4_hmac_md5_context_t ctx_once,ctx_update,ctx_decrypt;
    bool match=hrc4_hmac_md5_test_hex(key_hex,key,sizeof(key));
    if(!match)
    {
        return false;
    }
    for(size_t i=0; i<sizeof(joined); i++)
    {
        joined[i]=(uint8_t)(i*7+3);
    }
    memcpy(first,joined,sizeof(first));
    memcpy(second,joined+sizeof(first),sizeof(second));
    match=(hrc4_hmac_md5_set_key(&ctx_once,key,sizeof(key),NULL,0)==0)
          && (hrc4_hmac_md5_set_key(&ctx_update,key,sizeof(key),NULL,0)==0)
          && (hrc4_hmac_md5_set_key(&ctx_decrypt,key,sizeof(key),NULL,0)==0);
    match=match && (hrc4_hmac_md5_encrypt(&ctx_once,joined,sizeof(joined),joined_cipher,sizeof(joined_cipher),&joined_length)==0);
    match=match && (hrc4_hmac_md5_encrypt_update(&ctx_update,first,sizeof(first),update_cipher,sizeof(update_cipher),&first_length)==0);
    match=match && (hrc4_hmac_md5_encrypt_update(&ctx_update,second,sizeof(second),update_cipher+first_length,sizeof(update_cipher)-first_length,&second_length)==0);
    match=match && (joined_length==sizeof(joined))
          && (first_length==sizeof(first)) && (second_length==sizeof(second))
          && (memcmp(joined_cipher,update_cipher,sizeof(joined_cipher))==0);
    /* 解密更新必须与加密更新对称 */
    match=match && (hrc4_hmac_md5_decrypt_update(&ctx_decrypt,update_cipher,sizeof(first),first_out,sizeof(first_out),&decrypt_first)==0)
          && (decrypt_first==sizeof(first)) && (memcmp(first_out,first,sizeof(first))==0);
    match=match && (hrc4_hmac_md5_decrypt_update(&ctx_decrypt,update_cipher+sizeof(first),sizeof(second),second_out,sizeof(second_out),&decrypt_second)==0)
          && (decrypt_second==sizeof(second)) && (memcmp(second_out,second,sizeof(second))==0);
    /* 一次性接口不推进状态:重复调用输出相同 */
    {
        uint8_t again[37];
        size_t again_length=0;
        match=match && (hrc4_hmac_md5_encrypt(&ctx_once,joined,sizeof(joined),again,sizeof(again),&again_length)==0)
              && (again_length==joined_length)
              && (memcmp(again,joined_cipher,sizeof(again))==0);
    }
    printf("hcrypto rc4-hmac-md5 update stream: %s\r\n",match?"ok":"failed");
    return match;
}

static bool hrc4_hmac_md5_test_update_tls(void)
{
    static const char key_hex[]="d48ecc0a163a06626bd1b7e172dfb5b3";
    static const char mac_key_hex[]="5973581f63768353af37d3f51ec9f6ef";
    static const char aad1_encrypt_hex[]="90a1b2c3e4f506172803010050";
    static const char aad1_decrypt_hex[]="90a1b2c3e4f506172803010060";
    static const char aad2_encrypt_hex[]="90a1b2c3e4f506172803010020";
    static const char aad2_decrypt_hex[]="90a1b2c3e4f506172803010030";
    static const char plain1_hex[]="000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f000102030405060708090a0b0c0d0e0f";
    static const char plain2_hex[]="404142434445464748494a4b4c4d4e4f505152535455565758595a5b5c5d5e5f";
    static const char record1_hex[]="eea8eba927d9b16c640958f922b3ca43b197eea520674aa1d059156dfd4c12249e2890e8f3c72676e20fe4a30848c1cc6c12f4596d6e290b5f84745ac36959645ea4acabc84e748b2fd5e4228a2fe4f8c5792501fca9d8455160d626dc1a9716";
    static const char record2_hex[]="067cbfcbea3fccd77cf27940e0624c3a585f34b606ebb81fd60a26032b76bfc5372776b2780e1b9a66d0b2ea03d0997a";
    uint8_t key[16];
    uint8_t mac_key[16];
    uint8_t aad1_encrypt[HRC4_HMAC_MD5_TLS_AAD_SIZE],aad1_decrypt[HRC4_HMAC_MD5_TLS_AAD_SIZE];
    uint8_t aad2_encrypt[HRC4_HMAC_MD5_TLS_AAD_SIZE],aad2_decrypt[HRC4_HMAC_MD5_TLS_AAD_SIZE];
    uint8_t plain1[80],plain2[32];
    uint8_t record1[96],record2[48];
    uint8_t output1[96],output2[48];
    uint8_t tampered[96];
    size_t length1=0,length2=0;
    hrc4_hmac_md5_context_t ctx;
    bool match=hrc4_hmac_md5_test_hex(key_hex,key,sizeof(key))
               && hrc4_hmac_md5_test_hex(mac_key_hex,mac_key,sizeof(mac_key))
               && hrc4_hmac_md5_test_hex(aad1_encrypt_hex,aad1_encrypt,sizeof(aad1_encrypt))
               && hrc4_hmac_md5_test_hex(aad1_decrypt_hex,aad1_decrypt,sizeof(aad1_decrypt))
               && hrc4_hmac_md5_test_hex(aad2_encrypt_hex,aad2_encrypt,sizeof(aad2_encrypt))
               && hrc4_hmac_md5_test_hex(aad2_decrypt_hex,aad2_decrypt,sizeof(aad2_decrypt))
               && hrc4_hmac_md5_test_hex(plain1_hex,plain1,sizeof(plain1))
               && hrc4_hmac_md5_test_hex(plain2_hex,plain2,sizeof(plain2))
               && hrc4_hmac_md5_test_hex(record1_hex,record1,sizeof(record1))
               && hrc4_hmac_md5_test_hex(record2_hex,record2,sizeof(record2))
               && (hrc4_hmac_md5_set_key(&ctx,key,sizeof(key),mac_key,sizeof(mac_key))==0);
    if(!match)
    {
        printf("hcrypto rc4-hmac-md5 update tls: failed\r\n");
        return false;
    }
    /* 连续两条记录加密: 状态推进后与固定向量一致 */
    match=(hrc4_hmac_md5_set_tls_aad(&ctx,aad1_encrypt)==0)
          && (hrc4_hmac_md5_encrypt_update(&ctx,plain1,sizeof(plain1),output1,sizeof(output1),&length1)==0)
          && (length1==sizeof(record1)) && (memcmp(output1,record1,sizeof(record1))==0)
          && (hrc4_hmac_md5_set_tls_aad(&ctx,aad2_encrypt)==0)
          && (hrc4_hmac_md5_encrypt_update(&ctx,plain2,sizeof(plain2),output2,sizeof(output2),&length2)==0)
          && (length2==sizeof(record2)) && (memcmp(output2,record2,sizeof(record2))==0);
    /* 连续两条记录解密(接收方独立上下文,复位密钥与RC4状态) */
    match=match && (hrc4_hmac_md5_set_key(&ctx,key,sizeof(key),mac_key,sizeof(mac_key))==0)
          && (hrc4_hmac_md5_set_tls_aad(&ctx,aad1_decrypt)==0)
          && (hrc4_hmac_md5_decrypt_update(&ctx,record1,sizeof(record1),output1,sizeof(output1),&length1)==0)
          && (length1==sizeof(plain1)) && (memcmp(output1,plain1,sizeof(plain1))==0)
          && (hrc4_hmac_md5_set_tls_aad(&ctx,aad2_decrypt)==0)
          && (hrc4_hmac_md5_decrypt_update(&ctx,record2,sizeof(record2),output2,sizeof(output2),&length2)==0)
          && (length2==sizeof(plain2)) && (memcmp(output2,plain2,sizeof(plain2))==0);
    /* 显式advance与update等价 */
    {
        hrc4_hmac_md5_context_t advanced;
        size_t advanced_length=0;
        match=match && (hrc4_hmac_md5_set_key(&advanced,key,sizeof(key),mac_key,sizeof(mac_key))==0)
              && (hrc4_hmac_md5_advance(&advanced,sizeof(record1))==0)
              && (hrc4_hmac_md5_set_tls_aad(&advanced,aad2_encrypt)==0)
              && (hrc4_hmac_md5_encrypt(&advanced,plain2,sizeof(plain2),output2,sizeof(output2),&advanced_length)==0)
              && (advanced_length==sizeof(record2)) && (memcmp(output2,record2,sizeof(record2))==0);
    }
    /* 解密失败不推进状态: 先篡改失败,再解密正确记录仍成功 */
    {
        hrc4_hmac_md5_context_t failed;
        memcpy(tampered,record1,sizeof(tampered));
        tampered[0]^=0x01;
        match=match && (hrc4_hmac_md5_set_key(&failed,key,sizeof(key),mac_key,sizeof(mac_key))==0)
              && (hrc4_hmac_md5_set_tls_aad(&failed,aad1_decrypt)==0)
              && (hrc4_hmac_md5_decrypt_update(&failed,tampered,sizeof(tampered),output1,sizeof(output1),&length1)!=0)
              && (hrc4_hmac_md5_decrypt_update(&failed,record1,sizeof(record1),output1,sizeof(output1),&length1)==0)
              && (length1==sizeof(plain1)) && (memcmp(output1,plain1,sizeof(plain1))==0);
    }
    printf("hcrypto rc4-hmac-md5 update tls: %s\r\n",match?"ok":"failed");
    return match;
}

int hrc4_hmac_md5_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && hrc4_hmac_md5_test_stream());
    ok=(ok && hrc4_hmac_md5_test_tls());
    ok=(ok && hrc4_hmac_md5_test_tamper());
    ok=(ok && hrc4_hmac_md5_test_parameters());
    ok=(ok && hrc4_hmac_md5_test_update_stream());
    ok=(ok && hrc4_hmac_md5_test_update_tls());
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hrc4_hmac_md5_test(argc,argv);
}
