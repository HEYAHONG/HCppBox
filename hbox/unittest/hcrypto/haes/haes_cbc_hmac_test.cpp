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

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool kat=haes_cbc_hmac_kat();
    printf("hcrypto aes-cbc-hmac kat %s\r\n",kat?"ok":"failed");
    bool negative=haes_cbc_hmac_negative();
    printf("hcrypto aes-cbc-hmac negative %s\r\n",negative?"ok":"failed");
    return (kat && negative)?0:1;
}
