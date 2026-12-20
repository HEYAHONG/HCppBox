/*
 * hbox 单元测试：AES-SIV（RFC 5297）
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

struct haes_siv_vector
{
    int bits;
    const char *key;
    const char *aad[3];
    size_t aad_count;
    const char *plaintext;
    const char *ciphertext;
    const char *tag;
};

static bool haes_siv_kat(void)
{
    static const struct haes_siv_vector vectors[]=
    {
        {
            128,
            "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff",
            {"101112131415161718191a1b1c1d1e1f2021222324252627",NULL,NULL},1,
            "112233445566778899aabbccddee",
            "40c02b9690c4dc04daef7f6afe5c",
            "85632d07c6e8f37f950acd320a2ecc93"
        },
        {
            128,
            "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff",
            {NULL,NULL,NULL},0,
            "112233445566778899aabbccddee",
            "27e946c669088ab06da58c5c831c",
            "f1c5fdeac1f15a26779c1501f9fb7588"
        },
        {
            128,
            "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff",
            {"",NULL,NULL},1,
            "112233445566778899aabbccddee",
            "b66cff6b8eca0b79f083b39a0901",
            "d1022f5b3664e5a4dfaf90f85be6f28a"
        },
        {
            192,
            "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0f0f1f2f3f4f5f6f7f8f9fafbfcfdfefffffefdfcfbfaf9f8f7f6f5f4f3f2f1f0",
            {"101112131415161718191a1b1c1d1e1f2021222324252627",NULL,NULL},1,
            "112233445566778899aabbccddee",
            "eff356e42dec1f4febded36642f2",
            "89e869b93256785154f0963962fe0740"
        },
        {
            256,
            "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0f0f1f2f3f4f5f6f7f8f9fafbfcfdfefff0f1f2f3f4f5f6f7f8f9fafbfcfdfefffffefdfcfbfaf9f8f7f6f5f4f3f2f1f0",
            {"101112131415161718191a1b1c1d1e1f2021222324252627",NULL,NULL},1,
            "112233445566778899aabbccddee",
            "f3b05a55498ec2552690b89810e4",
            "724dfb2eaf94dbb19b0ba3a299a0801e"
        },
        {
            128,
            "7f7e7d7c7b7a79787776757473727170404142434445464748494a4b4c4d4e4f",
            {
                "00112233445566778899aabbccddeeffdeaddadadeaddadaffeeddccbbaa99887766554433221100",
                "102030405060708090a0",
                "09f911029d74e35bd84156c5635688c0"
            },3,
            "7468697320697320736f6d6520706c61696e7465787420746f20656e6372797074207573696e67205349562d414553",
            "cb900f2fddbe404326601965c889bf17dba77ceb094fa663b7a3f748ba8af829ea64ad544a272e9c485b62a3fd5c0d",
            "7bdb6e3b432667eb06f4d14bff2fbd0f"
        },
        /*
         * 空明文S2V: T = dbl(D) XOR pad("")，pad("") = 0x80 || 0^15。
         * 下列向量由独立的RFC 5297参考实现(纯Python S2V/CMAC/CTR)生成，
         * 并与pyca/cryptography AESSIV及OpenSSL 3.5 EVP AES-*-SIV交叉校验。
         */
        {
            128,
            "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff",
            {NULL,NULL,NULL},0,
            "",
            "",
            "f2007a5beb2b8900c588a7adf599f172"
        },
        {
            128,
            "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff",
            {"101112131415161718191a1b1c1d1e1f2021222324252627",NULL,NULL},1,
            "",
            "",
            "b9d5cc97054dcd3f6dfda629d4f4d313"
        },
        {
            128,
            "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff",
            {
                "101112131415161718191a1b1c1d1e1f2021222324252627",
                "102030405060708090a0",
                "09f911029d74e35bd84156c5635688c0"
            },3,
            "",
            "",
            "46cf021b5583866d95446a9de48f4579"
        },
        {
            128,
            "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff",
            {"","101112131415161718191a1b1c1d1e1f2021222324252627",NULL},2,
            "",
            "",
            "e011cf9b64a4b1f903d052889cc7a95e"
        },
        {
            192,
            "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f",
            {NULL,NULL,NULL},0,
            "",
            "",
            "9e44df35c90f1138e1788e367d580588"
        },
        {
            192,
            "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f",
            {
                "101112131415161718191a1b1c1d1e1f2021222324252627",
                "102030405060708090a0",
                "09f911029d74e35bd84156c5635688c0"
            },3,
            "",
            "",
            "ae1d3e26b3609d5199c518809435cdee"
        },
        {
            256,
            "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f",
            {NULL,NULL,NULL},0,
            "",
            "",
            "d4fc53b9c44c2aeea87bfb8c983b136c"
        },
        {
            256,
            "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f",
            {
                "101112131415161718191a1b1c1d1e1f2021222324252627",
                "102030405060708090a0",
                "09f911029d74e35bd84156c5635688c0"
            },3,
            "",
            "",
            "0128f8f3e8ee646df7fb222402c51df2"
        },
        /* 非空明文回归: 短于分组、恰好一个分组、跨分组 */
        {
            128,
            "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff",
            {"101112131415161718191a1b1c1d1e1f2021222324252627",NULL,NULL},1,
            "aa",
            "70",
            "d93df47702a94d63d99899d05ef72041"
        },
        {
            128,
            "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff",
            {"101112131415161718191a1b1c1d1e1f2021222324252627",NULL,NULL},1,
            "000102030405060708090a0b0c0d0e0f",
            "388d7c017340b270c47028855ffd0d4f",
            "9892bd33bd55f7e955dbd2cbeab4a927"
        },
        {
            128,
            "fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff",
            {"101112131415161718191a1b1c1d1e1f2021222324252627",NULL,NULL},1,
            "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e",
            "7c211d7be5ece7dc2ac9d6cb4b87ef951fb0f769dff2be4a63f4eabdec35bf",
            "b2254f844cbdcf06e27a1b47ab3d0cf8"
        }
    };
    bool ok=true;
    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        uint8_t key[64],plaintext[128],ciphertext[128],tag[16];
        uint8_t output[128],computed_tag[16];
        haes_siv_aad_t aad[3]= {};
        size_t plaintext_length=strlen(vectors[i].plaintext)/2;
        size_t ciphertext_length=strlen(vectors[i].ciphertext)/2;
        if(!hcrypto_hex2bin(vectors[i].key,key,sizeof(key))
                || !hcrypto_hex2bin(vectors[i].plaintext,plaintext,sizeof(plaintext))
                || !hcrypto_hex2bin(vectors[i].ciphertext,ciphertext,sizeof(ciphertext))
                || !hcrypto_hex2bin(vectors[i].tag,tag,sizeof(tag)))
        {
            ok=false;
            continue;
        }
        uint8_t aad_buffers[3][64];
        for(size_t j=0; j<vectors[i].aad_count; j++)
        {
            aad[j].length=strlen(vectors[i].aad[j])/2;
            aad[j].data=aad_buffers[j];
            if(!hcrypto_hex2bin(vectors[i].aad[j],aad_buffers[j],sizeof(aad_buffers[j])))
            {
                ok=false;
            }
            if(aad[j].length==0)
            {
                aad[j].data=NULL;
            }
        }
        haes_siv_context_t context;
        if(haes_siv_set_key(&context,key,(int)vectors[i].bits)==0)
        {
            memset(output,0,sizeof(output));
            ok=ok && haes_siv_encrypt(&context,aad,vectors[i].aad_count,plaintext,plaintext_length,output,computed_tag);
            ok=ok && (memcmp(output,ciphertext,ciphertext_length)==0);
            ok=ok && (memcmp(computed_tag,tag,sizeof(tag))==0);
            memset(output,0,sizeof(output));
            ok=ok && haes_siv_decrypt(&context,aad,vectors[i].aad_count,ciphertext,ciphertext_length,tag,output);
            ok=ok && (memcmp(output,plaintext,plaintext_length)==0);
        }
        else
        {
            ok=false;
        }
    }
    return ok;
}

static bool haes_siv_negative(void)
{
    uint8_t key[32],aad_data[16],plaintext[32],ciphertext[32],tag[16],output[32];
    bool ok=true;
    ok=ok && hcrypto_hex2bin("fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff",key,sizeof(key));
    ok=ok && hcrypto_hex2bin("101112131415161718191a1b1c1d1e1f",aad_data,sizeof(aad_data));
    ok=ok && hcrypto_hex2bin("000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F",plaintext,sizeof(plaintext));
    haes_siv_aad_t aad[1]= {{aad_data,sizeof(aad_data)}};
    haes_siv_context_t context;
    ok=ok && (haes_siv_set_key(&context,key,128)==0);
    ok=ok && haes_siv_encrypt(&context,aad,1,plaintext,sizeof(plaintext),ciphertext,tag);

    uint8_t bad[32];
    memcpy(bad,tag,sizeof(tag));
    bad[0]^=0x80;
    ok=ok && !haes_siv_decrypt(&context,aad,1,ciphertext,sizeof(ciphertext),bad,output);
    memcpy(bad,aad_data,sizeof(aad_data));
    bad[0]^=0x01;
    haes_siv_aad_t bad_aad[1]= {{bad,sizeof(bad)}};
    ok=ok && !haes_siv_decrypt(&context,bad_aad,1,ciphertext,sizeof(ciphertext),tag,output);

    ok=ok && !haes_siv_encrypt(&context,aad,1,plaintext,sizeof(plaintext),ciphertext,NULL);
    ok=ok && !haes_siv_encrypt(NULL,aad,1,plaintext,sizeof(plaintext),ciphertext,tag);

    /* RFC 5297: 明文为最后一个组件, 总组件数不超过126, AAD不超过125 */
    {
        haes_siv_aad_t many_aad[127];
        for(size_t i=0; i<127; i++)
        {
            many_aad[i].data=aad_data;
            many_aad[i].length=sizeof(aad_data);
        }
        ok=ok && !haes_siv_encrypt(&context,many_aad,126,plaintext,sizeof(plaintext),ciphertext,tag);
        ok=ok && !haes_siv_decrypt(&context,many_aad,126,ciphertext,sizeof(ciphertext),tag,output);
        ok=ok && !haes_siv_encrypt(&context,many_aad,127,plaintext,sizeof(plaintext),ciphertext,tag);
        ok=ok && !haes_siv_decrypt(&context,many_aad,127,ciphertext,sizeof(ciphertext),tag,output);
        ok=ok && haes_siv_encrypt(&context,many_aad,125,plaintext,sizeof(plaintext),ciphertext,tag);
        ok=ok && haes_siv_decrypt(&context,many_aad,125,ciphertext,sizeof(ciphertext),tag,output);
        ok=ok && (memcmp(output,plaintext,sizeof(plaintext))==0);
        ok=ok && haes_siv_encrypt(&context,many_aad,125,NULL,0,NULL,tag);
        ok=ok && haes_siv_decrypt(&context,many_aad,125,NULL,0,tag,NULL);
        ok=ok && !haes_siv_encrypt(&context,many_aad,126,NULL,0,NULL,tag);
        ok=ok && !haes_siv_decrypt(&context,many_aad,126,NULL,0,tag,NULL);
    }
    ok=ok && (haes_siv_set_key(&context,key,100)!=0);
    uint8_t zero_key[32]= {0};
    ok=ok && (haes_siv_set_key(&context,zero_key,128)==0);

    /* 任意长度回原文，包括空明文与整块边界 */
    for(size_t length=0; length<=48; length++)
    {
        uint8_t local_plaintext[48],local_ciphertext[48],local_tag[16];
        for(size_t i=0; i<length; i++)
        {
            local_plaintext[i]=(uint8_t)(i*13+5);
        }
        ok=ok && haes_siv_encrypt(&context,aad,1,length?local_plaintext:NULL,length,length?local_ciphertext:NULL,local_tag);
        ok=ok && haes_siv_decrypt(&context,aad,1,local_ciphertext,length,local_tag,local_plaintext);
        for(size_t i=0; i<length; i++)
        {
            ok=ok && (local_plaintext[i]==(uint8_t)(i*13+5));
        }
    }
    return ok;
}

static bool haes_siv_test_zero(const void *buffer,size_t length)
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

static bool haes_siv_key_state(void)
{
    uint8_t key[32],aad_data[8]= {0},plaintext[16],ciphertext[16],tag[16],output[16];
    for(size_t i=0; i<sizeof(key); i++) key[i]=(uint8_t)(i*5+3);
    for(size_t i=0; i<sizeof(plaintext); i++) plaintext[i]=(uint8_t)(i*11+7);
    haes_siv_aad_t aad[1]= {{aad_data,sizeof(aad_data)}};
    bool ok=true;

    haes_siv_context_t zero_ctx;
    memset(&zero_ctx,0,sizeof(zero_ctx));
    memset(ciphertext,0xAA,sizeof(ciphertext));
    memset(tag,0xAA,sizeof(tag));
    ok=ok && !haes_siv_encrypt(&zero_ctx,aad,1,plaintext,sizeof(plaintext),ciphertext,tag)
         && haes_siv_test_zero(ciphertext,sizeof(ciphertext))
         && haes_siv_test_zero(tag,sizeof(tag));
    memset(output,0xAA,sizeof(output));
    ok=ok && !haes_siv_decrypt(&zero_ctx,aad,1,ciphertext,sizeof(ciphertext),tag,output)
         && haes_siv_test_zero(output,sizeof(output));

    haes_siv_context_t bad;
    memset(&bad,0xAA,sizeof(bad));
    ok=ok && (haes_siv_set_key(&bad,key,100)!=0)
         && haes_siv_test_zero(&bad,sizeof(bad));
    memset(ciphertext,0xAA,sizeof(ciphertext));
    memset(tag,0xAA,sizeof(tag));
    ok=ok && !haes_siv_encrypt(&bad,aad,1,plaintext,sizeof(plaintext),ciphertext,tag)
         && haes_siv_test_zero(ciphertext,sizeof(ciphertext))
         && haes_siv_test_zero(tag,sizeof(tag));
    memset(output,0xAA,sizeof(output));
    ok=ok && !haes_siv_decrypt(&bad,aad,1,ciphertext,sizeof(ciphertext),tag,output)
         && haes_siv_test_zero(output,sizeof(output));
    memset(&bad,0xAA,sizeof(bad));
    ok=ok && (haes_siv_set_key(&bad,NULL,128)!=0)
         && haes_siv_test_zero(&bad,sizeof(bad));
    memset(&bad,0xAA,sizeof(bad));
    ok=ok && (haes_siv_set_key(&bad,key,0)!=0)
         && haes_siv_test_zero(&bad,sizeof(bad));

    ok=ok && (haes_siv_set_key(&bad,key,128)==0)
         && haes_siv_encrypt(&bad,aad,1,plaintext,sizeof(plaintext),ciphertext,tag)
         && haes_siv_decrypt(&bad,aad,1,ciphertext,sizeof(ciphertext),tag,output)
         && (memcmp(output,plaintext,sizeof(plaintext))==0);
    printf("hcrypto aes-siv key state: %s\r\n",ok?"ok":"failed");
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool kat=haes_siv_kat();
    printf("hcrypto aes-siv kat %s\r\n",kat?"ok":"failed");
    bool negative=haes_siv_negative();
    printf("hcrypto aes-siv negative %s\r\n",negative?"ok":"failed");
    bool key_state=haes_siv_key_state();
    return (kat && negative && key_state)?0:1;
}
