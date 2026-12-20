/*
 * hbox 单元测试：Camellia-CBC / Camellia-GCM
 * Camellia-GCM向量来源: nettle testsuite/gcm-test.c（camellia128/camellia256）。
 * Camellia-192-GCM向量由独立的GHASH实现结合OpenSSL 3.5.5 Camellia-CTR/ECB生成。
 * Camellia-CBC向量来源: OpenSSL 3.5.5 `enc -camellia-128/192/256-cbc`（-nopad）。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hcamellia_cbc_gcm_hex2bin(const char *hex,uint8_t *out,size_t out_size)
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

static bool hcamellia_buffer_is_zero(const void *buffer,size_t length)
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

static bool hcamellia_cbc_kat(void)
{
    static const struct
    {
        size_t key_length;
        const char *key;
        const char *iv;
        const char *plaintext;
        const char *ciphertext;
    } vectors[]=
    {
        {
            16,"000102030405060708090a0b0c0d0e0f","000102030405060708090a0b0c0d0e0f",
            "00112233445566778899aabbccddeeff","94887caa8b90cd132d9aa972db3e52bb"
        },
        {
            16,"000102030405060708090a0b0c0d0e0f","000102030405060708090a0b0c0d0e0f",
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "2ba15d2ab7c6aaf46ee01321ac049a96c2e9f1f8c4df8cd6d1b6d96e7329a662"
        },
        {
            24,"000102030405060708090a0b0c0d0e0f1011121314151617","000102030405060708090a0b0c0d0e0f",
            "00112233445566778899aabbccddeeff","a0a022e9de176eaaec0bcab1ad5f6e9d"
        },
        {
            24,"000102030405060708090a0b0c0d0e0f1011121314151617","000102030405060708090a0b0c0d0e0f",
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "bd45d53874fc3b96e528f3cec25b4083c5ff32e57838072c2f0c30bba1f0fcd8"
        },
        {
            32,"000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f","000102030405060708090a0b0c0d0e0f",
            "00112233445566778899aabbccddeeff","cd3f05325b834e2bd83510993ca53afb"
        },
        {
            32,"000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f","000102030405060708090a0b0c0d0e0f",
            "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51",
            "153eaa9966a16e08f9133a437e17c74f9e99c3fe63879ddfe94f302a96304ed7"
        }
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        uint8_t key[32],iv[16],iv_copy[16],plaintext[64],expected[64],output[64],decrypted[64];
        size_t key_length=vectors[i].key_length;
        size_t length=strlen(vectors[i].plaintext)/2;
        bool vector_ok=hcamellia_cbc_gcm_hex2bin(vectors[i].key,key,key_length);
        vector_ok=vector_ok && hcamellia_cbc_gcm_hex2bin(vectors[i].iv,iv,sizeof(iv));
        vector_ok=vector_ok && hcamellia_cbc_gcm_hex2bin(vectors[i].plaintext,plaintext,length);
        vector_ok=vector_ok && hcamellia_cbc_gcm_hex2bin(vectors[i].ciphertext,expected,length);
        hcamellia_context_t ctx;
        if(vector_ok)
        {
            vector_ok=hcamellia_set_key(&ctx,key,key_length);
        }
        if(vector_ok)
        {
            memcpy(iv_copy,iv,sizeof(iv_copy));
            memset(output,0,sizeof(output));
            vector_ok=(hcamellia_cbc_encrypt_ex(&ctx,iv,plaintext,output,length,true)==0);
            vector_ok=vector_ok && (memcmp(output,expected,length)==0);
            vector_ok=vector_ok && (memcmp(iv,iv_copy,sizeof(iv))==0);
        }
        if(vector_ok)
        {
            memcpy(iv_copy,iv,sizeof(iv_copy));
            memset(decrypted,0,sizeof(decrypted));
            vector_ok=(hcamellia_cbc_encrypt_ex(&ctx,iv,expected,decrypted,length,false)==0);
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);
            vector_ok=vector_ok && (memcmp(iv,iv_copy,sizeof(iv))==0);
        }
        printf("hcrypto camellia-%u CBC: %s\r\n",(unsigned)(key_length*8),vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }
    return ok;
}

static bool hcamellia_cbc_invalid(void)
{
    uint8_t key[16]= {0};
    uint8_t iv[16]= {0};
    uint8_t input[16]= {0};
    uint8_t output[16];
    hcamellia_context_t ctx;
    bool ok=hcamellia_set_key(&ctx,key,sizeof(key));
    memset(output,0xa5,sizeof(output));
    ok=ok && (hcamellia_cbc_encrypt_ex(&ctx,iv,input,output,15,true)==-1);
    ok=ok && (hcamellia_cbc_encrypt_ex(&ctx,iv,input,output,17,false)==-1);
    ok=ok && (hcamellia_cbc_encrypt_ex(NULL,iv,input,output,16,true)==-1);
    ok=ok && (hcamellia_cbc_encrypt_ex(&ctx,NULL,input,output,16,true)==-1);
    ok=ok && (hcamellia_cbc_encrypt_ex(&ctx,iv,NULL,output,16,true)==-1);
    ok=ok && (hcamellia_cbc_encrypt_ex(&ctx,iv,input,NULL,16,true)==-1);
    ok=ok && (hcamellia_cbc_encrypt_ex(&ctx,iv,NULL,NULL,0,true)==0);
    for(size_t i=0; i<sizeof(output); i++)
    {
        if(output[i]!=0xa5)
        {
            ok=false;
            break;
        }
    }
    printf("hcrypto camellia CBC: invalid argument %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hcamellia_cbc_inplace(void)
{
    static const uint8_t key[16]=
    {
        0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,
        0x08,0x09,0x0a,0x0b,0x0c,0x0d,0x0e,0x0f
    };
    uint8_t iv[16];
    uint8_t plain[64];
    uint8_t cipher[64]= {0};
    uint8_t cipher_ip[64]= {0};
    uint8_t roundtrip[64]= {0};
    uint8_t roundtrip_ip[64]= {0};
    uint8_t iv_ref[16];
    uint8_t iv_ip[16];
    hcamellia_context_t ctx;
    bool ok=(hcamellia_set_key(&ctx,key,sizeof(key))==true);
    for(size_t i=0; i<sizeof(iv); i++)
    {
        iv[i]=(uint8_t)(0x30+i);
    }
    for(size_t i=0; i<sizeof(plain); i++)
    {
        plain[i]=(uint8_t)(i*0x1d+0x51);
    }
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    /* 4块非原地加密作为参考。 */
    ok=ok && (hcamellia_cbc_encrypt_ex(&ctx,iv_ref,plain,cipher,sizeof(plain),true)==0);
    /* 原地加密：out==in，结果必须与非原地逐字节一致。 */
    memcpy(cipher_ip,plain,sizeof(plain));
    ok=ok && (hcamellia_cbc_encrypt_ex(&ctx,iv_ip,cipher_ip,cipher_ip,sizeof(plain),true)==0);
    ok=ok && (memcmp(cipher,cipher_ip,sizeof(cipher))==0);
    ok=ok && (memcmp(iv_ref,iv,sizeof(iv))==0) && (memcmp(iv_ip,iv,sizeof(iv))==0);
    memcpy(iv_ref,iv,sizeof(iv));
    memcpy(iv_ip,iv,sizeof(iv));
    ok=ok && (hcamellia_cbc_encrypt_ex(&ctx,iv_ref,cipher,roundtrip,sizeof(cipher),false)==0);
    /* 原地解密：out==in，第2块起仍须使用正确的密文链接值。 */
    memcpy(roundtrip_ip,cipher,sizeof(cipher));
    ok=ok && (hcamellia_cbc_encrypt_ex(&ctx,iv_ip,roundtrip_ip,roundtrip_ip,sizeof(cipher),false)==0);
    ok=ok && (memcmp(roundtrip_ip,roundtrip,sizeof(roundtrip))==0);
    ok=ok && (memcmp(roundtrip,plain,sizeof(plain))==0);
    ok=ok && (memcmp(roundtrip_ip,plain,sizeof(plain))==0);
    ok=ok && (memcmp(iv_ip,iv,sizeof(iv))==0);
    printf("hcrypto camellia cbc in-place: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hcamellia_gcm_kat(void)
{
    static const struct
    {
        size_t key_length;
        const char *key;
        const char *iv;
        const char *aad;
        const char *plaintext;
        const char *ciphertext;
        const char *tag;
    } vectors[]=
    {
        {
            /* nettle camellia128 test case 1 */
            16,"00000000000000000000000000000000","000000000000000000000000","",
            "","","f5574acc3148dfcb9015200631024df9"
        },
        {
            /* nettle camellia128 test case 3 */
            16,"feffe9928665731c6d6a8f9467308308","cafebabefacedbaddecaf888","",
            "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a72"
            "1c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b391aafd255",
            "d0d94a13b632f337a0cc9955b94fa020c815f903aab12f1efaf2fe9d90f729a6"
            "cccbfa986ef2ff2c33de418d9a2529091cf18fe652c1cfde13f8260614bab815",
            "86e318012dd8329dc9dae6a170f61b24"
        },
        {
            /* nettle camellia128 test case 4 (partial final block) */
            16,"feffe9928665731c6d6a8f9467308308","cafebabefacedbaddecaf888",
            "feedfacedeadbeeffeedfacedeadbeefabaddad2",
            "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a72"
            "1c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
            "d0d94a13b632f337a0cc9955b94fa020c815f903aab12f1efaf2fe9d90f729a6"
            "cccbfa986ef2ff2c33de418d9a2529091cf18fe652c1cfde13f82606",
            "9f458869431576ea6a095456ec6b8101"
        },
        {
            /* nettle camellia128 test case 5 (8-byte IV) */
            16,"feffe9928665731c6d6a8f9467308308","cafebabefacedbad",
            "feedfacedeadbeeffeedfacedeadbeefabaddad2",
            "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a72"
            "1c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
            "28fd7434d5cd424a5353818fc21a982460d20cf632eb1e6c4fbfca17d5abcf6a"
            "52111086162fe9570e7774c7a912aca3dfa10067ddaad40688645bdd",
            "e86f8f2e730c49d536f00fb5225d28b1"
        },
        {
            /* nettle camellia128 test case 6 (60-byte IV) */
            16,"feffe9928665731c6d6a8f9467308308",
            "9313225df88406e555909c5aff5269aa6a7a9538534f7da1e4c303d2a318a728"
            "c3c0c95156809539fcf0e2429a6b525416aedbf5a0de6a57a637b39b",
            "feedfacedeadbeeffeedfacedeadbeefabaddad2",
            "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a72"
            "1c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
            "2e582b8417c93f2ff4f6f7ee3c361e4496e710ee12433baa964987d02f42953e"
            "402e6f4af407fe08cd2f35123696014c34db19128df4056faebcd647",
            "ceae5569b2af8641572622731aed3e53"
        },
        {
            /* nettle camellia256 test case 13 */
            32,"0000000000000000000000000000000000000000000000000000000000000000",
            "000000000000000000000000","","","","9cdb269b5d293bc5db9c55b057d9b591"
        },
        {
            /* nettle camellia256 test case 14 */
            32,"0000000000000000000000000000000000000000000000000000000000000000",
            "000000000000000000000000","",
            "00000000000000000000000000000000","3d4b2cde666761ba5dfb305178e667fb",
            "284b63bb143c40ce100fb4dea6bb617b"
        },
        {
            /* nettle camellia256 test case 15 */
            32,"feffe9928665731c6d6a8f9467308308feffe9928665731c6d6a8f9467308308",
            "cafebabefacedbaddecaf888","",
            "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a72"
            "1c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b391aafd255",
            "ad142c11579dd95e41f3c1f324dabc255864d920f1b65759d8f560d4948d4477"
            "58dfdcf77aa9f62581c7ff572a037f810cb1a9c4b3ca6ed638179b776549e092",
            "c912686270a2b9966415fca3be75c468"
        },
        {
            /* nettle camellia256 test case 16 (partial final block) */
            32,"feffe9928665731c6d6a8f9467308308feffe9928665731c6d6a8f9467308308",
            "cafebabefacedbaddecaf888","feedfacedeadbeeffeedfacedeadbeefabaddad2",
            "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a72"
            "1c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
            "ad142c11579dd95e41f3c1f324dabc255864d920f1b65759d8f560d4948d4477"
            "58dfdcf77aa9f62581c7ff572a037f810cb1a9c4b3ca6ed638179b77",
            "4e4b178d8fe26fdc95e2e7246dd94bec"
        },
        {
            /* nettle camellia256 test case 17 (8-byte IV) */
            32,"feffe9928665731c6d6a8f9467308308feffe9928665731c6d6a8f9467308308",
            "cafebabefacedbad","feedfacedeadbeeffeedfacedeadbeefabaddad2",
            "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a72"
            "1c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
            "6ca95fbb7d16577a9ef2fded94dc85b5d40c629f6bef2c649888e3cbb0ededc7"
            "810c04b12c2983bbbbc482e16e45c9215ae12c15c55f2f4809d06652",
            "e6472b8ebd331bfcc7c0fa63ce094461"
        },
        {
            /* nettle camellia256 test case 18 (60-byte IV) */
            32,"feffe9928665731c6d6a8f9467308308feffe9928665731c6d6a8f9467308308",
            "9313225df88406e555909c5aff5269aa6a7a9538534f7da1e4c303d2a318a728"
            "c3c0c95156809539fcf0e2429a6b525416aedbf5a0de6a57a637b39b",
            "feedfacedeadbeeffeedfacedeadbeefabaddad2",
            "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a72"
            "1c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
            "e0cddd7564d09c4dc522dd65949262bbf9dcdb07421cf67f3032becb7253c284"
            "a16e5bf0f556a308043f53fab9eebb526be7f7ad33d697ac77c67862",
            "5791883f822013f8bd136fc36fb9946b"
        },
        {
            /* OpenSSL 3.5.5 Camellia-192-CTR/ECB + 独立GHASH生成（空AAD） */
            24,"000102030405060708090a0b0c0d0e0f1011121314151617",
            "000102030405060708090a0b","",
            "000102030405060708090a0b0c0d0e0f","0c85b83ff3f30d408ea58af878f15831",
            "7bdc50c4f585bfef446ada8db348649d"
        },
        {
            /* OpenSSL 3.5.5 Camellia-192-CTR/ECB + 独立GHASH生成 */
            24,"000102030405060708090a0b0c0d0e0f1011121314151617",
            "000102030405060708090a0b","000102030405060708090a0b0c0d0e0f",
            "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f",
            "0c85b83ff3f30d408ea58af878f158318fc1467209c088d5ab6d56c146cf7464",
            "291b6d95a1be159711f227ce7957a760"
        }
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        uint8_t key[32],iv[64],aad[64],plaintext[96],ciphertext[96],tag[16];
        uint8_t output[96],computed_tag[16],decrypted[96];
        size_t key_length=vectors[i].key_length;
        size_t iv_length=strlen(vectors[i].iv)/2;
        size_t aad_length=strlen(vectors[i].aad)/2;
        size_t length=strlen(vectors[i].plaintext)/2;
        bool vector_ok=hcamellia_cbc_gcm_hex2bin(vectors[i].key,key,key_length);
        vector_ok=vector_ok && hcamellia_cbc_gcm_hex2bin(vectors[i].iv,iv,sizeof(iv));
        vector_ok=vector_ok && hcamellia_cbc_gcm_hex2bin(vectors[i].aad,aad,sizeof(aad));
        vector_ok=vector_ok && hcamellia_cbc_gcm_hex2bin(vectors[i].plaintext,plaintext,sizeof(plaintext));
        vector_ok=vector_ok && hcamellia_cbc_gcm_hex2bin(vectors[i].ciphertext,ciphertext,length);
        vector_ok=vector_ok && hcamellia_cbc_gcm_hex2bin(vectors[i].tag,tag,sizeof(tag));

        hcamellia_gcm_context_t ctx;
        if(vector_ok)
        {
            vector_ok=(hcamellia_gcm_set_key(&ctx,key,key_length)==0);
        }
        if(vector_ok)
        {
            memset(output,0,sizeof(output));
            memset(computed_tag,0,sizeof(computed_tag));
            vector_ok=hcamellia_gcm_encrypt(&ctx,iv,iv_length,(aad_length>0)?aad:NULL,aad_length,
                                            (length>0)?plaintext:NULL,length,output,computed_tag);
            vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0) && (memcmp(computed_tag,tag,sizeof(tag))==0);
        }
        if(vector_ok)
        {
            memset(decrypted,0xa5,sizeof(decrypted));
            vector_ok=hcamellia_gcm_decrypt(&ctx,iv,iv_length,(aad_length>0)?aad:NULL,aad_length,
                                            (length>0)?ciphertext:NULL,length,tag,decrypted);
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);
        }
        if(vector_ok && (length>0))
        {
            uint8_t bad_tag[16];
            memcpy(bad_tag,tag,sizeof(bad_tag));
            bad_tag[0]^=0x80;
            memset(decrypted,0xa5,sizeof(decrypted));
            vector_ok=!hcamellia_gcm_decrypt(&ctx,iv,iv_length,(aad_length>0)?aad:NULL,aad_length,
                                             ciphertext,length,bad_tag,decrypted);
            for(size_t j=0; j<length; j++)
            {
                if(decrypted[j]!=0)
                {
                    vector_ok=false;
                    break;
                }
            }
        }
        printf("hcrypto camellia-%u GCM #%u: %s\r\n",(unsigned)(key_length*8),(unsigned)i,vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }
    return ok;
}

static bool hcamellia_gcm_lengths(void)
{
    uint8_t key[16];
    uint8_t iv[12];
    uint8_t aad[5];
    uint8_t plaintext[64];
    uint8_t ciphertext[64];
    uint8_t decrypted[64];
    uint8_t tag[16];
    hcamellia_gcm_context_t ctx;
    for(size_t i=0; i<sizeof(key); i++)
    {
        key[i]=(uint8_t)(i*7+1);
    }
    for(size_t i=0; i<sizeof(iv); i++)
    {
        iv[i]=(uint8_t)(i*3+2);
    }
    for(size_t i=0; i<sizeof(aad); i++)
    {
        aad[i]=(uint8_t)(i+0x40);
    }
    for(size_t i=0; i<sizeof(plaintext); i++)
    {
        plaintext[i]=(uint8_t)(i*5+3);
    }
    bool ok=(hcamellia_gcm_set_key(&ctx,key,sizeof(key))==0);
    for(size_t length=0; ok && length<=sizeof(plaintext); length++)
    {
        memset(ciphertext,0,sizeof(ciphertext));
        memset(tag,0,sizeof(tag));
        ok=hcamellia_gcm_encrypt(&ctx,iv,sizeof(iv),aad,sizeof(aad),plaintext,length,ciphertext,tag);
        if(ok)
        {
            memset(decrypted,0,sizeof(decrypted));
            ok=hcamellia_gcm_decrypt(&ctx,iv,sizeof(iv),aad,sizeof(aad),ciphertext,length,tag,decrypted);
        }
        ok=ok && (memcmp(decrypted,plaintext,length)==0);
    }
    printf("hcrypto camellia GCM: lengths %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hcamellia_gcm_key_state(void)
{
    uint8_t key[16],iv[12],aad[8]= {0},plaintext[16],ciphertext[16],tag[16],output[16];
    for(size_t i=0; i<sizeof(key); i++) key[i]=(uint8_t)(i*7+1);
    for(size_t i=0; i<sizeof(iv); i++) iv[i]=(uint8_t)(i*3+2);
    for(size_t i=0; i<sizeof(plaintext); i++) plaintext[i]=(uint8_t)(i*5+3);
    bool ok=true;
    hcamellia_gcm_context_t zero_ctx;
    memset(&zero_ctx,0,sizeof(zero_ctx));
    memset(ciphertext,0xAA,sizeof(ciphertext));
    memset(tag,0xAA,sizeof(tag));
    ok=ok && !hcamellia_gcm_encrypt(&zero_ctx,iv,sizeof(iv),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && hcamellia_buffer_is_zero(ciphertext,sizeof(ciphertext))
         && hcamellia_buffer_is_zero(tag,sizeof(tag));
    memset(output,0xAA,sizeof(output));
    ok=ok && !hcamellia_gcm_decrypt(&zero_ctx,iv,sizeof(iv),aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output)
         && hcamellia_buffer_is_zero(output,sizeof(output));
    hcamellia_gcm_context_t ctx;
    memset(&ctx,0xAA,sizeof(ctx));
    ok=ok && (hcamellia_gcm_set_key(&ctx,key,15)!=0) && hcamellia_buffer_is_zero(&ctx,sizeof(ctx));
    memset(ciphertext,0xAA,sizeof(ciphertext));
    memset(tag,0xAA,sizeof(tag));
    ok=ok && !hcamellia_gcm_encrypt(&ctx,iv,sizeof(iv),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && hcamellia_buffer_is_zero(ciphertext,sizeof(ciphertext))
         && hcamellia_buffer_is_zero(tag,sizeof(tag));
    ok=ok && (hcamellia_gcm_set_key(&ctx,key,sizeof(key))==0)
         && hcamellia_gcm_encrypt(&ctx,iv,sizeof(iv),aad,sizeof(aad),plaintext,sizeof(plaintext),ciphertext,tag)
         && hcamellia_gcm_decrypt(&ctx,iv,sizeof(iv),aad,sizeof(aad),ciphertext,sizeof(ciphertext),tag,output)
         && (memcmp(output,plaintext,sizeof(plaintext))==0);
    printf("hcrypto camellia GCM: key state %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hcamellia_gcm_invalid(void)
{
    uint8_t key[32]= {0};
    uint8_t iv[12]= {0};
    uint8_t data[16]= {0};
    uint8_t output[16];
    uint8_t tag[16]= {0};
    hcamellia_gcm_context_t ctx;
    bool ok=(hcamellia_gcm_set_key(&ctx,key,sizeof(key))==0);
    ok=ok && (hcamellia_gcm_set_key(NULL,key,sizeof(key))==-1);
    /* 非法密钥长度后上下文被清零。 */
    memset(&ctx,0xAA,sizeof(ctx));
    ok=ok && (hcamellia_gcm_set_key(&ctx,key,15)==-1);
    ok=ok && hcamellia_buffer_is_zero(&ctx,sizeof(ctx));
    memset(&ctx,0xAA,sizeof(ctx));
    ok=ok && (hcamellia_gcm_set_key(&ctx,NULL,sizeof(key))==-1);
    ok=ok && hcamellia_buffer_is_zero(&ctx,sizeof(ctx));
    ok=ok && !hcamellia_gcm_encrypt(NULL,iv,sizeof(iv),NULL,0,data,sizeof(data),output,tag);
    ok=ok && !hcamellia_gcm_encrypt(&ctx,NULL,sizeof(iv),NULL,0,data,sizeof(data),output,tag);
    ok=ok && !hcamellia_gcm_encrypt(&ctx,iv,0,NULL,0,data,sizeof(data),output,tag);
    ok=ok && !hcamellia_gcm_encrypt(&ctx,iv,sizeof(iv),NULL,0,data,sizeof(data),output,NULL);
    ok=ok && !hcamellia_gcm_encrypt(&ctx,iv,sizeof(iv),NULL,0,NULL,sizeof(data),output,tag);
    ok=ok && !hcamellia_gcm_encrypt(&ctx,iv,sizeof(iv),NULL,0,data,sizeof(data),NULL,tag);
    ok=ok && !hcamellia_gcm_decrypt(NULL,iv,sizeof(iv),NULL,0,data,sizeof(data),tag,output);
    printf("hcrypto camellia GCM: invalid argument %s\r\n",ok?"ok":"failed");
    return ok;
}

int hcamellia_cbc_gcm_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=hcamellia_cbc_kat();
    ok=ok && hcamellia_cbc_invalid();
    ok=ok && hcamellia_cbc_inplace();
    ok=ok && hcamellia_gcm_kat();
    ok=ok && hcamellia_gcm_lengths();
    ok=ok && hcamellia_gcm_invalid();
    ok=ok && hcamellia_gcm_key_state();
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcamellia_cbc_gcm_test(argc,argv);
}
