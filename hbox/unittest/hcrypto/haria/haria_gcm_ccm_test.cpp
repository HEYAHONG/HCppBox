/*
 * hbox 单元测试：ARIA-GCM / ARIA-CCM
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hcrypto_hex2bin(const char *hex,uint8_t *out,size_t out_size)
{
    size_t length=strlen(hex);
    if((length%2)!=0 || (length/2)>out_size)
    {
        return false;
    }
    for(size_t i=0; i<length/2; i++)
    {
        unsigned int value=0;
        if(sscanf(hex+2*i,"%02x",&value)!=1)
        {
            return false;
        }
        out[i]=(uint8_t)value;
    }
    return true;
}

static bool haria_buffer_is_zero(const void *buffer,size_t length)
{
    const uint8_t *data=(const uint8_t *)buffer;
    for(size_t i=0; i<length; i++)
    {
        if(data[i]!=0)
        {
            return false;
        }
    }
    return true;
}

static const char *haria_long_plaintext=
    "f57af5fd4ae19562976ec57a5a7ad55a5af5c5e5c5fdf5c55ad57a4a7272d572"
    "62e9729566ed66e97ac54a4a5a7ad5e15ae5fdd5fd5ac5d56ae56ad5c572d54a"
    "e54ac55a956afd6aed5a4ac562957a9516991691d572fd14e97ae962ed7a9f4a"
    "955af572e162f57a956666e17ae1f54a95f566d54a66e16e4afd6a9f7ae1c5c5"
    "5ae5d56afde916c5e94a6ec56695e14afde1148416e94ad57ac5146ed59d1cc5";

static bool haria_gcm_kat(void)
{
    /* RFC 8269 ARIA-128-GCM */
    {
        uint8_t key[16],iv[12],aad[12],plaintext[160],ciphertext[160],tag[16];
        uint8_t output[160],computed_tag[16];
        if(!hcrypto_hex2bin("e91e5e75da65554a48181f3846349562",key,sizeof(key))
                || !hcrypto_hex2bin("000020e8f5eb00000000315e",iv,sizeof(iv))
                || !hcrypto_hex2bin("8008315ebf2e6fe020e8f5eb",aad,sizeof(aad))
                || !hcrypto_hex2bin(haria_long_plaintext,plaintext,sizeof(plaintext))
                || !hcrypto_hex2bin(
                    "4d8a9a0675550c704b17d8c9ddc81a5cd6f7da34f2fe1b3db7cb3dfb9697102e"
                    "a0f3c1fc2dbc873d44bceeae8e4442974ba21ff6789d3272613fb9631a7cf3f1"
                    "4bacbeb421633a90ffbe58c2fa6bdca534f10d0de0502ce1d531b6336e588782"
                    "78531e5c22bc6c85bbd784d78d9e680aa19031aaf89101d669d7a3965c1f7e16"
                    "229d7463e0535f4e253f5d18187d40b8ae0f564bd970b5e7e2adfb211e89a953",
                    ciphertext,sizeof(ciphertext))
                || !hcrypto_hex2bin("5abace3f37f5a736f4be984bbffbedc1",tag,sizeof(tag)))
        {
            return false;
        }
        haria_gcm_context_t context;
        if(haria_gcm_set_key(&context,key,sizeof(key))!=0)
        {
            return false;
        }
        if(!haria_gcm_encrypt(&context,iv,sizeof(iv),aad,sizeof(aad),plaintext,sizeof(plaintext),output,computed_tag))
        {
            return false;
        }
        if(memcmp(output,ciphertext,sizeof(ciphertext))!=0 || memcmp(computed_tag,tag,sizeof(tag))!=0)
        {
            return false;
        }
        if(!haria_gcm_decrypt(&context,iv,sizeof(iv),aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output))
        {
            return false;
        }
        if(memcmp(output,plaintext,sizeof(plaintext))!=0)
        {
            return false;
        }
    }

    /* 由OpenSSL 3.5生成的固定向量 */
    static const struct
    {
        size_t key_length;
        const char *key;
        const char *iv;
        const char *aad;
        const char *plaintext;
        const char *ciphertext;
        const char *tag;
    } gcm_vectors[]=
    {
        {
            24,"000102030405060708090A0B0C0D0E0F1011121314151617","000102030405060708090A0B",
            "000102030405060708090A0B","000102030405060708090A0B0C0D0E0F10",
            "159F730B48281D8132FCFA8F9D4ADF0066","69B6764442C72FC1D625F26FCF55EB9B"
        },
        {
            16,"000102030405060708090A0B0C0D0E0F","000102030405060708090A0B",
            "","000102030405060708090A0B0C0D0E0F",
            "DBD490ECE48BAB6CB757CD3A2C49304B","44DAD3FF1DA53FB1A0800FA029B08E78"
        }
    };
    for(size_t i=0; i<sizeof(gcm_vectors)/sizeof(gcm_vectors[0]); i++)
    {
        uint8_t key[32],iv[16],aad[16],plaintext[32],ciphertext[32],tag[16];
        uint8_t output[32],computed_tag[16];
        size_t aad_length=strlen(gcm_vectors[i].aad)/2;
        size_t plaintext_length=strlen(gcm_vectors[i].plaintext)/2;
        size_t ciphertext_length=strlen(gcm_vectors[i].ciphertext)/2;
        if(!hcrypto_hex2bin(gcm_vectors[i].key,key,sizeof(key))
                || !hcrypto_hex2bin(gcm_vectors[i].iv,iv,sizeof(iv))
                || !hcrypto_hex2bin(gcm_vectors[i].aad,aad,sizeof(aad))
                || !hcrypto_hex2bin(gcm_vectors[i].plaintext,plaintext,sizeof(plaintext))
                || !hcrypto_hex2bin(gcm_vectors[i].ciphertext,ciphertext,sizeof(ciphertext))
                || !hcrypto_hex2bin(gcm_vectors[i].tag,tag,sizeof(tag)))
        {
            return false;
        }
        haria_gcm_context_t context;
        if(haria_gcm_set_key(&context,key,gcm_vectors[i].key_length)!=0)
        {
            return false;
        }
        if(!haria_gcm_encrypt(&context,iv,12,aad_length?aad:NULL,aad_length,plaintext,plaintext_length,output,computed_tag))
        {
            return false;
        }
        if(memcmp(output,ciphertext,ciphertext_length)!=0 || memcmp(computed_tag,tag,sizeof(tag))!=0)
        {
            return false;
        }
        if(!haria_gcm_decrypt(&context,iv,12,aad_length?aad:NULL,aad_length,ciphertext,ciphertext_length,tag,output))
        {
            return false;
        }
        if(memcmp(output,plaintext,plaintext_length)!=0)
        {
            return false;
        }
    }
    return true;
}

static bool haria_ccm_kat(void)
{
    /* RFC 8269 / IETF ARIA-CCM 向量 */
    uint8_t plaintext[160];
    static const struct
    {
        size_t key_length;
        const char *key;
        const char *iv;
        const char *aad;
        size_t tag_length;
        size_t plaintext_length;
        const char *plaintext;
        const char *ciphertext;
        const char *tag;
    } vectors[]=
    {
        {
            16,"974bee725d44fc3992267b284c3c6750","000020e8f5eb00000000315e","8008315ebf2e6fe020e8f5eb",16,160,haria_long_plaintext,
            "621e408a2e455505b39f704dcbac4307daabbd6d670abc4e42f2fd2fca263f09"
            "4f4683e6fb0b10c5093d42b69dce0ba546520e7c4400975713f3bde93ef13116"
            "0b9cbcd6df78a1502be7c6ea8d395b9ed0078819c3105c0ab92cb67b16ba51bb"
            "1f53508738bf7a37c9a905439b88b7af9d51a407916fdfea8d43bf253721846d"
            "c1671391225fc58d9d0693c8ade6a4ffb034ee6543dd4e651b7a084eae60f855",
            "40f04b6467e300f6b336aedf9df4185b"
        },
        {
            16,"974bee725d44fc3992267b284c3c6750","000020e8f5eb00000000315e","8008315ebf2e6fe020e8f5eb",8,160,haria_long_plaintext,
            "621e408a2e455505b39f704dcbac4307daabbd6d670abc4e42f2fd2fca263f09"
            "4f4683e6fb0b10c5093d42b69dce0ba546520e7c4400975713f3bde93ef13116"
            "0b9cbcd6df78a1502be7c6ea8d395b9ed0078819c3105c0ab92cb67b16ba51bb"
            "1f53508738bf7a37c9a905439b88b7af9d51a407916fdfea8d43bf253721846d"
            "c1671391225fc58d9d0693c8ade6a4ffb034ee6543dd4e651b7a084eae60f855",
            "dd2282c93a67fe4b"
        },
        {
            24,"000102030405060708090A0B0C0D0E0F1011121314151617","000102030405060708090A0B",
            "000102030405060708090A0B",16,17,"000102030405060708090A0B0C0D0E0F10",
            "53E167729B9DC92A919762F6A58553CD3D","67531682C06823C1B97257FD691399A7"
        },
        {
            32,"000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F","000102030405060708090A0B",
            "000102030405060708090A0B",8,17,"000102030405060708090A0B0C0D0E0F10",
            "0DAC9E7483FF6B9F512A0A2EB9F414EBDB","128DEA95CE08CD20"
        }
    };
    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        uint8_t key[32],iv[12],aad[12],ciphertext[160],tag[16],output[160],computed_tag[16];
        size_t ciphertext_length=strlen(vectors[i].ciphertext)/2;
        if(!hcrypto_hex2bin(vectors[i].key,key,sizeof(key))
                || !hcrypto_hex2bin(vectors[i].iv,iv,sizeof(iv))
                || !hcrypto_hex2bin(vectors[i].aad,aad,sizeof(aad))
                || !hcrypto_hex2bin(vectors[i].plaintext,plaintext,sizeof(plaintext))
                || !hcrypto_hex2bin(vectors[i].ciphertext,ciphertext,sizeof(ciphertext))
                || !hcrypto_hex2bin(vectors[i].tag,tag,sizeof(tag)))
        {
            return false;
        }
        haria_ccm_context_t context;
        if(haria_ccm_set_key(&context,key,vectors[i].key_length,vectors[i].tag_length)!=0)
        {
            return false;
        }
        if(!haria_ccm_encrypt(&context,iv,sizeof(iv),aad,sizeof(aad),plaintext,vectors[i].plaintext_length,output,computed_tag))
        {
            return false;
        }
        if(memcmp(output,ciphertext,ciphertext_length)!=0 || memcmp(computed_tag,tag,vectors[i].tag_length)!=0)
        {
            printf("key "); for(size_t z=0;z<vectors[i].key_length;z++) printf("%02x",key[z]); printf("\r\n");
            printf("iv "); for(size_t z=0;z<sizeof(iv);z++) printf("%02x",iv[z]); printf("\r\n");
            printf("aad "); for(size_t z=0;z<sizeof(aad);z++) printf("%02x",aad[z]); printf("\r\n");
            printf("pt "); for(size_t z=0;z<vectors[i].plaintext_length;z++) printf("%02x",plaintext[z]); printf("\r\n");
            for(size_t z=0;z<ciphertext_length;z++) printf("%02x",output[z]);
            printf("\r\n");
            for(size_t z=0;z<vectors[i].tag_length;z++) printf("%02x",computed_tag[z]);
            printf("\r\n");
            return false;
        }
        if(!haria_ccm_decrypt(&context,iv,sizeof(iv),aad,sizeof(aad),ciphertext,ciphertext_length,tag,output))
        {
            return false;
        }
        if(memcmp(output,plaintext,vectors[i].plaintext_length)!=0)
        {
            return false;
        }
    }
    return true;
}

static bool haria_negative(void)
{
    uint8_t key[16],iv[12],aad[12],plaintext[32],ciphertext[32],tag[16],output[32];
    bool ok=true;
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B0C0D0E0F",key,sizeof(key));
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B",iv,sizeof(iv));
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B",aad,sizeof(aad));
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F",plaintext,sizeof(plaintext));
    haria_gcm_context_t gcm;
    ok=ok && (haria_gcm_set_key(&gcm,key,sizeof(key))==0);
    ok=ok && haria_gcm_encrypt(&gcm,iv,sizeof(iv),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag);
    uint8_t bad[32];
    memcpy(bad,tag,sizeof(tag));
    bad[0]^=0x01;
    ok=ok && !haria_gcm_decrypt(&gcm,iv,sizeof(iv),aad,sizeof(aad),ciphertext,sizeof(ciphertext),bad,output);
    uint8_t bad_nonce[12];
    memcpy(bad_nonce,iv,sizeof(bad_nonce));
    bad_nonce[0]^=0x01;
    ok=ok && !haria_gcm_decrypt(&gcm,bad_nonce,sizeof(bad_nonce),aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output);
    uint8_t bad_aad[12];
    memcpy(bad_aad,aad,sizeof(bad_aad));
    bad_aad[0]^=0x01;
    ok=ok && !haria_gcm_decrypt(&gcm,iv,sizeof(iv),bad_aad,sizeof(bad_aad),ciphertext,sizeof(ciphertext),tag,output);
    /* 非法密钥长度后上下文被清零。 */
    memset(&gcm,0xAA,sizeof(gcm));
    ok=ok && (haria_gcm_set_key(&gcm,key,15)!=0);
    ok=ok && haria_buffer_is_zero(&gcm,sizeof(gcm));
    memset(&gcm,0xAA,sizeof(gcm));
    ok=ok && (haria_gcm_set_key(&gcm,NULL,sizeof(key))!=0);
    ok=ok && haria_buffer_is_zero(&gcm,sizeof(gcm));

    haria_ccm_context_t ccm;
    ok=ok && (haria_ccm_set_key(&ccm,key,sizeof(key),16)==0);
    ok=ok && haria_ccm_encrypt(&ccm,iv,sizeof(iv),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag);
    memcpy(bad,tag,sizeof(tag));
    bad[0]^=0x01;
    ok=ok && !haria_ccm_decrypt(&ccm,iv,sizeof(iv),aad,sizeof(aad),ciphertext,sizeof(ciphertext),bad,output);
    ok=ok && (haria_ccm_set_key(&ccm,key,sizeof(key),3)!=0);
    ok=ok && haria_buffer_is_zero(&ccm,sizeof(ccm));
    ok=ok && (haria_ccm_set_key(&ccm,key,sizeof(key),18)!=0);
    ok=ok && haria_buffer_is_zero(&ccm,sizeof(ccm));
    memset(&ccm,0xAA,sizeof(ccm));
    ok=ok && (haria_ccm_set_key(&ccm,key,15,16)!=0);
    ok=ok && haria_buffer_is_zero(&ccm,sizeof(ccm));
    memset(&ccm,0xAA,sizeof(ccm));
    ok=ok && (haria_ccm_set_key(&ccm,NULL,sizeof(key),16)!=0);
    ok=ok && haria_buffer_is_zero(&ccm,sizeof(ccm));
    ok=ok && !haria_ccm_encrypt(&ccm,iv,6,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag);

    /* 任意长度回原文 */
    for(size_t length=0; length<=48; length++)
    {
        uint8_t local_plaintext[48],local_ciphertext[48],local_tag[16];
        for(size_t i=0; i<length; i++)
        {
            local_plaintext[i]=(uint8_t)(i*19+7);
        }
        ok=ok && (haria_ccm_set_key(&ccm,key,sizeof(key),16)==0);
        ok=ok && haria_ccm_encrypt(&ccm,iv,sizeof(iv),aad,sizeof(aad),length?local_plaintext:NULL,length,length?local_ciphertext:NULL,local_tag);
        ok=ok && haria_ccm_decrypt(&ccm,iv,sizeof(iv),aad,sizeof(aad),local_ciphertext,length,local_tag,local_plaintext);
        for(size_t i=0; i<length; i++)
        {
            ok=ok && (local_plaintext[i]==(uint8_t)(i*19+7));
        }
    }
    return ok;
}

static bool haria_key_state(void)
{
    uint8_t key[16],iv[12],aad[8]= {0},plaintext[16],ciphertext[16],tag[16],output[16];
    for(size_t i=0; i<sizeof(key); i++) key[i]=(uint8_t)(i*7+1);
    for(size_t i=0; i<sizeof(iv); i++) iv[i]=(uint8_t)(i*3+2);
    for(size_t i=0; i<sizeof(plaintext); i++) plaintext[i]=(uint8_t)(i*5+3);
    bool ok=true;
    haria_gcm_context_t zero_gcm;
    memset(&zero_gcm,0,sizeof(zero_gcm));
    memset(ciphertext,0xAA,sizeof(ciphertext));
    memset(tag,0xAA,sizeof(tag));
    ok=ok && !haria_gcm_encrypt(&zero_gcm,iv,sizeof(iv),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && haria_buffer_is_zero(ciphertext,sizeof(ciphertext)) && haria_buffer_is_zero(tag,sizeof(tag));
    memset(output,0xAA,sizeof(output));
    ok=ok && !haria_gcm_decrypt(&zero_gcm,iv,sizeof(iv),aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output)
         && haria_buffer_is_zero(output,sizeof(output));
    haria_gcm_context_t gcm;
    memset(&gcm,0xAA,sizeof(gcm));
    ok=ok && (haria_gcm_set_key(&gcm,key,15)!=0) && haria_buffer_is_zero(&gcm,sizeof(gcm));
    memset(tag,0xAA,sizeof(tag));
    memset(ciphertext,0xAA,sizeof(ciphertext));
    ok=ok && !haria_gcm_encrypt(&gcm,iv,sizeof(iv),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && haria_buffer_is_zero(ciphertext,sizeof(ciphertext)) && haria_buffer_is_zero(tag,sizeof(tag));
    ok=ok && (haria_gcm_set_key(&gcm,key,sizeof(key))==0)
         && haria_gcm_encrypt(&gcm,iv,sizeof(iv),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && haria_gcm_decrypt(&gcm,iv,sizeof(iv),aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output)
         && (memcmp(output,plaintext,sizeof(plaintext))==0);

    haria_ccm_context_t zero_ccm;
    memset(&zero_ccm,0,sizeof(zero_ccm));
    memset(ciphertext,0xAA,sizeof(ciphertext));
    memset(output,0xAA,sizeof(output));
    ok=ok && !haria_ccm_encrypt(&zero_ccm,iv,12,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && haria_buffer_is_zero(ciphertext,sizeof(ciphertext));
    ok=ok && !haria_ccm_decrypt(&zero_ccm,iv,12,aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output)
         && haria_buffer_is_zero(output,sizeof(output));
    haria_ccm_context_t ccm;
    memset(&ccm,0xAA,sizeof(ccm));
    ok=ok && (haria_ccm_set_key(&ccm,key,16,3)!=0) && haria_buffer_is_zero(&ccm,sizeof(ccm));
    memset(ciphertext,0xAA,sizeof(ciphertext));
    ok=ok && !haria_ccm_encrypt(&ccm,iv,12,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && haria_buffer_is_zero(ciphertext,sizeof(ciphertext));
    ok=ok && (haria_ccm_set_key(&ccm,key,16,16)==0)
         && haria_ccm_encrypt(&ccm,iv,12,aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && haria_ccm_decrypt(&ccm,iv,12,aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output)
         && (memcmp(output,plaintext,sizeof(plaintext))==0);
    printf("hcrypto aria aead key state: %s\r\n",ok?"ok":"failed");
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool gcm=haria_gcm_kat();
    printf("hcrypto aria-gcm kat %s\r\n",gcm?"ok":"failed");
    bool ccm=haria_ccm_kat();
    printf("hcrypto aria-ccm kat %s\r\n",ccm?"ok":"failed");
    bool negative=haria_negative();
    printf("hcrypto aria negative %s\r\n",negative?"ok":"failed");
    bool state=haria_key_state();
    return (gcm && ccm && negative && state)?0:1;
}
