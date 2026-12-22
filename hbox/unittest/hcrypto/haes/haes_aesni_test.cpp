/*
 * hbox 单元测试：AES-NI硬件加速路径、运行时回退、密钥/模式一致性、并发与基准。
 */
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>
#include <stdint.h>
#include "hbox.h"

static bool haes_aesni_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static void haes_aesni_test_append(std::vector<uint8_t>& output,const void *data,size_t length)
{
    if(length==0)
    {
        return;
    }
    const uint8_t *bytes=(const uint8_t *)data;
    output.insert(output.end(),bytes,bytes+length);
}

static void haes_aesni_test_fill(uint8_t *buffer,size_t length,uint8_t seed)
{
    for(size_t i=0; i<length; i++)
    {
        buffer[i]=(uint8_t)(seed+i*29u+(uint8_t)(i>>3));
    }
}

static bool haes_aesni_test_config_enabled(void)
{
    haes_aesni_test_state_t state;
    haes_aesni_test_get_state(&state);
    return (state.flags&HAES_AESNI_TEST_FLAG_CONFIG_ENABLED)!=0;
}

static bool haes_aesni_test_cpu_supported(void)
{
    haes_aesni_test_state_t state;
    haes_aesni_test_get_state(&state);
    return (state.flags&HAES_AESNI_TEST_FLAG_CPU_SUPPORTED)!=0;
}

static bool haes_aesni_test_hardware_available(void)
{
    if(!haes_aesni_test_config_enabled() || !haes_aesni_test_cpu_supported())
    {
        return false;
    }
    return haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_HARDWARE)==0;
}

static bool haes_aesni_test_key_schedule_and_kat(void)
{
    static const int bits_list[]= {128,192,256};
    static const char *keys[]=
    {
        "000102030405060708090A0B0C0D0E0F",
        "000102030405060708090A0B0C0D0E0F1011121314151617",
        "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F"
    };
    static const char *ciphertexts[]=
    {
        "69c4e0d86a7b0430d8cdb78070b4c55a",
        "dda97ca4864cdfe06eaf70a0ec0d7191",
        "8ea2b7ca516745bfeafc49904b496089"
    };
    uint8_t plaintext[16];
    haes_aesni_test_hex("00112233445566778899aabbccddeeff",plaintext,sizeof(plaintext));
    bool ok=true;

    for(size_t index=0; index<sizeof(bits_list)/sizeof(bits_list[0]); index++)
    {
        int bits=bits_list[index];
        size_t key_length=(size_t)bits/8;
        uint8_t key[32];
        uint8_t expected[16];
        uint8_t encrypted[16];
        uint8_t decrypted[16];
        ok=ok && haes_aesni_test_hex(keys[index],key,key_length);
        ok=ok && haes_aesni_test_hex(ciphertexts[index],expected,sizeof(expected));

        haes_key_t enc_auto,dec_auto,enc_sw,dec_sw;
        memset(&enc_auto,0,sizeof(enc_auto));
        memset(&dec_auto,0,sizeof(dec_auto));
        memset(&enc_sw,0,sizeof(enc_sw));
        memset(&dec_sw,0,sizeof(dec_sw));

        ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_AUTO)==0);
        haes_aesni_test_state_t state_before;
        haes_aesni_test_get_state(&state_before);
        bool hardware_active=(state_before.flags&HAES_AESNI_TEST_FLAG_HARDWARE_ACTIVE)!=0;
        haes_aesni_test_reset_counts();
        ok=ok && (haes_set_encrypt_key(key,bits,&enc_auto)==0);
        ok=ok && (haes_set_decrypt_key(key,bits,&dec_auto)==0);
        memset(encrypted,0,sizeof(encrypted));
        memset(decrypted,0,sizeof(decrypted));
        haes_encrypt(plaintext,encrypted,&enc_auto);
        haes_decrypt(encrypted,decrypted,&dec_auto);
        ok=ok && (memcmp(encrypted,expected,sizeof(expected))==0);
        ok=ok && (memcmp(decrypted,plaintext,sizeof(plaintext))==0);
        haes_aesni_test_state_t state_auto;
        haes_aesni_test_get_state(&state_auto);
        if(hardware_active)
        {
            ok=ok && (state_auto.hw_key_encrypt_count>0) && (state_auto.hw_key_decrypt_count>0)
               && (state_auto.hw_encrypt_count>0) && (state_auto.hw_decrypt_count>0)
               && (state_auto.sw_key_encrypt_count==0) && (state_auto.sw_key_decrypt_count==0)
               && (state_auto.sw_encrypt_count==0) && (state_auto.sw_decrypt_count==0);
        }
        else
        {
            ok=ok && (state_auto.hw_key_encrypt_count==0) && (state_auto.hw_key_decrypt_count==0)
               && (state_auto.hw_encrypt_count==0) && (state_auto.hw_decrypt_count==0)
               && (state_auto.sw_key_encrypt_count>0) && (state_auto.sw_key_decrypt_count>0)
               && (state_auto.sw_encrypt_count>0) && (state_auto.sw_decrypt_count>0);
        }

        ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_SOFTWARE)==0);
        haes_aesni_test_reset_counts();
        ok=ok && (haes_set_encrypt_key(key,bits,&enc_sw)==0);
        ok=ok && (haes_set_decrypt_key(key,bits,&dec_sw)==0);
        memset(encrypted,0,sizeof(encrypted));
        memset(decrypted,0,sizeof(decrypted));
        haes_encrypt(plaintext,encrypted,&enc_sw);
        haes_decrypt(encrypted,decrypted,&dec_sw);
        ok=ok && (memcmp(encrypted,expected,sizeof(expected))==0);
        ok=ok && (memcmp(decrypted,plaintext,sizeof(plaintext))==0);
        haes_aesni_test_state_t state_sw;
        haes_aesni_test_get_state(&state_sw);
        ok=ok && (state_sw.hw_key_encrypt_count==0) && (state_sw.hw_key_decrypt_count==0)
           && (state_sw.hw_encrypt_count==0) && (state_sw.hw_decrypt_count==0)
           && (state_sw.sw_key_encrypt_count>0) && (state_sw.sw_key_decrypt_count>0)
           && (state_sw.sw_encrypt_count>0) && (state_sw.sw_decrypt_count>0);
        ok=ok && (memcmp(&enc_auto,&enc_sw,sizeof(haes_key_t))==0)
           && (memcmp(&dec_auto,&dec_sw,sizeof(haes_key_t))==0);
        ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_AUTO)==0);
    }
    printf("hcrypto aesni key schedule/ecb kat: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool haes_aesni_test_run_suite(int bits,std::vector<uint8_t>& output)
{
    size_t key_length=(size_t)bits/8;
    uint8_t key[32],key2[32];
    haes_aesni_test_fill(key,key_length,0x13);
    haes_aesni_test_fill(key2,key_length,0x57);
    uint8_t plaintext[53];
    haes_aesni_test_fill(plaintext,sizeof(plaintext),0x2d);
    uint8_t work[80];
    uint8_t recovered[80];
    uint8_t iv[16];
    haes_aesni_test_fill(iv,sizeof(iv),0x41);
    bool ok=true;

    /* ECB */
    haes_key_t enc_key,dec_key;
    memset(&enc_key,0,sizeof(enc_key));
    memset(&dec_key,0,sizeof(dec_key));
    ok=ok && (haes_set_encrypt_key(key,bits,&enc_key)==0);
    ok=ok && (haes_set_decrypt_key(key,bits,&dec_key)==0);
    for(size_t offset=0; offset+HAES_BLOCK_SIZE<=sizeof(plaintext); offset+=HAES_BLOCK_SIZE)
    {
        uint8_t block[HAES_BLOCK_SIZE];
        haes_encrypt(plaintext+offset,block,&enc_key);
        haes_aesni_test_append(output,block,sizeof(block));
        memset(work,0,sizeof(work));
        haes_decrypt(block,work,&dec_key);
        ok=ok && (memcmp(work,plaintext+offset,sizeof(block))==0);
    }

    /* CBC（含非整块长度） */
    uint8_t chain[16];
    memcpy(chain,iv,sizeof(chain));
    memset(work,0,sizeof(work));
    haes_cbc_encrypt(plaintext,work,sizeof(plaintext),&enc_key,chain,true);
    haes_aesni_test_append(output,work,sizeof(plaintext));
    haes_aesni_test_append(output,chain,sizeof(chain));
    memcpy(chain,iv,sizeof(chain));
    memset(recovered,0,sizeof(recovered));
    haes_cbc_encrypt(work,recovered,sizeof(plaintext),&dec_key,chain,false);
    ok=ok && (memcmp(recovered,plaintext,sizeof(plaintext))==0);

    /* CTR / CFB128 / OFB */
    memcpy(chain,iv,sizeof(chain));
    memset(work,0,sizeof(work));
    ok=ok && (haes_ctr_crypt_ex(plaintext,work,sizeof(plaintext),&enc_key,chain)==0);
    haes_aesni_test_append(output,work,sizeof(plaintext));
    haes_aesni_test_append(output,chain,sizeof(chain));
    memcpy(chain,iv,sizeof(chain));
    memset(recovered,0,sizeof(recovered));
    ok=ok && (haes_ctr_crypt_ex(work,recovered,sizeof(plaintext),&enc_key,chain)==0);
    ok=ok && (memcmp(recovered,plaintext,sizeof(plaintext))==0);
    size_t num=0;
    memcpy(chain,iv,sizeof(chain));
    memset(work,0,sizeof(work));
    ok=ok && (haes_cfb128_encrypt_ex(plaintext,work,sizeof(plaintext),&enc_key,chain,&num,true)==0);
    haes_aesni_test_append(output,work,sizeof(plaintext));
    num=0;
    memcpy(chain,iv,sizeof(chain));
    memset(recovered,0,sizeof(recovered));
    ok=ok && (haes_cfb128_encrypt_ex(work,recovered,sizeof(plaintext),&enc_key,chain,&num,false)==0);
    ok=ok && (memcmp(recovered,plaintext,sizeof(plaintext))==0);
    num=0;
    memcpy(chain,iv,sizeof(chain));
    memset(work,0,sizeof(work));
    ok=ok && (haes_ofb_encrypt_ex(plaintext,work,sizeof(plaintext),&enc_key,chain,&num)==0);
    haes_aesni_test_append(output,work,sizeof(plaintext));

    /* XTS（仅128/256） */
    if(bits!=192)
    {
        uint8_t xts_key[64];
        memcpy(xts_key,key,key_length);
        memcpy(xts_key+key_length,key2,key_length);
        uint8_t tweak[HAES_BLOCK_SIZE];
        haes_aesni_test_fill(tweak,sizeof(tweak),0x63);
        haes_xts_context_t xts;
        ok=ok && (haes_xts_set_key(&xts,xts_key,bits)==0);
        for(size_t length=32; length<=37; length+=5)
        {
            memset(work,0,sizeof(work));
            ok=ok && (haes_xts_encrypt_ex(plaintext,work,length,&xts,tweak)==0);
            haes_aesni_test_append(output,work,length);
            memset(recovered,0,sizeof(recovered));
            ok=ok && (haes_xts_decrypt_ex(work,recovered,length,&xts,tweak)==0);
            ok=ok && (memcmp(recovered,plaintext,length)==0);
        }
    }

    /* GCM */
    {
        uint8_t nonce[12],aad[13],tag[16],tag_bad[16];
        haes_aesni_test_fill(nonce,sizeof(nonce),0x71);
        haes_aesni_test_fill(aad,sizeof(aad),0x73);
        haes_gcm_context_t gcm;
        ok=ok && (haes_gcm_set_key(&gcm,key,bits)==0);
        memset(work,0,sizeof(work));
        memset(tag,0,sizeof(tag));
        ok=ok && haes_gcm_encrypt(&gcm,nonce,sizeof(nonce),aad,sizeof(aad),plaintext,sizeof(plaintext),work,tag);
        haes_aesni_test_append(output,work,sizeof(plaintext));
        haes_aesni_test_append(output,tag,sizeof(tag));
        memset(recovered,0,sizeof(recovered));
        ok=ok && haes_gcm_decrypt(&gcm,nonce,sizeof(nonce),aad,sizeof(aad),work,sizeof(plaintext),tag,recovered);
        ok=ok && (memcmp(recovered,plaintext,sizeof(plaintext))==0);
        memcpy(tag_bad,tag,sizeof(tag_bad));
        tag_bad[0]^=0x80;
        memset(recovered,0xaa,sizeof(recovered));
        ok=ok && !haes_gcm_decrypt(&gcm,nonce,sizeof(nonce),aad,sizeof(aad),work,sizeof(plaintext),tag_bad,recovered);
        for(size_t i=0; i<sizeof(plaintext); i++)
        {
            ok=ok && (recovered[i]==0);
        }
    }

    /* CCM */
    {
        uint8_t nonce[12],aad[13],tag[16];
        haes_aesni_test_fill(nonce,sizeof(nonce),0x75);
        haes_aesni_test_fill(aad,sizeof(aad),0x77);
        hccm_context_t ccm;
        memset(&ccm,0,sizeof(ccm));
        ok=ok && (hccm_set_key(&ccm,key,bits,16)==0);
        memset(work,0,sizeof(work));
        memset(tag,0,sizeof(tag));
        ok=ok && hccm_encrypt(&ccm,nonce,sizeof(nonce),aad,sizeof(aad),plaintext,sizeof(plaintext),work,tag);
        haes_aesni_test_append(output,work,sizeof(plaintext));
        haes_aesni_test_append(output,tag,sizeof(tag));
        memset(recovered,0,sizeof(recovered));
        ok=ok && hccm_decrypt(&ccm,nonce,sizeof(nonce),aad,sizeof(aad),work,sizeof(plaintext),tag,recovered);
        ok=ok && (memcmp(recovered,plaintext,sizeof(plaintext))==0);
    }

    /* SIV */
    {
        uint8_t siv_key[64];
        memcpy(siv_key,key,key_length);
        memcpy(siv_key+key_length,key2,key_length);
        uint8_t aad_data[13],aad_two[7];
        haes_aesni_test_fill(aad_data,sizeof(aad_data),0x79);
        haes_aesni_test_fill(aad_two,sizeof(aad_two),0x7b);
        haes_siv_aad_t aad[2];
        aad[0].data=aad_data;
        aad[0].length=sizeof(aad_data);
        aad[1].data=aad_two;
        aad[1].length=sizeof(aad_two);
        uint8_t tag[HAES_SIV_TAG_SIZE];
        haes_siv_context_t siv;
        ok=ok && (haes_siv_set_key(&siv,siv_key,bits)==0);
        memset(work,0,sizeof(work));
        memset(tag,0,sizeof(tag));
        ok=ok && haes_siv_encrypt(&siv,aad,2,plaintext,sizeof(plaintext),work,tag);
        haes_aesni_test_append(output,work,sizeof(plaintext));
        haes_aesni_test_append(output,tag,sizeof(tag));
        memset(recovered,0,sizeof(recovered));
        ok=ok && haes_siv_decrypt(&siv,aad,2,work,sizeof(plaintext),tag,recovered);
        ok=ok && (memcmp(recovered,plaintext,sizeof(plaintext))==0);
    }

    /* EAX */
    {
        uint8_t nonce[12],aad[13],tag[HAES_EAX_TAG_SIZE];
        haes_aesni_test_fill(nonce,sizeof(nonce),0x7d);
        haes_aesni_test_fill(aad,sizeof(aad),0x7f);
        haes_eax_context_t eax;
        ok=ok && (haes_eax_set_key(&eax,key,bits)==0);
        memset(work,0,sizeof(work));
        memset(tag,0,sizeof(tag));
        ok=ok && haes_eax_encrypt(&eax,nonce,sizeof(nonce),aad,sizeof(aad),plaintext,sizeof(plaintext),work,tag);
        haes_aesni_test_append(output,work,sizeof(plaintext));
        haes_aesni_test_append(output,tag,sizeof(tag));
        memset(recovered,0,sizeof(recovered));
        ok=ok && haes_eax_decrypt(&eax,nonce,sizeof(nonce),aad,sizeof(aad),work,sizeof(plaintext),tag,recovered);
        ok=ok && (memcmp(recovered,plaintext,sizeof(plaintext))==0);
    }

    /* OCB */
    {
        uint8_t nonce[12],aad[13],tag[16];
        haes_aesni_test_fill(nonce,sizeof(nonce),0x81);
        haes_aesni_test_fill(aad,sizeof(aad),0x83);
        haes_ocb_context_t ocb;
        ok=ok && (haes_ocb_set_key(&ocb,key,bits)==0);
        memset(work,0,sizeof(work));
        memset(tag,0,sizeof(tag));
        ok=ok && haes_ocb_encrypt(&ocb,nonce,sizeof(nonce),aad,sizeof(aad),plaintext,sizeof(plaintext),work,tag,sizeof(tag));
        haes_aesni_test_append(output,work,sizeof(plaintext));
        haes_aesni_test_append(output,tag,sizeof(tag));
        memset(recovered,0,sizeof(recovered));
        ok=ok && haes_ocb_decrypt(&ocb,nonce,sizeof(nonce),aad,sizeof(aad),work,sizeof(plaintext),tag,sizeof(tag),recovered);
        ok=ok && (memcmp(recovered,plaintext,sizeof(plaintext))==0);
    }

    /* GCM-SIV */
    {
        uint8_t nonce[HAES_GCM_SIV_NONCE_SIZE],aad[13],tag[HAES_GCM_SIV_TAG_SIZE];
        haes_aesni_test_fill(nonce,sizeof(nonce),0x85);
        haes_aesni_test_fill(aad,sizeof(aad),0x87);
        haes_gcm_siv_context_t gcm_siv;
        ok=ok && (haes_gcm_siv_set_key(&gcm_siv,key,bits)==0);
        memset(work,0,sizeof(work));
        memset(tag,0,sizeof(tag));
        ok=ok && haes_gcm_siv_encrypt(&gcm_siv,nonce,aad,sizeof(aad),plaintext,sizeof(plaintext),work,tag);
        haes_aesni_test_append(output,work,sizeof(plaintext));
        haes_aesni_test_append(output,tag,sizeof(tag));
        memset(recovered,0,sizeof(recovered));
        ok=ok && haes_gcm_siv_decrypt(&gcm_siv,nonce,aad,sizeof(aad),work,sizeof(plaintext),tag,recovered);
        ok=ok && (memcmp(recovered,plaintext,sizeof(plaintext))==0);
    }

    /* GMAC / CMAC */
    {
        uint8_t nonce[12],aad[13],tag[16],mac[HCMAC_BLOCK_SIZE];
        haes_aesni_test_fill(nonce,sizeof(nonce),0x89);
        haes_aesni_test_fill(aad,sizeof(aad),0x8b);
        memset(tag,0,sizeof(tag));
        ok=ok && (hgmac(key,key_length,nonce,sizeof(nonce),aad,sizeof(aad),tag)==0);
        haes_aesni_test_append(output,tag,sizeof(tag));
        memset(mac,0,sizeof(mac));
        ok=ok && (hcmac(key,key_length,plaintext,sizeof(plaintext),mac)==0);
        haes_aesni_test_append(output,mac,sizeof(mac));
    }

    /* CBC-HMAC (Encrypt-then-MAC) */
    {
        uint8_t mac_key[16],cbc_iv[16],header[5]= {0x17,0x03,0x03,0x00,0x30};
        uint8_t record[128];
        size_t record_length=0,plaintext_length=0;
        haes_aesni_test_fill(mac_key,sizeof(mac_key),0x8d);
        haes_aesni_test_fill(cbc_iv,sizeof(cbc_iv),0x8f);
        haes_cbc_hmac_context_t cbc_hmac;
        memset(&cbc_hmac,0,sizeof(cbc_hmac));
        ok=ok && (haes_cbc_hmac_sha256_set_key(&cbc_hmac,key,bits,mac_key,sizeof(mac_key))==0);
        ok=ok && (haes_cbc_hmac_set_encrypt_then_mac(&cbc_hmac,true)==0);
        memset(record,0,sizeof(record));
        ok=ok && haes_cbc_hmac_encrypt(&cbc_hmac,cbc_iv,0x0102030405060708ULL,header,plaintext,sizeof(plaintext),record,&record_length,sizeof(record));
        ok=ok && (record_length>0);
        haes_aesni_test_append(output,record,record_length);
        memset(recovered,0,sizeof(recovered));
        ok=ok && haes_cbc_hmac_decrypt(&cbc_hmac,record,record_length,0x0102030405060708ULL,header,recovered,&plaintext_length,sizeof(recovered));
        ok=ok && (plaintext_length==sizeof(plaintext)) && (memcmp(recovered,plaintext,sizeof(plaintext))==0);
    }

    /* 密钥包装 */
    {
        uint8_t wrapped[40],unwrapped[40];
        size_t wrapped_length=0,unwrapped_length=0;
        ok=ok && (haes_wrap_key(key,bits,plaintext,32,wrapped,&wrapped_length)==0);
        haes_aesni_test_append(output,wrapped,wrapped_length);
        ok=ok && (haes_unwrap_key(key,bits,wrapped,wrapped_length,unwrapped,&unwrapped_length)==0);
        ok=ok && (unwrapped_length==32) && (memcmp(unwrapped,plaintext,32)==0);
    }

    return ok;
}

static bool haes_aesni_test_mode_consistency(void)
{
    bool ok=true;
    size_t total_bytes=0;
    for(int bits=128; bits<=256; bits+=64)
    {
        std::vector<uint8_t> auto_output;
        std::vector<uint8_t> software_output;
        ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_AUTO)==0);
        haes_aesni_test_state_t before;
        haes_aesni_test_get_state(&before);
        bool hardware_active=(before.flags&HAES_AESNI_TEST_FLAG_HARDWARE_ACTIVE)!=0;
        haes_aesni_test_reset_counts();
        ok=ok && haes_aesni_test_run_suite(bits,auto_output);
        haes_aesni_test_state_t auto_state;
        haes_aesni_test_get_state(&auto_state);
        if(hardware_active)
        {
            ok=ok && (auto_state.hw_key_encrypt_count>0) && (auto_state.hw_key_decrypt_count>0)
               && (auto_state.hw_encrypt_count>0) && (auto_state.hw_decrypt_count>0)
               && (auto_state.sw_key_encrypt_count==0) && (auto_state.sw_key_decrypt_count==0)
               && (auto_state.sw_encrypt_count==0) && (auto_state.sw_decrypt_count==0);
        }
        else
        {
            ok=ok && (auto_state.hw_key_encrypt_count==0) && (auto_state.hw_key_decrypt_count==0)
               && (auto_state.hw_encrypt_count==0) && (auto_state.hw_decrypt_count==0)
               && (auto_state.sw_key_encrypt_count>0) && (auto_state.sw_key_decrypt_count>0)
               && (auto_state.sw_encrypt_count>0) && (auto_state.sw_decrypt_count>0);
        }

        ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_SOFTWARE)==0);
        haes_aesni_test_reset_counts();
        ok=ok && haes_aesni_test_run_suite(bits,software_output);
        haes_aesni_test_state_t sw_state;
        haes_aesni_test_get_state(&sw_state);
        ok=ok && (sw_state.hw_key_encrypt_count==0) && (sw_state.hw_key_decrypt_count==0)
           && (sw_state.hw_encrypt_count==0) && (sw_state.hw_decrypt_count==0)
           && (sw_state.sw_key_encrypt_count>0) && (sw_state.sw_key_decrypt_count>0)
           && (sw_state.sw_encrypt_count>0) && (sw_state.sw_decrypt_count>0);
        ok=ok && (auto_output==software_output);
        total_bytes+=auto_output.size();
    }
    ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_AUTO)==0);
    printf("hcrypto aesni mode consistency: %s (%u bytes compared)\r\n",ok?"ok":"failed",(unsigned int)total_bytes);
    return ok;
}

static bool haes_aesni_test_runtime_selection(void)
{
    bool ok=true;
    haes_aesni_test_state_t state;
    ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_AUTO)==0);
    haes_aesni_test_get_state(&state);
    bool config_enabled=haes_aesni_test_config_enabled();
    bool cpu_supported=haes_aesni_test_cpu_supported();
    bool hardware_active=(state.flags&HAES_AESNI_TEST_FLAG_HARDWARE_ACTIVE)!=0;
    ok=ok && (state.path_mode==(uint32_t)HAES_AESNI_TEST_PATH_AUTO);
    if(!config_enabled)
    {
        ok=ok && !cpu_supported && !hardware_active;
        ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_HARDWARE)!=0);
    }
    else if(!cpu_supported)
    {
        ok=ok && !hardware_active;
        ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_HARDWARE)!=0);
    }
    else
    {
        ok=ok && hardware_active;
        ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_SOFTWARE)==0);
        haes_aesni_test_get_state(&state);
        ok=ok && ((state.flags&HAES_AESNI_TEST_FLAG_HARDWARE_ACTIVE)==0);
        ok=ok && (state.path_mode==(uint32_t)HAES_AESNI_TEST_PATH_SOFTWARE);
        ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_HARDWARE)==0);
        haes_aesni_test_get_state(&state);
        ok=ok && ((state.flags&HAES_AESNI_TEST_FLAG_HARDWARE_ACTIVE)!=0);
        ok=ok && (state.path_mode==(uint32_t)HAES_AESNI_TEST_PATH_HARDWARE);
    }
    ok=ok && (haes_aesni_test_set_path((haes_aesni_test_path_t)99)!=0);
    ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_AUTO)==0);
    printf("hcrypto aesni runtime selection: %s (config=%d cpu=%d hw=%d)\r\n",ok?"ok":"failed",config_enabled?1:0,cpu_supported?1:0,hardware_active?1:0);
    return ok;
}

static bool haes_aesni_test_invalid_parameters(void)
{
    uint8_t key[32];
    haes_aesni_test_fill(key,sizeof(key),0x11);
    bool ok=true;
    haes_key_t key_ctx;
    uint8_t in[16]= {0},out[16]= {0};

    memset(&key_ctx,0,sizeof(key_ctx));
    ok=ok && (haes_set_encrypt_key(NULL,128,&key_ctx)==-1);
    ok=ok && (haes_set_encrypt_key(key,128,NULL)==-1);
    ok=ok && (haes_set_encrypt_key(key,100,&key_ctx)==-2);
    ok=ok && (haes_set_decrypt_key(NULL,128,&key_ctx)==-1);
    ok=ok && (haes_set_decrypt_key(key,128,NULL)==-1);
    ok=ok && (haes_set_decrypt_key(key,100,&key_ctx)==-2);
    haes_encrypt(NULL,out,&key_ctx);
    haes_encrypt(in,NULL,&key_ctx);
    haes_encrypt(in,out,NULL);
    haes_decrypt(NULL,out,&key_ctx);
    haes_decrypt(in,NULL,&key_ctx);
    haes_decrypt(in,out,NULL);

    /* 重复初始化覆盖旧密钥 */
    uint8_t key_alt[32];
    haes_aesni_test_fill(key_alt,sizeof(key_alt),0x22);
    for(int pass=0; pass<2; pass++)
    {
        if(pass==0)
        {
            ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_AUTO)==0);
        }
        else
        {
            ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_SOFTWARE)==0);
        }
        haes_key_t reused,fresh;
        memset(&reused,0,sizeof(reused));
        memset(&fresh,0,sizeof(fresh));
        ok=ok && (haes_set_encrypt_key(key,128,&reused)==0);
        ok=ok && (haes_set_encrypt_key(key_alt,256,&reused)==0);
        ok=ok && (haes_set_encrypt_key(key_alt,256,&fresh)==0);
        ok=ok && (memcmp(&reused,&fresh,sizeof(reused))==0);
        haes_encrypt(in,out,&reused);
        uint8_t expected[16];
        haes_encrypt(in,expected,&fresh);
        ok=ok && (memcmp(out,expected,sizeof(out))==0);
    }

    /* 非法密钥参数清零AEAD上下文 */
    haes_gcm_context_t gcm;
    memset(&gcm,0xaa,sizeof(gcm));
    ok=ok && (haes_gcm_set_key(&gcm,key,100)!=0);
    for(size_t i=0; i<sizeof(gcm); i++)
    {
        ok=ok && (((const uint8_t *)&gcm)[i]==0);
    }
    memset(&gcm,0xaa,sizeof(gcm));
    ok=ok && (haes_gcm_set_key(&gcm,NULL,128)!=0);
    for(size_t i=0; i<sizeof(gcm); i++)
    {
        ok=ok && (((const uint8_t *)&gcm)[i]==0);
    }
    ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_AUTO)==0);
    printf("hcrypto aesni invalid parameters: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool haes_aesni_test_xts_key_state(void)
{
    uint8_t key[32],tweak[16],data[32],output[32],recovered[32];
    haes_aesni_test_fill(key,sizeof(key),0x41);
    haes_aesni_test_fill(tweak,sizeof(tweak),0x43);
    haes_aesni_test_fill(data,sizeof(data),0x45);
    bool ok=true;
    haes_aesni_test_path_t paths[3]={HAES_AESNI_TEST_PATH_AUTO,HAES_AESNI_TEST_PATH_SOFTWARE,HAES_AESNI_TEST_PATH_HARDWARE};
    for(size_t p=0; p<sizeof(paths)/sizeof(paths[0]); p++)
    {
        if((paths[p]==HAES_AESNI_TEST_PATH_HARDWARE) && !haes_aesni_test_hardware_available())
        {
            continue;
        }
        ok=ok && (haes_aesni_test_set_path(paths[p])==0);
        haes_xts_context_t zero_ctx;
        memset(&zero_ctx,0,sizeof(zero_ctx));
        memset(output,0xAA,sizeof(output));
        ok=ok && (haes_xts_encrypt_ex(data,output,sizeof(output),&zero_ctx,tweak)==-1);
        for(size_t i=0; i<sizeof(output); i++) ok=ok && (output[i]==0);
        memset(output,0xAA,sizeof(output));
        ok=ok && (haes_xts_decrypt_ex(data,output,sizeof(output),&zero_ctx,tweak)==-1);
        for(size_t i=0; i<sizeof(output); i++) ok=ok && (output[i]==0);
        haes_xts_context_t ctx;
        memset(&ctx,0xAA,sizeof(ctx));
        ok=ok && (haes_xts_set_key(&ctx,key,192)==-1);
        for(size_t i=0; i<sizeof(ctx); i++) ok=ok && (((const uint8_t *)&ctx)[i]==0);
        memset(output,0xAA,sizeof(output));
        ok=ok && (haes_xts_encrypt_ex(data,output,sizeof(output),&ctx,tweak)==-1);
        for(size_t i=0; i<sizeof(output); i++) ok=ok && (output[i]==0);
        ok=ok && (haes_xts_set_key(&ctx,key,128)==0)
             && (haes_xts_encrypt_ex(data,output,sizeof(output),&ctx,tweak)==0)
             && (haes_xts_decrypt_ex(output,recovered,sizeof(recovered),&ctx,tweak)==0)
             && (memcmp(recovered,data,sizeof(data))==0);
    }
    ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_AUTO)==0);
    printf("hcrypto aesni xts key state: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool haes_aesni_test_threads(void)
{
    const size_t thread_count=4;
    const size_t iterations=64;
    uint8_t key[16],iv[16],plaintext[53],expected_ctr[53];
    haes_aesni_test_fill(key,sizeof(key),0x35);
    haes_aesni_test_fill(iv,sizeof(iv),0x37);
    haes_aesni_test_fill(plaintext,sizeof(plaintext),0x39);
    for(size_t i=0; i<sizeof(key); i++)
    {
        key[i]=(uint8_t)(0x40+i*7);
    }
    for(size_t i=0; i<sizeof(iv); i++)
    {
        iv[i]=(uint8_t)(0x80+i*3);
    }
    for(size_t i=0; i<sizeof(plaintext); i++)
    {
        plaintext[i]=(uint8_t)(0x17u*i+0x5du);
    }

    bool ok=true;
    for(int pass=0; pass<2; pass++)
    {
        if(pass==1 && !haes_aesni_test_hardware_available())
        {
            continue;
        }
        if(pass==0)
        {
            ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_SOFTWARE)==0);
        }
        else
        {
            ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_AUTO)==0);
        }
        haes_key_t shared_key;
        memset(&shared_key,0,sizeof(shared_key));
        ok=ok && (haes_set_encrypt_key(key,128,&shared_key)==0);
        uint8_t chain[16];
        memcpy(chain,iv,sizeof(chain));
        memset(expected_ctr,0,sizeof(expected_ctr));
        ok=ok && (haes_ctr_crypt_ex(plaintext,expected_ctr,sizeof(plaintext),&shared_key,chain)==0);

        haes_aesni_test_reset_counts();
        std::atomic<bool> thread_ok(true);
        std::vector<std::thread> workers;
        for(size_t t=0; t<thread_count; t++)
        {
            workers.emplace_back([&]()
            {
                bool local_ok=true;
                for(size_t i=0; i<iterations; i++)
                {
                    uint8_t work_iv[16];
                    uint8_t output[53];
                    memcpy(work_iv,iv,sizeof(work_iv));
                    memset(output,0,sizeof(output));
                    local_ok=local_ok && (haes_ctr_crypt_ex(plaintext,output,sizeof(plaintext),&shared_key,work_iv)==0);
                    local_ok=local_ok && (memcmp(output,expected_ctr,sizeof(expected_ctr))==0);
                    haes_key_t local_key;
                    memset(&local_key,0,sizeof(local_key));
                    memcpy(work_iv,iv,sizeof(work_iv));
                    local_ok=local_ok && (haes_set_encrypt_key(key,128,&local_key)==0);
                    local_ok=local_ok && (haes_ctr_crypt_ex(plaintext,output,sizeof(plaintext),&local_key,work_iv)==0);
                    local_ok=local_ok && (memcmp(output,expected_ctr,sizeof(expected_ctr))==0);
                }
                if(!local_ok)
                {
                    thread_ok.store(false);
                }
            });
        }
        for(auto& worker:workers)
        {
            worker.join();
        }
        ok=ok && thread_ok.load();
        haes_aesni_test_state_t state;
        haes_aesni_test_get_state(&state);
        if(pass==1)
        {
            ok=ok && (state.hw_encrypt_count>0) && (state.hw_key_encrypt_count>0)
               && (state.sw_encrypt_count==0);
        }
        else
        {
            ok=ok && (state.hw_encrypt_count==0) && (state.sw_encrypt_count>0);
        }
    }
    ok=ok && (haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_AUTO)==0);
    printf("hcrypto aesni threads: %s\r\n",ok?"ok":"failed");
    return ok;
}

static void haes_aesni_test_benchmark(void)
{
    if(!haes_aesni_test_hardware_available())
    {
        haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_AUTO);
        printf("hcrypto aesni benchmark: hardware unavailable, software only\r\n");
        return;
    }
    const size_t buffer_size=64*1024;
    const size_t rounds=64;
    std::vector<uint8_t> input(buffer_size);
    std::vector<uint8_t> output(buffer_size);
    haes_aesni_test_fill(input.data(),input.size(),0x51);
    uint8_t key[16],iv[16];
    haes_aesni_test_fill(key,sizeof(key),0x53);
    haes_aesni_test_fill(iv,sizeof(iv),0x55);
    haes_key_t key_ctx;
    memset(&key_ctx,0,sizeof(key_ctx));
    haes_set_encrypt_key(key,128,&key_ctx);

    auto measure=[&](haes_aesni_test_path_t path)->double
    {
        haes_aesni_test_set_path(path);
        uint8_t chain[16];
        memcpy(chain,iv,sizeof(chain));
        auto start=std::chrono::steady_clock::now();
        for(size_t r=0; r<rounds; r++)
        {
            memcpy(chain,iv,sizeof(chain));
            haes_ctr_crypt(input.data(),output.data(),input.size(),&key_ctx,chain);
        }
        auto end=std::chrono::steady_clock::now();
        volatile uint8_t sink=output[0];
        (void)sink;
        double seconds=std::chrono::duration<double>(end-start).count();
        if(seconds<=0.0)
        {
            seconds=1e-9;
        }
        double total_mb=((double)buffer_size*(double)rounds)/(1024.0*1024.0);
        return total_mb/seconds;
    };
    double sw_speed=measure(HAES_AESNI_TEST_PATH_SOFTWARE);
    double hw_speed=measure(HAES_AESNI_TEST_PATH_HARDWARE);
    haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_AUTO);
    printf("hcrypto aesni benchmark: aes128-ctr sw=%.1f MB/s hw=%.1f MB/s speedup=%.2fx\r\n",
           sw_speed,hw_speed,hw_speed/sw_speed);
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=haes_aesni_test_runtime_selection() && ok;
    ok=haes_aesni_test_key_schedule_and_kat() && ok;
    ok=haes_aesni_test_mode_consistency() && ok;
    ok=haes_aesni_test_invalid_parameters() && ok;
    ok=haes_aesni_test_xts_key_state() && ok;
    ok=haes_aesni_test_threads() && ok;
    haes_aesni_test_set_path(HAES_AESNI_TEST_PATH_AUTO);
    haes_aesni_test_benchmark();
    return ok?0:1;
}
