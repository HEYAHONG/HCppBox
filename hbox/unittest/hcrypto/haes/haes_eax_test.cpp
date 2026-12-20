/*
 * hbox 单元测试：AES-EAX
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool haes_eax_test_hex2bin(const char *hex,uint8_t *out,size_t out_size)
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

static bool haes_eax_buffer_is_zero(const void *buffer,size_t length)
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

struct haes_eax_test_vector
{
    int bits;
    const char *key;
    const char *nonce;
    const char *aad;
    const char *plaintext;
    const char *ciphertext;
    const char *tag;
};

/*
 * 前10组为EAX规范( http://www.cs.ucdavis.edu/~rogaway/papers/eax.pdf )
 * 与nettle eax-test.c固定向量;AES-192/256向量由独立Python实现生成,
 * 该实现使用OpenSSL AES原语并与上述规范向量交叉验证。
 */
static const struct haes_eax_test_vector haes_eax_test_vectors[]=
{
    {
        128,"233952DEE4D5ED5F9B9C6D6FF80FF478","62EC67F9C3A4A407FCB2A8C49031A8B3","6BFB914FD07EAE6B",
        "","","E037830E8389F27B025A2D6527E79D01"
    },
    {
        128,"91945D3F4DCBEE0BF45EF52255F095A4","BECAF043B0A23D843194BA972C66DEBD","FA3BFD4806EB53FA",
        "F7FB","19DD","5C4C9331049D0BDAB0277408F67967E5"
    },
    {
        128,"01F74AD64077F2E704C0F60ADA3DD523","70C3DB4F0D26368400A10ED05D2BFF5E","234A3463C1264AC6",
        "1A47CB4933","D851D5BAE0","3A59F238A23E39199DC9266626C40F80"
    },
    {
        128,"D07CF6CBB7F313BDDE66B727AFD3C5E8","8408DFFF3C1A2B1292DC199E46B7D617","33CCE2EABFF5A79D",
        "481C9E39B1","632A9D131A","D4C168A4225D8E1FF755939974A7BEDE"
    },
    {
        128,"35B6D0580005BBC12B0587124557D2C2","FDB6B06676EEDC5C61D74276E1F8E816","AEB96EAEBE2970E9",
        "40D0C07DA5E4","071DFE16C675","CB0677E536F73AFE6A14B74EE49844DD"
    },
    {
        128,"BD8E6E11475E60B268784C38C62FEB22","6EAC5C93072D8E8513F750935E46DA1B","D4482D1CA78DCE0F",
        "4DE3B35C3FC039245BD1FB7D","835BB4F15D743E350E728414","ABB8644FD6CCB86947C5E10590210A4F"
    },
    {
        128,"7C77D6E813BED5AC98BAA417477A2E7D","1A8C98DCD73D38393B2BF1569DEEFC19","65D2017990D62528",
        "8B0A79306C9CE7ED99DAE4F87F8DD61636","02083E3979DA014812F59F11D52630DA30","137327D10649B0AA6E1C181DB617D7F2"
    },
    {
        128,"5FFF20CAFAB119CA2FC73549E20F5B0D","DDE59B97D722156D4D9AFF2BC7559826","54B9F04E6A09189A",
        "1BDA122BCE8A8DBAF1877D962B8592DD2D56","2EC47B2C4954A489AFC7BA4897EDCDAE8CC3","3B60450599BD02C96382902AEF7F832A"
    },
    {
        128,"A4A4782BCFFD3EC5E7EF6D8C34A56123","B781FCF2F75FA5A8DE97A9CA48E522EC","899A175897561D7E",
        "6CF36720872B8513F6EAB1A8A44438D5EF11","0DE18FD0FDD91E7AF19F1D8EE8733938B1E8","E7F6D2231618102FDB7FE55FF1991700"
    },
    {
        128,"8395FCF1E95BEBD697BD010BC766AAC3","22E7ADD93CFC6393C57EC0B3C17D6B44","126735FCC320D25A",
        "CA40D7446E545FFAED3BD12A740A659FFBBB3CEAB7","CB8920F87A6C75CFF39627B56E3ED197C552D295A7","CFC46AFC253B4652B1AF3795B124AB6E"
    },
    {
        192,"91945D3F4DCBEE0BF45EF52255F095A4A1B2C3D4E5F60718","BECAF043B0A23D843194BA972C66DEBD","FA3BFD4806EB53FA",
        "F7FB","6293","0AA3E3077E84A0F2954439057A287361"
    },
    {
        192,"000102030405060708090A0B0C0D0E0F1011121314151617","6E6F6E63652D313262797465","",
        "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F2021222324252627",
        "6EA5A7CE8F4665246A337DF5FD398A09B400AC02DB1F37E09F042FCAF5FEF13F6F066EED45A82FEB","71E980428F1FB8671B783E0C82A530E4"
    },
    {
        256,"603DEB1015CA71BE2B73AEF0857D77811F352C073B6108D72D9810A30914DFF4","000102030405060708090A0B0C0D0E0F","AABBCCDDEEFF0011",
        "00112233445566778899AABBCCDDEEFF","CB261023C08AA86BA2A39F22AD17A61B","DF3A0139B771D38256505E3A35DC35C7"
    },
    {
        256,"FFEEDDCCBBAA99887766554433221100FFEEDDCCBBAA99887766554433221100","0102030405060708090A0B0C0D0E0F10","",
        "","","CBF9622BF1238D7063D59D74720FB8BC"
    },
    {
        256,"0F1E2D3C4B5A69788796A5B4C3D2E1F00F1E2D3C4B5A69788796A5B4C3D2E1F0","A0A1A2A3A4A5A6A7","000102030405060708090A0B0C0D0E0F10111213",
        "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F202122232425262728292A2B2C2D2E2F303132333435363738393A3B3C3D3E3F",
        "EB89C802340E3D69F21F5FF6E94B7FC1BB37DE2D98B52A317A155F89D4A821BA53AE4494EE73B1EDFE41AF1854CDE595A1A5493A5544A546997B972A81CB3509","01C57A9EB99832E970642998CA50EA0F"
    }
};

static bool haes_eax_test_kat(void)
{
    bool ok=true;
    for(size_t i=0; i<sizeof(haes_eax_test_vectors)/sizeof(haes_eax_test_vectors[0]); i++)
    {
        const struct haes_eax_test_vector *vector=&haes_eax_test_vectors[i];
        uint8_t key[32];
        uint8_t nonce[32];
        uint8_t aad[64];
        uint8_t plaintext[128];
        uint8_t ciphertext[128];
        uint8_t expected_ciphertext[128];
        uint8_t tag[HAES_EAX_TAG_SIZE];
        uint8_t expected_tag[HAES_EAX_TAG_SIZE];
        uint8_t output[128];
        size_t nonce_length=strlen(vector->nonce)/2;
        size_t aad_length=strlen(vector->aad)/2;
        size_t plaintext_length=strlen(vector->plaintext)/2;
        size_t ciphertext_length=strlen(vector->ciphertext)/2;
        bool input_ok=haes_eax_test_hex2bin(vector->key,key,sizeof(key));
        input_ok=(input_ok && haes_eax_test_hex2bin(vector->nonce,nonce,sizeof(nonce)));
        input_ok=(input_ok && haes_eax_test_hex2bin(vector->aad,aad,sizeof(aad)));
        input_ok=(input_ok && haes_eax_test_hex2bin(vector->plaintext,plaintext,sizeof(plaintext)));
        input_ok=(input_ok && haes_eax_test_hex2bin(vector->ciphertext,expected_ciphertext,sizeof(expected_ciphertext)));
        input_ok=(input_ok && haes_eax_test_hex2bin(vector->tag,expected_tag,sizeof(expected_tag)));
        bool same=input_ok;
        haes_eax_context_t context;
        same=(same && (haes_eax_set_key(&context,key,vector->bits)==0));
        memset(ciphertext,0,sizeof(ciphertext));
        memset(tag,0,sizeof(tag));
        same=(same && haes_eax_encrypt(&context,nonce,nonce_length,aad,aad_length,plaintext,plaintext_length,ciphertext,tag));
        same=(same && (memcmp(ciphertext,expected_ciphertext,ciphertext_length)==0));
        same=(same && (memcmp(tag,expected_tag,sizeof(expected_tag))==0));
        memset(output,0,sizeof(output));
        same=(same && haes_eax_decrypt(&context,nonce,nonce_length,aad,aad_length,expected_ciphertext,ciphertext_length,expected_tag,output));
        same=(same && (memcmp(output,plaintext,plaintext_length)==0));
        printf("hcrypto aes eax kat %u #%u: %s\r\n",(unsigned int)vector->bits,(unsigned int)i,same?"ok":"failed");
        ok=(ok && same);
    }
    return ok;
}

static bool haes_eax_test_tamper(void)
{
    bool ok=true;
    for(size_t i=0; i<sizeof(haes_eax_test_vectors)/sizeof(haes_eax_test_vectors[0]); i++)
    {
        const struct haes_eax_test_vector *vector=&haes_eax_test_vectors[i];
        uint8_t key[32];
        uint8_t nonce[32];
        uint8_t aad[64];
        uint8_t ciphertext[128];
        uint8_t output[128];
        uint8_t tag[HAES_EAX_TAG_SIZE];
        size_t nonce_length=strlen(vector->nonce)/2;
        size_t aad_length=strlen(vector->aad)/2;
        size_t ciphertext_length=strlen(vector->ciphertext)/2;
        bool input_ok=haes_eax_test_hex2bin(vector->key,key,sizeof(key));
        input_ok=(input_ok && haes_eax_test_hex2bin(vector->nonce,nonce,sizeof(nonce)));
        input_ok=(input_ok && haes_eax_test_hex2bin(vector->aad,aad,sizeof(aad)));
        input_ok=(input_ok && haes_eax_test_hex2bin(vector->ciphertext,ciphertext,sizeof(ciphertext)));
        input_ok=(input_ok && haes_eax_test_hex2bin(vector->tag,tag,sizeof(tag)));
        haes_eax_context_t context;
        bool same=input_ok && (haes_eax_set_key(&context,key,vector->bits)==0);

        uint8_t bad_tag[HAES_EAX_TAG_SIZE];
        memcpy(bad_tag,tag,sizeof(bad_tag));
        bad_tag[0]^=0x01;
        memset(output,0xAA,sizeof(output));
        bool tag_rejected=!haes_eax_decrypt(&context,nonce,nonce_length,aad,aad_length,ciphertext,ciphertext_length,bad_tag,output);
        bool cleared=true;
        for(size_t j=0; j<ciphertext_length; j++)
        {
            cleared=(cleared && (output[j]==0));
        }

        bool ciphertext_rejected=true;
        if(ciphertext_length>0)
        {
            uint8_t bad_ciphertext[128];
            memcpy(bad_ciphertext,ciphertext,ciphertext_length);
            bad_ciphertext[ciphertext_length/2]^=0x80;
            ciphertext_rejected=!haes_eax_decrypt(&context,nonce,nonce_length,aad,aad_length,bad_ciphertext,ciphertext_length,tag,output);
        }

        bool aad_rejected=true;
        if(aad_length>0)
        {
            uint8_t bad_aad[64];
            memcpy(bad_aad,aad,aad_length);
            bad_aad[0]^=0x01;
            aad_rejected=!haes_eax_decrypt(&context,nonce,nonce_length,bad_aad,aad_length,ciphertext,ciphertext_length,tag,output);
        }

        uint8_t bad_nonce[32];
        memcpy(bad_nonce,nonce,nonce_length);
        bad_nonce[0]^=0x01;
        bool nonce_rejected=!haes_eax_decrypt(&context,bad_nonce,nonce_length,aad,aad_length,ciphertext,ciphertext_length,tag,output);

        bool row=same && tag_rejected && cleared && ciphertext_rejected && aad_rejected && nonce_rejected;
        printf("hcrypto aes eax tamper %u #%u: %s\r\n",(unsigned int)vector->bits,(unsigned int)i,row?"ok":"failed");
        ok=(ok && row);
    }
    return ok;
}

static bool haes_eax_test_roundtrip(void)
{
    bool ok=true;
    static const int bits_list[]= {128,192,256};
    for(size_t b=0; b<sizeof(bits_list)/sizeof(bits_list[0]); b++)
    {
        uint8_t key[32];
        for(size_t i=0; i<sizeof(key); i++)
        {
            key[i]=(uint8_t)(i*7+b*13+1);
        }
        haes_eax_context_t context;
        ok=(ok && (haes_eax_set_key(&context,key,bits_list[b])==0));
        static const size_t nonce_lengths[]= {0,1,8,16};
        for(size_t n=0; n<sizeof(nonce_lengths)/sizeof(nonce_lengths[0]); n++)
        {
            uint8_t nonce[16];
            for(size_t i=0; i<sizeof(nonce); i++)
            {
                nonce[i]=(uint8_t)(i*3+n);
            }
            for(size_t length=0; length<=64; length++)
            {
                uint8_t plaintext[64];
                uint8_t ciphertext[64];
                uint8_t output[64];
                uint8_t tag[HAES_EAX_TAG_SIZE];
                for(size_t i=0; i<length; i++)
                {
                    plaintext[i]=(uint8_t)(i*17+length);
                }
                size_t aad_length=length%23;
                const uint8_t *aad=(aad_length>0)?plaintext:NULL;
                bool row=haes_eax_encrypt(&context,nonce,nonce_lengths[n],aad,aad_length,length?plaintext:NULL,length,ciphertext,tag);
                row=(row && haes_eax_decrypt(&context,nonce,nonce_lengths[n],aad,aad_length,ciphertext,length,tag,output));
                row=(row && (memcmp(output,plaintext,length)==0));
                /* 原地加解密 */
                if(length>0)
                {
                    uint8_t in_place[64];
                    uint8_t in_place_tag[HAES_EAX_TAG_SIZE];
                    memcpy(in_place,plaintext,length);
                    row=(row && haes_eax_encrypt(&context,nonce,nonce_lengths[n],aad,aad_length,in_place,length,in_place,in_place_tag));
                    row=(row && (memcmp(in_place_tag,tag,sizeof(tag))==0));
                    row=(row && haes_eax_decrypt(&context,nonce,nonce_lengths[n],aad,aad_length,in_place,length,in_place_tag,in_place));
                    row=(row && (memcmp(in_place,plaintext,length)==0));
                }
                if(!row)
                {
                    printf("hcrypto aes eax roundtrip bits=%d nonce=%u length=%u: failed\r\n",bits_list[b],(unsigned int)nonce_lengths[n],(unsigned int)length);
                    ok=false;
                }
            }
        }
    }
    printf("hcrypto aes eax roundtrip: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool haes_eax_test_invalid(void)
{
    haes_eax_context_t context;
    uint8_t key[32]= {0};
    uint8_t nonce[16]= {0};
    uint8_t aad[16]= {0};
    uint8_t input[16]= {0};
    uint8_t output[16];
    uint8_t tag[HAES_EAX_TAG_SIZE]= {0};
    bool ok=true;
    {
        haes_eax_context_t zero_context;
        memset(&zero_context,0,sizeof(zero_context));
        memset(output,0xAA,sizeof(output));
        memset(tag,0xAA,sizeof(tag));
        ok=ok && !haes_eax_encrypt(&zero_context,nonce,sizeof(nonce),aad,sizeof(aad),input,sizeof(input),output,tag)
             && haes_eax_buffer_is_zero(output,sizeof(output))
             && haes_eax_buffer_is_zero(tag,sizeof(tag));
        memset(output,0xAA,sizeof(output));
        ok=ok && !haes_eax_decrypt(&zero_context,nonce,sizeof(nonce),aad,sizeof(aad),input,sizeof(input),tag,output)
             && haes_eax_buffer_is_zero(output,sizeof(output));
    }
    ok=(ok && (haes_eax_set_key(&context,key,128)==0));
    ok=(ok && (haes_eax_set_key(NULL,key,128)!=0));
    /* 非法密钥参数后上下文被清零。 */
    memset(&context,0xAA,sizeof(context));
    ok=(ok && (haes_eax_set_key(&context,NULL,128)!=0));
    ok=(ok && haes_eax_buffer_is_zero(&context,sizeof(context)));
    memset(&context,0xAA,sizeof(context));
    ok=(ok && (haes_eax_set_key(&context,key,100)!=0));
    ok=(ok && haes_eax_buffer_is_zero(&context,sizeof(context)));
    memset(output,0xAA,sizeof(output));
    memset(tag,0xAA,sizeof(tag));
    ok=(ok && !haes_eax_encrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),input,sizeof(input),output,tag));
    ok=(ok && haes_eax_buffer_is_zero(output,sizeof(output)));
    ok=(ok && haes_eax_buffer_is_zero(tag,sizeof(tag)));
    memset(output,0xAA,sizeof(output));
    ok=(ok && !haes_eax_decrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),input,sizeof(input),tag,output));
    ok=(ok && haes_eax_buffer_is_zero(output,sizeof(output)));
    memset(&context,0xAA,sizeof(context));
    ok=(ok && (haes_eax_set_key(&context,key,0)!=0));
    ok=(ok && haes_eax_buffer_is_zero(&context,sizeof(context)));
    ok=(ok && (haes_eax_set_key(&context,key,128)==0));
    ok=(ok && haes_eax_encrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),input,sizeof(input),output,tag));
    ok=(ok && haes_eax_decrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),output,sizeof(output),tag,output));
    ok=(ok && !haes_eax_encrypt(NULL,nonce,sizeof(nonce),aad,sizeof(aad),input,sizeof(input),output,tag));
    ok=(ok && !haes_eax_encrypt(&context,NULL,sizeof(nonce),aad,sizeof(aad),input,sizeof(input),output,tag));
    ok=(ok && !haes_eax_encrypt(&context,nonce,sizeof(nonce),NULL,sizeof(aad),input,sizeof(input),output,tag));
    ok=(ok && !haes_eax_encrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),NULL,sizeof(input),output,tag));
    ok=(ok && !haes_eax_encrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),input,sizeof(input),NULL,tag));
    ok=(ok && !haes_eax_encrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),input,sizeof(input),output,NULL));
    ok=(ok && !haes_eax_decrypt(NULL,nonce,sizeof(nonce),aad,sizeof(aad),input,sizeof(input),tag,output));
    ok=(ok && !haes_eax_decrypt(&context,NULL,sizeof(nonce),aad,sizeof(aad),input,sizeof(input),tag,output));
    ok=(ok && !haes_eax_decrypt(&context,nonce,sizeof(nonce),NULL,sizeof(aad),input,sizeof(input),tag,output));
    ok=(ok && !haes_eax_decrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),NULL,sizeof(input),tag,output));
    ok=(ok && !haes_eax_decrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),input,sizeof(input),tag,NULL));
    ok=(ok && !haes_eax_decrypt(&context,nonce,sizeof(nonce),aad,sizeof(aad),input,sizeof(input),NULL,output));
    printf("hcrypto aes eax invalid parameters: %s\r\n",ok?"ok":"failed");
    return ok;
}

int haes_eax_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && haes_eax_test_kat());
    ok=(ok && haes_eax_test_tamper());
    ok=(ok && haes_eax_test_roundtrip());
    ok=(ok && haes_eax_test_invalid());
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return haes_eax_test(argc,argv);
}
