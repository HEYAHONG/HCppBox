/*
 * hbox 单元测试：AES-CBC-HMAC（TLS MAC-then-Encrypt / Encrypt-then-MAC）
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

struct haes_cbc_hmac_vector
{
    haes_cbc_hmac_hash_t hash;
    bool encrypt_then_mac;
    const char *key;
    const char *mac_key;
    const char *iv;
    const char *header;
    const char *plaintext;
    const char *record;
};

static bool haes_cbc_hmac_kat(void)
{
    static const struct haes_cbc_hmac_vector vectors[]=
    {
        {
            HAES_CBC_HMAC_SHA256,false,
            "000102030405060708090A0B0C0D0E0F","101112131415161718191A1B1C1D1E1F",
            "202122232425262728292A2B2C2D2E2F","1703030011",
            "544c532043424320484d41432074657374",
            "202122232425262728292a2b2c2d2e2fe6af9e90db53d4f64719f46576913d44c03064141f92e3c0960a09c4c6457c8acdbcc01ad1044a5bee5a3a6021204f367f5f03d5839cca089d5de6c8264ab856"
        },
        {
            HAES_CBC_HMAC_SHA1,false,
            "000102030405060708090A0B0C0D0E0F","101112131415161718191A1B1C1D1E1F",
            "202122232425262728292A2B2C2D2E2F","1703030011",
            "544c532043424320484d41432074657374",
            "202122232425262728292a2b2c2d2e2fe6af9e90db53d4f64719f46576913d440912a66c0f929b9eb2e38954529977ad60a711b8994dde62ae3e109b21526058"
        },
        {
            HAES_CBC_HMAC_SHA1,true,
            "000102030405060708090A0B0C0D0E0F","101112131415161718191A1B1C1D1E1F",
            "202122232425262728292A2B2C2D2E2F","1703030030",
            "544c532043424320484d41432074657374",
            "202122232425262728292a2b2c2d2e2fe6af9e90db53d4f64719f46576913d4489c4a8b587b2813b14c9f087b72fa68fb04d9153ef5e957634bfd08f62a490e2041bfa2b"
        },
        {
            HAES_CBC_HMAC_SHA256,true,
            "000102030405060708090A0B0C0D0E0F","101112131415161718191A1B1C1D1E1F",
            "202122232425262728292A2B2C2D2E2F","1703030030",
            "544c532043424320484d41432074657374",
            "202122232425262728292a2b2c2d2e2fe6af9e90db53d4f64719f46576913d4489c4a8b587b2813b14c9f087b72fa68fddcc79421cddf1df4c7afb7b23a689d4037e7e7d8eb15c2f165f65842101dfa7"
        }
    };
    bool ok=true;
    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        uint8_t key[16],mac_key[16],iv[16],header[5],plaintext[48],record[128];
        uint8_t output[128];
        size_t plaintext_length=strlen(vectors[i].plaintext)/2;
        size_t record_length=strlen(vectors[i].record)/2;
        size_t output_length=0;
        if(!hcrypto_hex2bin(vectors[i].key,key,sizeof(key))
                || !hcrypto_hex2bin(vectors[i].mac_key,mac_key,sizeof(mac_key))
                || !hcrypto_hex2bin(vectors[i].iv,iv,sizeof(iv))
                || !hcrypto_hex2bin(vectors[i].header,header,sizeof(header))
                || !hcrypto_hex2bin(vectors[i].plaintext,plaintext,sizeof(plaintext))
                || !hcrypto_hex2bin(vectors[i].record,record,sizeof(record)))
        {
            ok=false;
            continue;
        }
        haes_cbc_hmac_context_t context;
        int result;
        if(vectors[i].hash==HAES_CBC_HMAC_SHA1)
        {
            result=haes_cbc_hmac_sha1_set_key(&context,key,128,mac_key,sizeof(mac_key));
        }
        else
        {
            result=haes_cbc_hmac_sha256_set_key(&context,key,128,mac_key,sizeof(mac_key));
        }
        ok=ok && (result==0);
        haes_cbc_hmac_set_encrypt_then_mac(&context,vectors[i].encrypt_then_mac);
        memset(output,0,sizeof(output));
        ok=ok && haes_cbc_hmac_encrypt(&context,iv,0x0001020304050607ULL,header,plaintext,plaintext_length,output,&output_length,sizeof(output));
        ok=ok && (output_length==record_length);
        ok=ok && (memcmp(output,record,record_length)==0);
        memset(output,0,sizeof(output));
        ok=ok && haes_cbc_hmac_decrypt(&context,record,record_length,0x0001020304050607ULL,header,output,&output_length,sizeof(output));
        ok=ok && (output_length==plaintext_length);
        ok=ok && (memcmp(output,plaintext,plaintext_length)==0);
    }
    return ok;
}

static bool haes_cbc_hmac_negative(void)
{
    uint8_t key[16],mac_key[16],iv[16],header[5],plaintext[32],record[96],output[96];
    bool ok=true;
    size_t record_length=0,output_length=0;
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B0C0D0E0F",key,sizeof(key));
    ok=ok && hcrypto_hex2bin("101112131415161718191A1B1C1D1E1F",mac_key,sizeof(mac_key));
    ok=ok && hcrypto_hex2bin("202122232425262728292A2B2C2D2E2F",iv,sizeof(iv));
    ok=ok && hcrypto_hex2bin("1703030011",header,sizeof(header));
    ok=ok && hcrypto_hex2bin("544c532043424320484d41432074657374",plaintext,sizeof(plaintext));
    haes_cbc_hmac_context_t context;
    ok=ok && (haes_cbc_hmac_sha256_set_key(&context,key,128,mac_key,sizeof(mac_key))==0);
    ok=ok && haes_cbc_hmac_encrypt(&context,iv,7,header,plaintext,16,record,&record_length,sizeof(record));

    uint8_t bad[96];
    memcpy(bad,record,record_length);
    bad[record_length-1]^=0x01;
    ok=ok && !haes_cbc_hmac_decrypt(&context,bad,record_length,7,header,output,&output_length,sizeof(output));
    memcpy(bad,record,record_length);
    bad[0]^=0x01;
    ok=ok && !haes_cbc_hmac_decrypt(&context,bad,record_length,7,header,output,&output_length,sizeof(output));
    ok=ok && !haes_cbc_hmac_decrypt(&context,record,record_length,8,header,output,&output_length,sizeof(output));
    ok=ok && !haes_cbc_hmac_decrypt(&context,record,record_length-1,7,header,output,&output_length,sizeof(output));

    /* 输出缓冲区不足必须拒绝 */
    ok=ok && !haes_cbc_hmac_encrypt(&context,iv,7,header,plaintext,16,record,&record_length,16);
    ok=ok && !haes_cbc_hmac_decrypt(&context,record,record_length,7,header,output,&output_length,8);

    /* 错误参数 */
    ok=ok && !haes_cbc_hmac_encrypt(NULL,iv,7,header,plaintext,16,record,&record_length,sizeof(record));
    ok=ok && !haes_cbc_hmac_encrypt(&context,NULL,7,header,plaintext,16,record,&record_length,sizeof(record));
    ok=ok && (haes_cbc_hmac_sha1_set_key(&context,key,100,mac_key,sizeof(mac_key))!=0);
    ok=ok && (haes_cbc_hmac_sha1_set_key(&context,key,128,mac_key,0)!=0);

    /* 任意长度回原文（MtE与EtM） */
    for(int etm=0; etm<=1; etm++)
    {
        ok=ok && (haes_cbc_hmac_sha256_set_key(&context,key,128,mac_key,sizeof(mac_key))==0);
        haes_cbc_hmac_set_encrypt_then_mac(&context,etm!=0);
        for(size_t length=0; length<=48; length++)
        {
            uint8_t local_plaintext[48],local_record[160],local_output[96];
            size_t local_record_length=0;
            size_t local_output_length=0;
            for(size_t i=0; i<length; i++)
            {
                local_plaintext[i]=(uint8_t)(i*17+9);
            }
            ok=ok && haes_cbc_hmac_encrypt(&context,iv,0x0102030405060708ULL,header,length?local_plaintext:NULL,length,local_record,&local_record_length,sizeof(local_record));
            ok=ok && haes_cbc_hmac_decrypt(&context,local_record,local_record_length,0x0102030405060708ULL,header,local_output,&local_output_length,sizeof(local_output));
            ok=ok && (local_output_length==length);
            for(size_t i=0; i<length; i++)
            {
                ok=ok && (local_output[i]==(uint8_t)(i*17+9));
            }
        }
    }
    return ok;
}


/*
 * AES-128/192/256-CBC-HMAC-SHA512-ETM 固定记录向量。
 * 向量来源: TLS1.2 EtM 语义,由OpenSSL(3.5.5)原语生成
 * (record = explicit_iv||AES-CBC(plaintext||padding)||HMAC-SHA512(seq||header||explicit_iv||ciphertext))。
 */
static bool haes_cbc_hmac_sha512_kat(void)
{
    static const struct
    {
        int bits;
        const char *key;
        const char *record;
    } vectors[]=
    {
        {
            128,"0104070a0d101316191c1f2225282b2e",
            "020d18232e39444f5a65707b86919ca7799d666e459dad9528498cadcd3431d0df778de3847e295b47b42ab6e69bc96cb6bd8c71b691a20aa8ae883168d62156920525fe91791e2b1a45edadb5eafcb07f7209a2d33bd6b237f55c15b3b51ddaa9c042385556a6ce73b6f91098019ffd6d0f22376bf07802d95f2f7722549947"
        },
        {
            192,"0104070a0d101316191c1f2225282b2e3134373a3d404346",
            "020d18232e39444f5a65707b86919ca7e5a387e7a02f9268cc91125519c49e2627a33b4f10b184501f014c24dbf19b7ddfaa886497bda7e35c59c24284f9298493bbfa789743f9fc68c2d1547d07c6189eb1ad27f81e0db7f925d6fb9c2623e6411170290a02bcd6db3fbd2d8c5c26debdea790c6b15736736477be5ada9126a"
        },
        {
            256,"0104070a0d101316191c1f2225282b2e3134373a3d404346494c4f5255585b5e",
            "020d18232e39444f5a65707b86919ca7fe8f9052f323d454f70ba4afd69aaeecb87203fbda1f1fa5167b4e2c983d919445f80061218bbe50287c6ccc9d3d7b972ab6b5cde3b9d0dceb8fb221fa42d4e8150120d68224626dd77dc5c0d3657d55c27eea3bae8f9c110dc346a742608c4d9909cdb1e23b8376b00a9f3b8d206de5"
        }
    };
    static const char mac_key_hex[]="070c11161b20252a2f34393e43484d52575c61666b70757a7f84898e93989da2a7acb1b6bbc0c5cacfd4d9dee3e8edf2f7fc01060b10151a1f24292e33383d42";
    static const char iv_hex[]="020d18232e39444f5a65707b86919ca7";
    static const char header_hex[]="1703030040";
    static const char plaintext_hex[]="091a2b3c4d5e6f8091a2b3c4d5e6f708192a3b4c5d6e7f90a1b2c3d4e5f60718293a4b5c6d";
    uint8_t mac_key[64],iv[16],header[5],plaintext[48];
    bool ok=hcrypto_hex2bin(mac_key_hex,mac_key,sizeof(mac_key))
            && hcrypto_hex2bin(iv_hex,iv,sizeof(iv))
            && hcrypto_hex2bin(header_hex,header,sizeof(header))
            && hcrypto_hex2bin(plaintext_hex,plaintext,sizeof(plaintext));
    size_t plaintext_length=strlen(plaintext_hex)/2;
    for(size_t i=0; ok && i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        uint8_t key[32],record[192],output[192];
        size_t record_length=strlen(vectors[i].record)/2;
        size_t output_length=0;
        haes_cbc_hmac_context_t context;
        ok=hcrypto_hex2bin(vectors[i].key,key,sizeof(key))
           && (haes_cbc_hmac_sha512_set_key(&context,key,vectors[i].bits,mac_key,sizeof(mac_key))==0)
           && hcrypto_hex2bin(vectors[i].record,record,sizeof(record));
        if(!ok)
        {
            break;
        }
        /*
         * SHA512变体仅EtM: 尝试关闭EtM仍应保持EtM。
         */
        haes_cbc_hmac_set_encrypt_then_mac(&context,false);
        ok=haes_cbc_hmac_encrypt(&context,iv,0x0102030405060708ULL,header,plaintext,plaintext_length,output,&output_length,sizeof(output))
           && (output_length==record_length)
           && (memcmp(output,record,record_length)==0);
        if(!ok)
        {
            break;
        }
        memset(output,0,sizeof(output));
        ok=haes_cbc_hmac_decrypt(&context,record,record_length,0x0102030405060708ULL,header,output,&output_length,sizeof(output))
           && (output_length==plaintext_length)
           && (memcmp(output,plaintext,plaintext_length)==0);
    }
    if(!ok)
    {
        return false;
    }

    /*
     * 篡改密文、MAC、序号、头部与长度必须失败。
     */
    {
        uint8_t key[16],record[128],output[128],bad[128];
        haes_cbc_hmac_context_t context;
        size_t record_length=strlen(vectors[0].record)/2;
        size_t output_length=0;
        ok=hcrypto_hex2bin(vectors[0].key,key,sizeof(key))
           && hcrypto_hex2bin(vectors[0].record,record,sizeof(record))
           && (haes_cbc_hmac_sha512_set_key(&context,key,128,mac_key,sizeof(mac_key))==0);
        memcpy(bad,record,record_length);
        bad[16]^=0x01;
        ok=ok && !haes_cbc_hmac_decrypt(&context,bad,record_length,0x0102030405060708ULL,header,output,&output_length,sizeof(output));
        memcpy(bad,record,record_length);
        bad[record_length-1]^=0x01;
        ok=ok && !haes_cbc_hmac_decrypt(&context,bad,record_length,0x0102030405060708ULL,header,output,&output_length,sizeof(output));
        memcpy(bad,record,record_length);
        bad[0]^=0x01;
        ok=ok && !haes_cbc_hmac_decrypt(&context,bad,record_length,0x0102030405060708ULL,header,output,&output_length,sizeof(output));
        ok=ok && !haes_cbc_hmac_decrypt(&context,record,record_length,0x0102030405060709ULL,header,output,&output_length,sizeof(output));
        {
            uint8_t wrong_header[5];
            memcpy(wrong_header,header,sizeof(wrong_header));
            wrong_header[4]^=0x01;
            ok=ok && !haes_cbc_hmac_decrypt(&context,record,record_length,0x0102030405060708ULL,wrong_header,output,&output_length,sizeof(output));
        }
        ok=ok && !haes_cbc_hmac_decrypt(&context,record,record_length-1,0x0102030405060708ULL,header,output,&output_length,sizeof(output));
        ok=ok && !haes_cbc_hmac_decrypt(&context,record,record_length,0x0102030405060708ULL,header,output,&output_length,47);
    }
    if(!ok)
    {
        return false;
    }

    /*
     * 任意长度往返(0~62)。
     */
    {
        uint8_t key[32],iv[16],record[256],output[256],plain[64];
        haes_cbc_hmac_context_t context;
        ok=hcrypto_hex2bin(vectors[2].key,key,sizeof(key))
           && hcrypto_hex2bin(iv_hex,iv,sizeof(iv))
           && (haes_cbc_hmac_sha512_set_key(&context,key,256,mac_key,sizeof(mac_key))==0);
        for(size_t length=0; ok && length<=62; length++)
        {
            size_t record_length=0,output_length=0;
            for(size_t i=0; i<length; i++)
            {
                plain[i]=(uint8_t)(i*17+9);
            }
            ok=haes_cbc_hmac_encrypt(&context,iv,length,header,length>0?plain:NULL,length,record,&record_length,sizeof(record))
               && (record_length==(16+((length/16)+1)*16+HAES_CBC_HMAC_SHA512_SIZE))
               && haes_cbc_hmac_decrypt(&context,record,record_length,length,header,output,&output_length,sizeof(output))
               && (output_length==length)
               && (memcmp(output,plain,length)==0);
        }
    }

    /*
     * 参数检查。
     */
    {
        uint8_t key[32],short_mac_key[63],iv[16],plain[16],record[128],output[128];
        haes_cbc_hmac_context_t context;
        size_t record_length=0,output_length=0;
        memset(short_mac_key,0,sizeof(short_mac_key));
        memset(plain,0,sizeof(plain));
        ok=ok && (haes_cbc_hmac_sha512_set_key(NULL,key,128,mac_key,sizeof(mac_key))!=0)
           && (haes_cbc_hmac_sha512_set_key(&context,NULL,128,mac_key,sizeof(mac_key))!=0)
           && (haes_cbc_hmac_sha512_set_key(&context,key,100,mac_key,sizeof(mac_key))!=0)
           && (haes_cbc_hmac_sha512_set_key(&context,key,128,NULL,sizeof(mac_key))!=0)
           && (haes_cbc_hmac_sha512_set_key(&context,key,128,short_mac_key,0)!=0)
           && (haes_cbc_hmac_sha512_set_key(&context,key,128,mac_key,sizeof(mac_key))==0)
           && !haes_cbc_hmac_encrypt(&context,iv,0,header,NULL,1,record,&record_length,sizeof(record))
           && !haes_cbc_hmac_encrypt(&context,iv,0,header,plain,16,record,&record_length,16)
           && !haes_cbc_hmac_decrypt(&context,record,0,0,header,output,&output_length,sizeof(output))
           && !haes_cbc_hmac_encrypt(NULL,iv,0,header,plain,16,record,&record_length,sizeof(record))
           && !haes_cbc_hmac_decrypt(&context,NULL,0,0,header,output,&output_length,sizeof(output));
    }
    return ok;
}

/*
 * 构造MAC-then-Encrypt记录: 用给定数据与填充字节生成合法MAC并加密，
 * 用于测试填充检查路径(填充本身可能非法，但MAC按内容计算正确)。
 */
static bool haes_cbc_hmac_test_mac(const haes_cbc_hmac_context_t *context,const uint64_t seq,const uint8_t header[HAES_CBC_HMAC_TLS_HEADER_SIZE],const uint8_t *data,const size_t length,uint8_t *mac)
{
    uint8_t seq_bytes[8];
    for(size_t i=0; i<8; i++)
    {
        seq_bytes[7-i]=(uint8_t)(seq>>(i*8));
    }
    if(context->hash==HAES_CBC_HMAC_SHA1)
    {
        hhmac_sha1_context_t hmac;
        if((hhmac_sha1_starts(&hmac,context->mac_key,context->mac_key_length)!=0)
                || (hhmac_sha1_update(&hmac,seq_bytes,sizeof(seq_bytes))!=0)
                || (hhmac_sha1_update(&hmac,header,HAES_CBC_HMAC_TLS_HEADER_SIZE)!=0)
                || ((length>0) && (hhmac_sha1_update(&hmac,data,length)!=0))
                || (hhmac_sha1_finish(&hmac)!=0))
        {
            return false;
        }
        memcpy(mac,hmac.hash_result,HAES_CBC_HMAC_SHA1_SIZE);
        return true;
    }
    hhmac_sha2_sha256_context_t hmac;
    if((hhmac_sha2_sha256_starts(&hmac,context->mac_key,context->mac_key_length)!=0)
            || (hhmac_sha2_sha256_update(&hmac,seq_bytes,sizeof(seq_bytes))!=0)
            || (hhmac_sha2_sha256_update(&hmac,header,HAES_CBC_HMAC_TLS_HEADER_SIZE)!=0)
            || ((length>0) && (hhmac_sha2_sha256_update(&hmac,data,length)!=0))
            || (hhmac_sha2_sha256_finish(&hmac)!=0))
    {
        return false;
    }
    memcpy(mac,hmac.hash_result,HAES_CBC_HMAC_SHA256_SIZE);
    return true;
}

static bool haes_cbc_hmac_test_craft(const haes_cbc_hmac_context_t *context,const uint8_t iv[HAES_BLOCK_SIZE],const uint64_t seq,const uint8_t header[HAES_CBC_HMAC_TLS_HEADER_SIZE],const uint8_t *data,const size_t length,const uint8_t *padding,const size_t padding_length,uint8_t *record,size_t *record_length)
{
    uint8_t payload[256];
    uint8_t mac[HAES_CBC_HMAC_MAX_MAC_KEY_SIZE];
    const size_t payload_length=length+context->mac_size+padding_length;
    if((payload_length%HAES_BLOCK_SIZE)!=0 || payload_length>sizeof(payload))
    {
        return false;
    }
    if(!haes_cbc_hmac_test_mac(context,seq,header,data,length,mac))
    {
        return false;
    }
    if(length>0)
    {
        memcpy(payload,data,length);
    }
    memcpy(payload+length,mac,context->mac_size);
    if(padding_length>0)
    {
        memcpy(payload+length+context->mac_size,padding,padding_length);
    }
    memcpy(record,iv,HAES_BLOCK_SIZE);
    uint8_t chain[HAES_BLOCK_SIZE];
    memcpy(chain,iv,HAES_BLOCK_SIZE);
    haes_cbc_encrypt(payload,record+HAES_BLOCK_SIZE,payload_length,&context->enc_key,chain,true);
    *record_length=HAES_BLOCK_SIZE+payload_length;
    return true;
}

/*
 * MAC-then-Encrypt填充检查: 合法填充必须成功，多种非法填充(0x00/0xFF/超长/
 * 长度不匹配)必须统一失败并清零输出，不能因填充内容不同而出现不同行为。
 */
static bool haes_cbc_hmac_unpad(void)
{
    uint8_t key[16],mac_key[16],iv[16],header[5],plaintext[16],record[128],output[128];
    bool ok=true;
    size_t record_length=0,output_length=0;
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B0C0D0E0F",key,sizeof(key));
    ok=ok && hcrypto_hex2bin("101112131415161718191A1B1C1D1E1F",mac_key,sizeof(mac_key));
    ok=ok && hcrypto_hex2bin("202122232425262728292A2B2C2D2E2F",iv,sizeof(iv));
    ok=ok && hcrypto_hex2bin("1703030021",header,sizeof(header));
    for(size_t i=0; i<sizeof(plaintext); i++)
    {
        plaintext[i]=(uint8_t)(0xA0+i);
    }
    haes_cbc_hmac_context_t context;
    ok=ok && (haes_cbc_hmac_sha256_set_key(&context,key,128,mac_key,sizeof(mac_key))==0);
    if(!ok)
    {
        return false;
    }
    /* 合法: 16字节数据 + 16字节填充 >= 0x0F */
    {
        uint8_t padding[16];
        memset(padding,0x0F,sizeof(padding));
        ok=ok && haes_cbc_hmac_test_craft(&context,iv,9,header,plaintext,sizeof(plaintext),padding,sizeof(padding),record,&record_length);
        output_length=0;
        bool decrypt_ok=haes_cbc_hmac_decrypt(&context,record,record_length,9,header,output,&output_length,sizeof(output));
        ok=ok && decrypt_ok && (output_length==sizeof(plaintext))
           && (memcmp(output,plaintext,sizeof(plaintext))==0);
        printf("hcrypto aes-cbc-hmac unpad valid: %s\r\n",(decrypt_ok && output_length==sizeof(plaintext))?"ok":"failed");
    }
    /* 合法: 0x00作为单字节填充(数据15字节) */
    {
        uint8_t padding[1]= {0x00};
        output_length=0;
        ok=ok && haes_cbc_hmac_test_craft(&context,iv,9,header,plaintext,sizeof(plaintext)-1,padding,sizeof(padding),record,&record_length);
        bool decrypt_ok=haes_cbc_hmac_decrypt(&context,record,record_length,9,header,output,&output_length,sizeof(output));
        ok=ok && decrypt_ok && (output_length==sizeof(plaintext)-1)
           && (memcmp(output,plaintext,sizeof(plaintext)-1)==0);
        printf("hcrypto aes-cbc-hmac unpad zero: %s\r\n",(decrypt_ok && output_length==sizeof(plaintext)-1)?"ok":"failed");
    }
    /*
     * 非法填充: 0xFF(超出长度)、长度不匹配(含0x00字节)、超长填充长度。
     * 每种情况都必须失败且输出被清零。
     */
    {
        uint8_t padding_ff[1]= {0xFF};
        uint8_t padding_mixed[5]= {0x04,0x00,0x04,0x04,0x04};
        uint8_t padding_zero[16];
        memset(padding_zero,0x00,sizeof(padding_zero));
        struct
        {
            const uint8_t *padding;
            size_t padding_length;
            size_t data_length;
            const char *name;
        } cases[]=
        {
            {padding_ff,sizeof(padding_ff),sizeof(plaintext)-1,"0xff"},
            {padding_mixed,sizeof(padding_mixed),sizeof(plaintext)-5,"mixed"},
            {padding_zero,sizeof(padding_zero),0,"zero-block"}
        };
        for(size_t i=0; i<sizeof(cases)/sizeof(cases[0]); i++)
        {
            memset(output,0xA5,sizeof(output));
            output_length=0xFFFF;
            bool crafted=haes_cbc_hmac_test_craft(&context,iv,9,header,cases[i].data_length>0?plaintext:NULL,cases[i].data_length,cases[i].padding,cases[i].padding_length,record,&record_length);
            bool rejected=crafted && !haes_cbc_hmac_decrypt(&context,record,record_length,9,header,output,&output_length,sizeof(output));
            bool zeroed=true;
            for(size_t j=0; j+HAES_BLOCK_SIZE<record_length; j++)
            {
                if(output[j]!=0)
                {
                    zeroed=false;
                }
            }
            bool same=rejected && zeroed && (output_length==0xFFFF);
            printf("hcrypto aes-cbc-hmac unpad %s: %s\r\n",cases[i].name,same?"ok":"failed");
            ok=ok && same;
        }
    }
    /* SHA-1 MtE同样的常量时间填充检查 */
    {
        uint8_t padding_ff[16];
        memset(padding_ff,0xFF,sizeof(padding_ff));
        ok=ok && (haes_cbc_hmac_sha1_set_key(&context,key,128,mac_key,sizeof(mac_key))==0);
        output_length=0xFFFF;
        bool crafted=haes_cbc_hmac_test_craft(&context,iv,9,header,plaintext,sizeof(plaintext)-4,padding_ff,sizeof(padding_ff),record,&record_length);
        bool rejected=crafted && !haes_cbc_hmac_decrypt(&context,record,record_length,9,header,output,&output_length,sizeof(output));
        printf("hcrypto aes-cbc-hmac unpad sha1: %s\r\n",rejected?"ok":"failed");
        ok=ok && rejected;
    }
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool kat=haes_cbc_hmac_kat();
    printf("hcrypto aes-cbc-hmac kat %s\r\n",kat?"ok":"failed");
    bool negative=haes_cbc_hmac_negative();
    printf("hcrypto aes-cbc-hmac negative %s\r\n",negative?"ok":"failed");
    bool sha512=haes_cbc_hmac_sha512_kat();
    printf("hcrypto aes-cbc-hmac-sha512 %s\r\n",sha512?"ok":"failed");
    bool unpad=haes_cbc_hmac_unpad();
    return (kat && negative && sha512 && unpad)?0:1;
}
