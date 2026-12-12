/*
 * hbox 单元测试
 * 本文件参考 test/HBoxTest 中的测试内容，按组件/子组件拆分。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <thread>
#include <chrono>
#include <functional>
#include <string>
#include <random>
#include <vector>
#include "hbox.h"

static bool haes_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool haes_test_modes(void)
{
    enum
    {
        HAES_MODE_CTR,
        HAES_MODE_CFB128,
        HAES_MODE_OFB
    };
    static const struct
    {
        int mode;
        const char *key;
        int bits;
        const char *iv;
        const char *plaintext;
        const char *ciphertext;
        const char *next_iv;
    } vectors[]=
    {
        {
            HAES_MODE_CTR,
            "7691BE035E5020A8AC6E618529F9A0DC",128,
            "00E0017B27777F3F4A1786F000000001",
            "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F20212223",
            "C1CF48A89F2FFDD9CF4652E9EFDB72D74540A42BDE6D7836D59A5CEAAEF3105325B2072F",
            "00e0017b27777f3f4a1786f000000004"
        },
        {
            HAES_MODE_CTR,
            "AE6852F8121067CC4BF7A5765577F39E",128,
            "00000030000000000000000000000001",
            "53696E676C6520626C6F636B206D7367",
            "E4095D4FB7A7B3792D6175A3261311B8",
            "00000030000000000000000000000002"
        },
        {
            HAES_MODE_CTR,
            "000102030405060708090A0B0C0D0E0F",128,
            "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF",
            "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F",
            "3C451D31CA0284246CDEA892025DB51CD6B02924939A4D9577569B79BDD5C666",
            "00000000000000000000000000000001"
        },
        {
            HAES_MODE_CFB128,
            "2B7E151628AED2A6ABF7158809CF4F3C",128,
            "000102030405060708090A0B0C0D0E0F",
            "6BC1BEE22E409F96E93D7E117393172A",
            "3B3FD92EB72DAD20333449F8E83CFB4A",
            NULL
        },
        {
            HAES_MODE_CFB128,
            "2B7E151628AED2A6ABF7158809CF4F3C",128,
            "000102030405060708090A0B0C0D0E0F",
            "6BC1BEE22E409F96E93D7E1173",
            "3B3FD92EB72DAD20333449F8E8",
            NULL
        },
        {
            HAES_MODE_CFB128,
            "603DEB1015CA71BE2B73AEF0857D77811F352C073B6108D72D9810A30914DFF4",256,
            "000102030405060708090A0B0C0D0E0F",
            "6BC1BEE22E409F96E93D7E117393172A",
            "DC7E84BFDA79164B7ECD8486985D3860",
            NULL
        },
        {
            HAES_MODE_OFB,
            "2B7E151628AED2A6ABF7158809CF4F3C",128,
            "000102030405060708090A0B0C0D0E0F",
            "6BC1BEE22E409F96E93D7E117393172A",
            "3B3FD92EB72DAD20333449F8E83CFB4A",
            NULL
        },
        {
            HAES_MODE_OFB,
            "2B7E151628AED2A6ABF7158809CF4F3C",128,
            "000102030405060708090A0B0C0D0E0F",
            "6BC1BEE22E409F96E93D7E1173",
            "3B3FD92EB72DAD20333449F8E8",
            NULL
        },
        {
            HAES_MODE_OFB,
            "603DEB1015CA71BE2B73AEF0857D77811F352C073B6108D72D9810A30914DFF4",256,
            "000102030405060708090A0B0C0D0E0F",
            "6BC1BEE22E409F96E93D7E117393172A",
            "DC7E84BFDA79164B7ECD8486985D3860",
            NULL
        }
    };
    static const char *mode_names[]= {"CTR","CFB128","OFB"};
    bool ok=true;

    for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
    {
        const size_t key_length=(size_t)vectors[i].bits/8;
        const size_t length=strlen(vectors[i].plaintext)/2;
        uint8_t key[32];
        uint8_t iv[16];
        uint8_t plaintext[64];
        uint8_t ciphertext[64];
        uint8_t output[64];
        uint8_t decrypted[64];
        uint8_t work_iv[16];
        uint8_t next_iv[16];

        bool vector_ok=haes_test_hex(vectors[i].key,key,key_length);
        vector_ok=vector_ok && haes_test_hex(vectors[i].iv,iv,sizeof(iv));
        vector_ok=vector_ok && haes_test_hex(vectors[i].plaintext,plaintext,length);
        vector_ok=vector_ok && haes_test_hex(vectors[i].ciphertext,ciphertext,length);

        haes_key_t key_ctx;
        if(vector_ok)
        {
            vector_ok=(haes_set_encrypt_key(key,vectors[i].bits,&key_ctx)==0);
        }

        if(vector_ok && vectors[i].mode==HAES_MODE_CTR)
        {
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(output,0,sizeof(output));
            vector_ok=(haes_ctr_crypt_ex(plaintext,output,length,&key_ctx,work_iv)==0);
            vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);

            memcpy(work_iv,iv,sizeof(work_iv));
            memset(decrypted,0,sizeof(decrypted));
            vector_ok=vector_ok && (haes_ctr_crypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv)==0);
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);

            vector_ok=vector_ok && haes_test_hex(vectors[i].next_iv,next_iv,sizeof(next_iv));
            vector_ok=vector_ok && (memcmp(work_iv,next_iv,sizeof(next_iv))==0);

            if(length>16)
            {
                memcpy(work_iv,iv,sizeof(work_iv));
                memset(output,0,sizeof(output));
                vector_ok=vector_ok && (haes_ctr_crypt_ex(plaintext,output,16,&key_ctx,work_iv)==0);
                vector_ok=vector_ok && (haes_ctr_crypt_ex(plaintext+16,output+16,length-16,&key_ctx,work_iv)==0);
                vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);
            }
        }
        else if(vector_ok)
        {
            size_t num=0;
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(output,0,sizeof(output));
            if(vectors[i].mode==HAES_MODE_CFB128)
            {
                vector_ok=(haes_cfb128_encrypt_ex(plaintext,output,length,&key_ctx,work_iv,&num,true)==0);
            }
            else
            {
                vector_ok=(haes_ofb_encrypt_ex(plaintext,output,length,&key_ctx,work_iv,&num)==0);
            }
            vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);
            vector_ok=vector_ok && (num==(length%HAES_BLOCK_SIZE));

            num=0;
            memcpy(work_iv,iv,sizeof(work_iv));
            memset(decrypted,0,sizeof(decrypted));
            if(vectors[i].mode==HAES_MODE_CFB128)
            {
                vector_ok=vector_ok && (haes_cfb128_encrypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv,&num,false)==0);
            }
            else
            {
                vector_ok=vector_ok && (haes_ofb_encrypt_ex(ciphertext,decrypted,length,&key_ctx,work_iv,&num)==0);
            }
            vector_ok=vector_ok && (memcmp(decrypted,plaintext,length)==0);

            const size_t split=(length>5)?5:length/2;
            if(length>split)
            {
                num=0;
                memcpy(work_iv,iv,sizeof(work_iv));
                memset(output,0,sizeof(output));
                if(vectors[i].mode==HAES_MODE_CFB128)
                {
                    vector_ok=vector_ok && (haes_cfb128_encrypt_ex(plaintext,output,split,&key_ctx,work_iv,&num,true)==0);
                    vector_ok=vector_ok && (haes_cfb128_encrypt_ex(plaintext+split,output+split,length-split,&key_ctx,work_iv,&num,true)==0);
                }
                else
                {
                    vector_ok=vector_ok && (haes_ofb_encrypt_ex(plaintext,output,split,&key_ctx,work_iv,&num)==0);
                    vector_ok=vector_ok && (haes_ofb_encrypt_ex(plaintext+split,output+split,length-split,&key_ctx,work_iv,&num)==0);
                }
                vector_ok=vector_ok && (memcmp(output,ciphertext,length)==0);
                vector_ok=vector_ok && (num==(length%HAES_BLOCK_SIZE));
            }
        }

        printf("hcrypto aes %s: %s\r\n",mode_names[vectors[i].mode],vector_ok?"ok":"failed");
        ok=ok && vector_ok;
    }

    {
        uint8_t key[16]= {0};
        uint8_t iv[16]= {0};
        uint8_t data[16]= {0};
        uint8_t output[16]= {0};
        size_t num=0;
        haes_key_t key_ctx;
        bool argument_ok=(haes_set_encrypt_key(key,128,&key_ctx)==0);
        argument_ok=argument_ok && (haes_ctr_crypt_ex(NULL,output,16,&key_ctx,iv)==-1);
        argument_ok=argument_ok && (haes_ctr_crypt_ex(data,NULL,16,&key_ctx,iv)==-1);
        argument_ok=argument_ok && (haes_ctr_crypt_ex(data,output,16,NULL,iv)==-1);
        argument_ok=argument_ok && (haes_ctr_crypt_ex(data,output,16,&key_ctx,NULL)==-1);
        argument_ok=argument_ok && (haes_cfb128_encrypt_ex(data,output,16,&key_ctx,iv,NULL,true)==-1);
        num=HAES_BLOCK_SIZE;
        argument_ok=argument_ok && (haes_cfb128_encrypt_ex(data,output,16,&key_ctx,iv,&num,true)==-1);
        num=0;
        argument_ok=argument_ok && (haes_cfb128_encrypt_ex(NULL,output,16,&key_ctx,iv,&num,true)==-1);
        argument_ok=argument_ok && (haes_ofb_encrypt_ex(data,output,16,&key_ctx,iv,NULL)==-1);
        num=HAES_BLOCK_SIZE;
        argument_ok=argument_ok && (haes_ofb_encrypt_ex(data,output,16,&key_ctx,iv,&num)==-1);
        printf("hcrypto aes modes: invalid argument %s\r\n",argument_ok?"ok":"failed");
        ok=ok && argument_ok;
    }

    return ok;
}

int haes_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=haes_test_modes();
    {
        uint8_t key[16];
        {
            printf("hcrypto aes key(aes%d):",(int)sizeof(key)*8);
            for(size_t i=0; i<sizeof(key); i++)
            {
                key[i]=rand()%0x100;
                printf("%02X",(int)key[i]);
            }
            printf("\r\n");
        }
        uint8_t data[40];
        {
            printf("hcrypto aes data(aes%d):",(int)sizeof(key)*8);
            for(size_t i=0; i<sizeof(data); i++)
            {
                data[i]=rand()%0x100;
                printf("%02X",(int)data[i]);
            }
            printf("\r\n");
        }
        uint8_t data_encrypt[sizeof(data)+HAES_BLOCK_SIZE]= {0};
        {
            haes_key_t aes_key;
            haes_set_encrypt_key(key,sizeof(key)*8,&aes_key);
            uint8_t inv[HAES_BLOCK_SIZE]= {0};
            haes_cbc_encrypt(data,data_encrypt,sizeof(data),&aes_key,inv,true);
        }
        {
            printf("hcrypto aes data(encrypt):");
            for(size_t i=0; i<sizeof(data_encrypt); i++)
            {
                printf("%02X",(int)data_encrypt[i]);
            }
            printf("\r\n");
        }
        uint8_t data_decrypt[sizeof(data)+HAES_BLOCK_SIZE]= {0};
        {
            haes_key_t aes_key;
            haes_set_decrypt_key(key,sizeof(key)*8,&aes_key);
            uint8_t inv[HAES_BLOCK_SIZE]= {0};
            haes_cbc_encrypt(data_encrypt,data_decrypt,sizeof(data),&aes_key,inv,false);
        }
        {
            printf("hcrypto aes data(decrypt):");
            for(size_t i=0; i<sizeof(data_decrypt); i++)
            {
                printf("%02X",(int)data_decrypt[i]);
            }
            printf("\r\n");
        }
        bool same=(memcmp(data,data_decrypt,sizeof(data))==0);
        printf("hcrypto aes%d %s\r\n",(int)sizeof(key)*8,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        uint8_t key[24];
        {
            printf("hcrypto aes key(aes%d):",(int)sizeof(key)*8);
            for(size_t i=0; i<sizeof(key); i++)
            {
                key[i]=rand()%0x100;
                printf("%02X",(int)key[i]);
            }
            printf("\r\n");
        }
        uint8_t data[40];
        {
            printf("hcrypto aes data(aes%d):",(int)sizeof(key)*8);
            for(size_t i=0; i<sizeof(data); i++)
            {
                data[i]=rand()%0x100;
                printf("%02X",(int)data[i]);
            }
            printf("\r\n");
        }
        uint8_t data_encrypt[sizeof(data)+HAES_BLOCK_SIZE]= {0};
        {
            haes_key_t aes_key;
            haes_set_encrypt_key(key,sizeof(key)*8,&aes_key);
            uint8_t inv[HAES_BLOCK_SIZE]= {0};
            haes_cbc_encrypt(data,data_encrypt,sizeof(data),&aes_key,inv,true);
        }
        {
            printf("hcrypto aes data(encrypt):");
            for(size_t i=0; i<sizeof(data_encrypt); i++)
            {
                printf("%02X",(int)data_encrypt[i]);
            }
            printf("\r\n");
        }
        uint8_t data_decrypt[sizeof(data)+HAES_BLOCK_SIZE]= {0};
        {
            haes_key_t aes_key;
            haes_set_decrypt_key(key,sizeof(key)*8,&aes_key);
            uint8_t inv[HAES_BLOCK_SIZE]= {0};
            haes_cbc_encrypt(data_encrypt,data_decrypt,sizeof(data),&aes_key,inv,false);
        }
        {
            printf("hcrypto aes data(decrypt):");
            for(size_t i=0; i<sizeof(data_decrypt); i++)
            {
                printf("%02X",(int)data_decrypt[i]);
            }
            printf("\r\n");
        }
        bool same=(memcmp(data,data_decrypt,sizeof(data))==0);
        printf("hcrypto aes%d %s\r\n",(int)sizeof(key)*8,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        uint8_t key[32];
        {
            printf("hcrypto aes key(aes%d):",(int)sizeof(key)*8);
            for(size_t i=0; i<sizeof(key); i++)
            {
                key[i]=rand()%0x100;
                printf("%02X",(int)key[i]);
            }
            printf("\r\n");
        }
        uint8_t data[40];
        {
            printf("hcrypto aes data(aes%d):",(int)sizeof(key)*8);
            for(size_t i=0; i<sizeof(data); i++)
            {
                data[i]=rand()%0x100;
                printf("%02X",(int)data[i]);
            }
            printf("\r\n");
        }
        uint8_t data_encrypt[sizeof(data)+HAES_BLOCK_SIZE]= {0};
        {
            haes_key_t aes_key;
            haes_set_encrypt_key(key,sizeof(key)*8,&aes_key);
            uint8_t inv[HAES_BLOCK_SIZE]= {0};
            haes_cbc_encrypt(data,data_encrypt,sizeof(data),&aes_key,inv,true);
        }
        {
            printf("hcrypto aes data(encrypt):");
            for(size_t i=0; i<sizeof(data_encrypt); i++)
            {
                printf("%02X",(int)data_encrypt[i]);
            }
            printf("\r\n");
        }
        uint8_t data_decrypt[sizeof(data)+HAES_BLOCK_SIZE]= {0};
        {
            haes_key_t aes_key;
            haes_set_decrypt_key(key,sizeof(key)*8,&aes_key);
            uint8_t inv[HAES_BLOCK_SIZE]= {0};
            haes_cbc_encrypt(data_encrypt,data_decrypt,sizeof(data),&aes_key,inv,false);
        }
        {
            printf("hcrypto aes data(decrypt):");
            for(size_t i=0; i<sizeof(data_decrypt); i++)
            {
                printf("%02X",(int)data_decrypt[i]);
            }
            printf("\r\n");
        }
        bool same=(memcmp(data,data_decrypt,sizeof(data))==0);
        printf("hcrypto aes%d %s\r\n",(int)sizeof(key)*8,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        struct
        {
            const char *key;
            const char *iv;
            const char *aad;
            const char *plaintext;
            const char *ciphertext;
            const char *tag;
            int bits;
        } vectors[]=
        {
            {
                "00000000000000000000000000000000",
                "000000000000000000000000",
                "",
                "",
                "",
                "58e2fccefa7e3061367f1d57a4e7455a",
                128
            },
            {
                "00000000000000000000000000000000",
                "000000000000000000000000",
                "",
                "00000000000000000000000000000000",
                "0388dace60b6a392f328c2b971b2fe78",
                "ab6e47d42cec13bdf53a67b21257bddf",
                128
            },
            {
                "feffe9928665731c6d6a8f9467308308",
                "cafebabefacedbaddecaf888",
                "feedfacedeadbeeffeedfacedeadbeefabaddad2",
                "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
                "42831ec2217774244b7221b784d0d49ce3aa212f2c02a4e035c17e2329aca12e21d514b25466931c7d8f6a5aac84aa051ba30b396a0aac973d58e091",
                "5bc94fbc3221a5db94fae95ae7121a47",
                128
            },
            {
                "feffe9928665731c6d6a8f9467308308feffe9928665731c6d6a8f9467308308",
                "cafebabefacedbaddecaf888",
                "feedfacedeadbeeffeedfacedeadbeefabaddad2",
                "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
                "522dc1f099567d07f47f37a32a84427d643a8cdcbfe5c0c97598a2bd2555d1aa8cb08e48590dbb3da7b08b1056828838c5f61e6393ba7a0abcc9f662",
                "76fc6ece0f4e1768cddf8853bb2d551b",
                256
            },
            {
                "feffe9928665731c6d6a8f9467308308",
                "cafebabefacedbad",
                "feedfacedeadbeeffeedfacedeadbeefabaddad2",
                "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
                "61353b4c2806934a777ff51fa22a4755699b2a714fcdc6f83766e5f97b6c742373806900e49f24b22b097544d4896b424989b5e1ebac0f07c23f4598",
                "3612d2e79e3b0785561be14aaca2fccb",
                128
            },
            {
                "feffe9928665731c6d6a8f9467308308",
                "9313225df88406e555909c5aff5269aa6a7a9538534f7da1e4c303d2a318a728c3c0c95156809539fcf0e2429a6b525416aedbf5a0de6a57a637b39b",
                "feedfacedeadbeeffeedfacedeadbeefabaddad2",
                "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
                "8ce24998625615b603a033aca13fb894be9112a5c3a211a8ba262a3cca7e2ca701e4a9a4fba43c90ccdcb281d48c7c6fd62875d2aca417034c34aee5",
                "619cc5aefffe0bfa462af43c1699d050",
                128
            },
            {
                "1672c3537afa82004c6b8a46f6f0d026",
                "05",
                "",
                "",
                "",
                "8e2ad721f9455f74d8b53d3141f27e8e",
                128
            },
            {
                "feffe9928665731c6d6a8f9467308308feffe9928665731c",
                "cafebabefacedbad",
                "feedfacedeadbeeffeedfacedeadbeefabaddad2",
                "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
                "0f10f599ae14a154ed24b36e25324db8c566632ef2bbb34f8347280fc4507057fddc29df9a471f75c66541d4d4dad1c9e93a19a58e8b473fa0f062f7",
                "65dcc57fcf623a24094fcca40d3533f8",
                192
            },
            {
                "feffe9928665731c6d6a8f9467308308feffe9928665731c",
                "9313225df88406e555909c5aff5269aa6a7a9538534f7da1e4c303d2a318a728c3c0c95156809539fcf0e2429a6b525416aedbf5a0de6a57a637b39b",
                "feedfacedeadbeeffeedfacedeadbeefabaddad2",
                "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
                "d27e88681ce3243c4830165a8fdcf9ff1de9a1d8e6b447ef6ef7b79828666e4581e79012af34ddd9e2f037589b292db3e67c036745fa22e7e9b7373b",
                "dcf566ff291c25bbb8568fc3d376a6d9",
                192
            },
            {
                "d49dfb35287db0b4bce518412c4e84229a9bf8461e11e8a9",
                "0b",
                "",
                "",
                "",
                "b1ecd3e6f27346c47e7fff898a418a0f",
                192
            },
            {
                "feffe9928665731c6d6a8f9467308308feffe9928665731c6d6a8f9467308308",
                "cafebabefacedbad",
                "feedfacedeadbeeffeedfacedeadbeefabaddad2",
                "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
                "c3762df1ca787d32ae47c13bf19844cbaf1ae14d0b976afac52ff7d79bba9de0feb582d33934a4f0954cc2363bc73f7862ac430e64abe499f47c9b1f",
                "3a337dbf46a792c45e454913fe2ea8f2",
                256
            },
            {
                "feffe9928665731c6d6a8f9467308308feffe9928665731c6d6a8f9467308308",
                "9313225df88406e555909c5aff5269aa6a7a9538534f7da1e4c303d2a318a728c3c0c95156809539fcf0e2429a6b525416aedbf5a0de6a57a637b39b",
                "feedfacedeadbeeffeedfacedeadbeefabaddad2",
                "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39",
                "5a8def2f0c9e53f1f75d7853659e2a20eeb2b22aafde6419a058ab4f6f746bf40fc0c3b780f244452da3ebf1c5d82cdea2418997200ef82e44ae7e3f",
                "a44a8266ee1c8eb0c8b5d4cf5ae9f19a",
                256
            },
            {
                "a70f2f3c96b952b2d177fce5d5edac7c939259ebd3ff7354df3d86100f0be5ac",
                "69",
                "",
                "",
                "",
                "2d484f834a313bf3f9a25f0a7604a869",
                256
            }
        };
        bool gcm_ok=true;
        for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
        {
            uint8_t key[32];
            uint8_t iv[80];
            uint8_t aad[32];
            uint8_t plaintext[80];
            uint8_t ciphertext[80];
            uint8_t expected_tag[16];
            uint8_t computed_tag[16];
            uint8_t output[80];
            size_t key_length=(size_t)vectors[i].bits/8;
            size_t iv_length=strlen(vectors[i].iv)/2;
            size_t aad_length=strlen(vectors[i].aad)/2;
            size_t plaintext_length=strlen(vectors[i].plaintext)/2;
            size_t ciphertext_length=strlen(vectors[i].ciphertext)/2;
            gcm_ok=gcm_ok && haes_test_hex(vectors[i].key,key,key_length);
            gcm_ok=gcm_ok && haes_test_hex(vectors[i].iv,iv,iv_length);
            gcm_ok=gcm_ok && haes_test_hex(vectors[i].aad,aad,aad_length);
            gcm_ok=gcm_ok && haes_test_hex(vectors[i].plaintext,plaintext,plaintext_length);
            gcm_ok=gcm_ok && haes_test_hex(vectors[i].ciphertext,ciphertext,ciphertext_length);
            gcm_ok=gcm_ok && haes_test_hex(vectors[i].tag,expected_tag,sizeof(expected_tag));
            haes_gcm_context_t context;
            gcm_ok=gcm_ok && (haes_gcm_set_key(&context,key,vectors[i].bits)==0);
            memset(output,0,sizeof(output));
            gcm_ok=gcm_ok && haes_gcm_encrypt(&context,iv,iv_length,aad,aad_length,plaintext,plaintext_length,output,computed_tag);
            gcm_ok=gcm_ok && (memcmp(output,ciphertext,ciphertext_length)==0);
            gcm_ok=gcm_ok && (memcmp(computed_tag,expected_tag,sizeof(expected_tag))==0);
            memset(output,0,sizeof(output));
            gcm_ok=gcm_ok && haes_gcm_decrypt(&context,iv,iv_length,aad,aad_length,ciphertext,ciphertext_length,expected_tag,output);
            gcm_ok=gcm_ok && (memcmp(output,plaintext,plaintext_length)==0);
        }
        printf("hcrypto aes-gcm %s\r\n",gcm_ok?"ok":"failed");
        if(!gcm_ok)
        {
            ok=false;
        }
    }

    return ok?0:1;

}

int main(int argc,const char *argv[])
{
    return haes_test(argc,argv);
}
