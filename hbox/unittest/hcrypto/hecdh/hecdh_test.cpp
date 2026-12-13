/*
 * hbox 单元测试
 * ECDH KEM(NIST P-256/P-384/P-521)自洽与已知答案测试。
 * 向量来源: OpenSSL(3.5.5) ECDH 原始X坐标,由cryptography生成。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hecdh_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hecdh_test_is_zero(const uint8_t *value,size_t length)
{
    uint8_t acc=0;
    for(size_t i=0; i<length; i++)
    {
        acc|=value[i];
    }
    return acc==0;
}

typedef struct
{
    hecdh_kem_curve_t curve;
    const char *name;
    size_t private_key_size;
    size_t public_key_size;
    size_t shared_secret_size;
    const char *private_key;
    const char *ciphertext;
    const char *shared_secret;
} hecdh_test_item_t;

static const hecdh_test_item_t hecdh_test_items[]=
{
    {
        HECDH_KEM_SECP256R1,"P-256",32,65,32,
        "01080f161d242b323940474e555c636a71787f868d949ba2a9b0b7bec5ccd3da",
        "049aa0c8cf2c7d1a3aadf3cc1a9ae6ddb166d942d6725546f18a94a312ba297d7e0603f5365ac752648d1e8702cbd60ac61171c171b9d9f9686941227ff77083a9",
        "1b4b0799a0f1309b827bbed025dd3df516a05f133fcd775c9091fd9c5dadfab9"
    },
    {
        HECDH_KEM_SECP384R1,"P-384",48,97,48,
        "01080f161d242b323940474e555c636a71787f868d949ba2a9b0b7bec5ccd3dae1e8eff6fd040b121920272e353c434a",
        "0452c6243481b08a8ac29360ba811ddc312225e67ecd2056971aa615eccafd053e426c11371027d3f05915e1ef9e5e85a5eeeb49c7163a683843758a6c0c42f6cd07f2ecb785ddaf555248cde8b14067c8604acb118475ea5cf6be0720b0d3e1b3",
        "13a20b4d7a28e106ba7a83c64167024704ba016620639873492ea0c4294c3543e9ceee5ac670b51008db1c20e256d458"
    },
    {
        HECDH_KEM_SECP521R1,"P-521",66,133,66,
        "00000f161d242b323940474e555c636a71787f868d949ba2a9b0b7bec5ccd3dae1e8eff6fd040b121920272e353c434a51585f666d747b828990979ea5acb3bac1c8",
        "04003fcacca457da873cb328917dacf404cd0648ce429e4dda9cfc50f425be6044756a06d77c311125c7877c7b3c323adfad5a9a90bf8a1c7517222d9b938399911ef501e8562393dcf2c16597a863449fe5e73874cce7059515d09d5bafe9ea101757e0d59c7d053bb0bcddaf9e250432c87de0ac635551fc092f009ed7db70971311f997",
        "0166b37890cebfae7c93478e632cf24fa9542927a8090a1fa6a46ad06ea43121a3739015129ee8d99fa10c488009cf9d97156ee4a643ffc018350483a4308bab9686"
    }
};

int hecdh_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    /*
     * 曲线长度接口。
     */
    {
        bool sizes_ok=(hecdh_kem_private_key_size(HECDH_KEM_SECP256R1)==32)
                      && (hecdh_kem_public_key_size(HECDH_KEM_SECP256R1)==65)
                      && (hecdh_kem_shared_secret_size(HECDH_KEM_SECP256R1)==32)
                      && (hecdh_kem_private_key_size(HECDH_KEM_SECP384R1)==48)
                      && (hecdh_kem_public_key_size(HECDH_KEM_SECP384R1)==97)
                      && (hecdh_kem_shared_secret_size(HECDH_KEM_SECP384R1)==48)
                      && (hecdh_kem_private_key_size(HECDH_KEM_SECP521R1)==66)
                      && (hecdh_kem_public_key_size(HECDH_KEM_SECP521R1)==133)
                      && (hecdh_kem_shared_secret_size(HECDH_KEM_SECP521R1)==66)
                      && (hecdh_kem_private_key_size((hecdh_kem_curve_t)0)==0)
                      && (hecdh_kem_public_key_size((hecdh_kem_curve_t)0)==0);
        printf("hcrypto ecdh kem: curve sizes %s\r\n",sizes_ok?"ok":"failed");
        ok=ok && sizes_ok;
    }

    /*
     * 固定私钥/密文/共享密钥已知答案。
     */
    for(size_t i=0; i<sizeof(hecdh_test_items)/sizeof(hecdh_test_items[0]); i++)
    {
        const hecdh_test_item_t *item=&hecdh_test_items[i];
        uint8_t private_key[HECDH_KEM_MAX_PRIVATE_KEY_SIZE];
        uint8_t ciphertext[HECDH_KEM_MAX_PUBLIC_KEY_SIZE];
        uint8_t expected[HECDH_KEM_MAX_SHARED_SECRET_SIZE];
        uint8_t secret[HECDH_KEM_MAX_SHARED_SECRET_SIZE];
        size_t secret_length=sizeof(secret);
        bool kat_ok=hecdh_test_hex(item->private_key,private_key,item->private_key_size)
                    && hecdh_test_hex(item->ciphertext,ciphertext,item->public_key_size)
                    && hecdh_test_hex(item->shared_secret,expected,item->shared_secret_size);
        if(kat_ok)
        {
            kat_ok=hecdh_kem_decapsulate(item->curve,private_key,item->private_key_size,ciphertext,item->public_key_size,secret,&secret_length)
                   && (secret_length==item->shared_secret_size)
                   && (memcmp(secret,expected,item->shared_secret_size)==0);
        }
        printf("hcrypto ecdh kem: %s kat %s\r\n",item->name,kat_ok?"ok":"failed");
        ok=ok && kat_ok;
    }

    /*
     * 每个曲线自洽往返、密文格式与篡改。
     */
    for(size_t i=0; i<sizeof(hecdh_test_items)/sizeof(hecdh_test_items[0]); i++)
    {
        const hecdh_test_item_t *item=&hecdh_test_items[i];
        uint8_t recipient_public_key[HECDH_KEM_MAX_PUBLIC_KEY_SIZE];
        uint8_t recipient_private_key[HECDH_KEM_MAX_PRIVATE_KEY_SIZE];
        uint8_t ciphertext[HECDH_KEM_MAX_PUBLIC_KEY_SIZE];
        uint8_t tampered[HECDH_KEM_MAX_PUBLIC_KEY_SIZE];
        uint8_t sender_secret[HECDH_KEM_MAX_SHARED_SECRET_SIZE];
        uint8_t recipient_secret[HECDH_KEM_MAX_SHARED_SECRET_SIZE];
        size_t recipient_public_key_length=sizeof(recipient_public_key);
        size_t recipient_private_key_length=sizeof(recipient_private_key);
        size_t ciphertext_length=sizeof(ciphertext);
        size_t sender_secret_length=sizeof(sender_secret);
        size_t recipient_secret_length=sizeof(recipient_secret);
        bool roundtrip_ok=hecdh_kem_keygen(item->curve,recipient_public_key,&recipient_public_key_length,recipient_private_key,&recipient_private_key_length)
                          && (recipient_public_key_length==item->public_key_size)
                          && (recipient_private_key_length==item->private_key_size)
                          && (recipient_public_key[0]==0x04);
        if(roundtrip_ok)
        {
            roundtrip_ok=hecdh_kem_encapsulate(item->curve,recipient_public_key,recipient_public_key_length,ciphertext,&ciphertext_length,sender_secret,&sender_secret_length)
                        && (ciphertext_length==item->public_key_size)
                        && (sender_secret_length==item->shared_secret_size)
                        && (ciphertext[0]==0x04)
                        && (memcmp(ciphertext,recipient_public_key,item->public_key_size)!=0)
                        && !hecdh_test_is_zero(sender_secret,item->shared_secret_size);
        }
        if(roundtrip_ok)
        {
            roundtrip_ok=hecdh_kem_decapsulate(item->curve,recipient_private_key,recipient_private_key_length,ciphertext,ciphertext_length,recipient_secret,&recipient_secret_length)
                        && (recipient_secret_length==item->shared_secret_size)
                        && (memcmp(sender_secret,recipient_secret,item->shared_secret_size)==0);
        }
        printf("hcrypto ecdh kem: %s roundtrip %s\r\n",item->name,roundtrip_ok?"ok":"failed");
        ok=ok && roundtrip_ok;

        /*
         * 篡改密文Y坐标(改变奇偶性)必须校验失败并清空输出。
         */
        bool tamper_ok=roundtrip_ok;
        if(tamper_ok)
        {
            memcpy(tampered,ciphertext,item->public_key_size);
            tampered[item->public_key_size-1]^=0x01;
            memset(recipient_secret,0xA5,sizeof(recipient_secret));
            recipient_secret_length=sizeof(recipient_secret);
            tamper_ok=!hecdh_kem_decapsulate(item->curve,recipient_private_key,recipient_private_key_length,tampered,item->public_key_size,recipient_secret,&recipient_secret_length)
                      && (recipient_secret_length==0)
                      && hecdh_test_is_zero(recipient_secret,sizeof(recipient_secret));
        }
        if(tamper_ok)
        {
            memcpy(tampered,ciphertext,item->public_key_size);
            tampered[0]=0x05;
            recipient_secret_length=sizeof(recipient_secret);
            tamper_ok=!hecdh_kem_decapsulate(item->curve,recipient_private_key,recipient_private_key_length,tampered,item->public_key_size,recipient_secret,&recipient_secret_length);
        }
        if(tamper_ok)
        {
            memcpy(tampered,ciphertext,item->public_key_size);
            memset(tampered,0,item->public_key_size);
            recipient_secret_length=sizeof(recipient_secret);
            tamper_ok=!hecdh_kem_decapsulate(item->curve,recipient_private_key,recipient_private_key_length,tampered,item->public_key_size,recipient_secret,&recipient_secret_length);
        }
        printf("hcrypto ecdh kem: %s tamper %s\r\n",item->name,tamper_ok?"ok":"failed");
        ok=ok && tamper_ok;
    }

    /*
     * NULL/长度错误。
     */
    {
        const size_t private_key_size=hecdh_kem_private_key_size(HECDH_KEM_SECP256R1);
        const size_t public_key_size=hecdh_kem_public_key_size(HECDH_KEM_SECP256R1);
        const size_t shared_secret_size=hecdh_kem_shared_secret_size(HECDH_KEM_SECP256R1);
        uint8_t public_key[HECDH_KEM_MAX_PUBLIC_KEY_SIZE];
        uint8_t private_key[HECDH_KEM_MAX_PRIVATE_KEY_SIZE];
        uint8_t ciphertext[HECDH_KEM_MAX_PUBLIC_KEY_SIZE];
        uint8_t secret[HECDH_KEM_MAX_SHARED_SECRET_SIZE];
        size_t public_key_length=sizeof(public_key);
        size_t private_key_length=sizeof(private_key);
        size_t ciphertext_length=sizeof(ciphertext);
        size_t secret_length=sizeof(secret);
        bool args_ok=hecdh_kem_keygen(HECDH_KEM_SECP256R1,public_key,&public_key_length,private_key,&private_key_length);
        if(args_ok)
        {
            args_ok=hecdh_kem_encapsulate(HECDH_KEM_SECP256R1,public_key,public_key_length,ciphertext,&ciphertext_length,secret,&secret_length);
        }
        if(args_ok)
        {
            uint8_t small_secret[HECDH_KEM_MAX_SHARED_SECRET_SIZE];
            size_t small_length=shared_secret_size-1;
            size_t small_ciphertext_length=public_key_size-1;
            args_ok=!hecdh_kem_keygen((hecdh_kem_curve_t)0,public_key,&public_key_length,private_key,&private_key_length)
                    && !hecdh_kem_keygen(HECDH_KEM_SECP256R1,NULL,&public_key_length,private_key,&private_key_length)
                    && !hecdh_kem_keygen(HECDH_KEM_SECP256R1,public_key,NULL,private_key,&private_key_length)
                    && !hecdh_kem_keygen(HECDH_KEM_SECP256R1,public_key,&public_key_length,NULL,&private_key_length)
                    && !hecdh_kem_keygen(HECDH_KEM_SECP256R1,public_key,&public_key_length,private_key,NULL)
                    && !hecdh_kem_encapsulate(HECDH_KEM_SECP256R1,NULL,public_key_size,ciphertext,&ciphertext_length,secret,&secret_length)
                    && !hecdh_kem_encapsulate(HECDH_KEM_SECP256R1,public_key,public_key_length,NULL,&ciphertext_length,secret,&secret_length)
                    && !hecdh_kem_encapsulate(HECDH_KEM_SECP256R1,public_key,public_key_length,ciphertext,NULL,secret,&secret_length)
                    && !hecdh_kem_encapsulate(HECDH_KEM_SECP256R1,public_key,public_key_length,ciphertext,&ciphertext_length,NULL,&secret_length)
                    && !hecdh_kem_encapsulate(HECDH_KEM_SECP256R1,public_key,public_key_length,ciphertext,&ciphertext_length,secret,NULL)
                    && !hecdh_kem_encapsulate(HECDH_KEM_SECP256R1,public_key,public_key_size-1,ciphertext,&ciphertext_length,secret,&secret_length)
                    && !hecdh_kem_encapsulate(HECDH_KEM_SECP256R1,public_key,public_key_size,ciphertext,&small_ciphertext_length,secret,&secret_length)
                    && !hecdh_kem_encapsulate(HECDH_KEM_SECP256R1,public_key,public_key_size,ciphertext,&ciphertext_length,small_secret,&small_length)
                    && !hecdh_kem_decapsulate(HECDH_KEM_SECP256R1,NULL,private_key_size,ciphertext,public_key_size,secret,&secret_length)
                    && !hecdh_kem_decapsulate(HECDH_KEM_SECP256R1,private_key,private_key_size,NULL,public_key_size,secret,&secret_length)
                    && !hecdh_kem_decapsulate(HECDH_KEM_SECP256R1,private_key,private_key_size,ciphertext,public_key_size,NULL,&secret_length)
                    && !hecdh_kem_decapsulate(HECDH_KEM_SECP256R1,private_key,private_key_size,ciphertext,public_key_size,secret,NULL)
                    && !hecdh_kem_decapsulate(HECDH_KEM_SECP256R1,private_key,private_key_size-1,ciphertext,public_key_size,secret,&secret_length)
                    && !hecdh_kem_decapsulate(HECDH_KEM_SECP256R1,private_key,private_key_size,ciphertext,public_key_size-1,secret,&secret_length)
                    && !hecdh_kem_decapsulate(HECDH_KEM_SECP256R1,private_key,private_key_size,ciphertext,public_key_size,secret,&small_length);
        }
        printf("hcrypto ecdh kem: NULL/length checks %s\r\n",args_ok?"ok":"failed");
        ok=ok && args_ok;
    }

    if(!ok)
    {
        printf("hcrypto ecdh kem: failed!\r\n");
        return 1;
    }
    printf("hcrypto ecdh kem: all ok!\r\n");
    return 0;
}

int main(int argc,const char *argv[])
{
    return hecdh_test(argc,argv);
}
