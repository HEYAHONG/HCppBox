/*
 * hrsa_kem 单元测试
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hbox.h"

static bool hrsa_kem_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hrsa_kem_test_load_key(hrsa_key_t *key,const char *n,const char *d)
{
    memset(key,0,sizeof(*key));
    size_t n_length=strlen(n)/2;
    size_t d_length=strlen(d)/2;
    if((n_length>sizeof(key->n)) || (d_length>sizeof(key->d)))
    {
        return false;
    }
    if(!hrsa_kem_test_hex(n,key->n,n_length) || !hrsa_kem_test_hex(d,key->d,d_length))
    {
        return false;
    }
    key->n_length=n_length;
    key->d_length=d_length;
    key->e[0]=0x01;
    key->e[1]=0x00;
    key->e[2]=0x01;
    key->e_length=3;
    return true;
}

static void hrsa_kem_test_decrement(uint8_t *value,size_t length)
{
    size_t offset=length;
    while(offset>0)
    {
        offset--;
        if(value[offset]!=0)
        {
            value[offset]--;
            return;
        }
        value[offset]=0xff;
    }
}

static bool hrsa_kem_test_equals(const uint8_t *value,size_t value_length,const uint8_t *expected,size_t expected_length)
{
    return (value_length==expected_length) && (memcmp(value,expected,expected_length)==0);
}

int hrsa_kem_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    static hrsa_kem_context_t ctx;
    hrsa_key_t key2048;
    hrsa_key_t key1024;

    static const char n2048[]="cd0081ea7b2ae1ea06d59f7c73d9ffb94a09615c2e4ba7c636cef08dd3533ec3185525b015c769b99a77d6725bf9c3532a9b6e5f6627d5fb85160768d3dda9cbd35974511717dc3d309d2fc47ee41f97e32adb7f9dd864a1c4767a666ecd71bc1aacf5e7517f4b38594fea9b05e42d5ada9912008013e45316a4d9bb8ed086b88d28758bacaf922d46a868b485d239c9baeb0e2b64592710f42b2d1ea0a4b4802c0becab328f8a68b0073bdb546feea9809d2849912b390c1532bc7e29c7658f8175fae46f34332ff87bcab3e40649b98577869da0ea718353f0722754886913648760d122be676e0fc483dd20ffc31bda96a31966c9aa2e75ad03de47e1c44f";
    static const char d2048[]="60297ac7991b167a06d6b24758b8cbe208beb9b2d9ec9738bd80f90a2e35005dd7ce292d9e29ba885bd316fef1f20913bc0ac90d6b0808b2414d82104441d8624a33ce0233c8f780a48b375aff02d76712228a702484db3f9ebecccfbbee1709dba182800d949e9e4216e0bff3558388f8bd90da373a1d82743ec3fbdd1427fd16825a657a316912e8695365117ca2f845c909405fcac55f895fc15d20386c26ee78c9e99075029a178a6c1e4cf0c200e8a9cfb27e9d156f86e6c2adc22b1a84a1cd5ca5b2790875d79407c84b352395cb81cc3fed5bb043b69ede0c07204550025cee8c5f440170b6120bb48e0f747bcd8f522110850df043c428dfd1870531";
    static const char n1024[]="a8b3b284af8eb50b387034a860f146c4919f318763cd6c5598c8ae4811a1e0abc4c7e0b082d693a5e7fced675cf4668512772c0cbc64a742c6c630f533c8cc72f62ae833c40bf25842e984bb78bdbf97c0107d55bdb662f5c4e0fab9845cb5148ef7392dd3aaff93ae1e6b667bb3d4247616d4f5ba10d4cfd226de88d39f16fb";
    static const char d1024[]="53339cfdb79fc8466a655c7316aca85c55fd8f6dd898fdaf119517ef4f52e8fd8e258df93fee180fa0e4ab29693cd83b152a553d4ac4d1812b8b9fa5af0e7f55fe7304df41570926f3311f15c4d65a732c483116ee3d3d2d0af3549ad9bf7cbfb78ad884f84d5beb04724dc7369b31def37d0cf539e9cfcdd3de653729ead5d1";

    ok=(ok && hrsa_kem_test_load_key(&key2048,n2048,d2048));
    ok=(ok && hrsa_kem_test_load_key(&key1024,n1024,d1024));
    if(!ok)
    {
        printf("hcrypto rsasve: key load failed!\r\n");
        return 1;
    }

    /*
     * 固定z的确定性KAT。密文c=z^e mod n由独立计算得出。
     */
    static const char z_hex[]="01030a11181f262d343b424950575e656c737a81888f969da4abb2b9c0c7ced5dce3eaf1f8ff060d141b222930373e454c535a61686f767d848b9299a0a7aeb5bcc3cad1d8dfe6edf4fb020910171e252c333a41484f565d646b727980878e959ca3aab1b8bfc6cdd4dbe2e9f0f7fe050c131a21282f363d444b525960676e757c838a91989fa6adb4bbc2c9d0d7dee5ecf3fa01080f161d242b323940474e555c636a71787f868d949ba2a9b0b7bec5ccd3dae1e8eff6fd040b121920272e353c434a51585f666d747b828990979ea5acb3bac1c8cfd6dde4ebf2f900070e151c232a31383f464d545b626970777e858c939aa1a8afb6bdc4cbd2d9e0e7eef5";
    static const char c_hex[]="9718ee56e4c4b724303ae51c068748ff9248b6f7fe623fd75124af2e56e183b526de6cb33d4743bc2c10180a86000214d32dc243ad7616f54aa5495c6bb123aaf69ac2ac351ea8778420a8f484b86b13dba5094691dfa2a203b4d4e5518286fc184fe0e91d8b3afef4034c4183a0e53b170d8d3104af77a429edd97e20e0566b2253e94c1a6c8544041aa7f2c3d97620f4f3900e202594818d7dfa3807ce3f59282b199ceaa29d0947858b260f23346099a894658c41e2f9ddd290ebe576d933a890b18e01cf3d6a27d4bf1143f784330c71c50314c325015cbaa287bfb2e427a9bf13563f716bb18abbfeb58d178c40a7e61f08a9552352bd0d49441e8e1b46";
    {
        uint8_t z[256];
        uint8_t expected[256];
        uint8_t ciphertext[256];
        uint8_t shared_secret[256];
        size_t ciphertext_length=sizeof(ciphertext);
        size_t shared_secret_length=sizeof(shared_secret);
        bool input_ok=hrsa_kem_test_hex(z_hex,z,sizeof(z));
        input_ok=(input_ok && hrsa_kem_test_hex(c_hex,expected,sizeof(expected)));
        bool encapsulate_ok=input_ok && hrsa_kem_encapsulate_with_secret(&ctx,&key2048,z,sizeof(z),ciphertext,&ciphertext_length,shared_secret,&shared_secret_length);
        bool ciphertext_same=encapsulate_ok && hrsa_kem_test_equals(ciphertext,ciphertext_length,expected,sizeof(expected));
        bool secret_same=encapsulate_ok && hrsa_kem_test_equals(shared_secret,shared_secret_length,z,sizeof(z));
        printf("hcrypto rsasve kat: %s\r\n",(ciphertext_same && secret_same)?"ok":"failed");
        ok=(ok && ciphertext_same && secret_same);

        uint8_t recovered[256];
        size_t recovered_length=sizeof(recovered);
        bool decapsulate_ok=encapsulate_ok && hrsa_kem_decapsulate(&ctx,&key2048,ciphertext,ciphertext_length,recovered,&recovered_length);
        bool decapsulate_same=decapsulate_ok && hrsa_kem_test_equals(recovered,recovered_length,z,sizeof(z));
        printf("hcrypto rsasve decapsulate: %s\r\n",decapsulate_same?"ok":"failed");
        ok=(ok && decapsulate_same);
    }

    /*
     * 小z边界: 2与3。
     */
    static const char c_z2_hex[]="371538a89e938bbe8ae4693aa6b653b0c975a55cabbea03563975e427192d0b38d537ec9b2e0918c5524889eaf68ed401b0cbd0109c4b823178b4a3b1eb7b699884757920eea249879013b8f74bcf221370d6754924971264735aa95371a34506faee7c36541708e4a17e6052941436a890606ec5a597911795ff117e84fe06044c6e8a4ccfec9038111137eb1c8f4d1b38d4b2a539cbaf5e0c52f0e7b87ee70a260d4693f7184c47fa43e27f20d7043863a8d7133eefca3c98ab74be006037162cb0e6ff2c98f1985e01f1ae54decdc4507d1d9b1755e8e5d017021fc835dbaf1eb94cd2ff8878e2d88fc77230f6a89ae0e10bf53ac2a81d414cfe95a8e17c3";
    {
        uint8_t z[256];
        uint8_t expected[256];
        uint8_t ciphertext[256];
        uint8_t shared_secret[256];
        size_t ciphertext_length=sizeof(ciphertext);
        size_t shared_secret_length=sizeof(shared_secret);
        memset(z,0,sizeof(z));
        z[sizeof(z)-1]=2;
        bool input_ok=hrsa_kem_test_hex(c_z2_hex,expected,sizeof(expected));
        bool encapsulate_ok=input_ok && hrsa_kem_encapsulate_with_secret(&ctx,&key2048,z,sizeof(z),ciphertext,&ciphertext_length,shared_secret,&shared_secret_length);
        bool same=encapsulate_ok && hrsa_kem_test_equals(ciphertext,ciphertext_length,expected,sizeof(expected));
        uint8_t recovered[256];
        size_t recovered_length=sizeof(recovered);
        bool decapsulate_ok=encapsulate_ok && hrsa_kem_decapsulate(&ctx,&key2048,ciphertext,ciphertext_length,recovered,&recovered_length);
        bool recovered_same=decapsulate_ok && hrsa_kem_test_equals(recovered,recovered_length,z,sizeof(z));
        printf("hcrypto rsasve z=2: %s\r\n",(same && recovered_same)?"ok":"failed");
        ok=(ok && same && recovered_same);
    }

    /*
     * 随机封装/解封装自洽: 1024与2048位密钥。
     */
    {
        hrsa_key_t *keys[2]={&key1024,&key2048};
        for(size_t i=0; i<2; i++)
        {
            size_t key_bytes=hrsa_key_bits(keys[i])/8;
            uint8_t ciphertext[512];
            uint8_t shared_secret[512];
            size_t ciphertext_length=sizeof(ciphertext);
            size_t shared_secret_length=sizeof(shared_secret);
            bool encapsulate_ok=hrsa_kem_encapsulate(&ctx,keys[i],ciphertext,&ciphertext_length,shared_secret,&shared_secret_length);
            uint8_t recovered[512];
            size_t recovered_length=sizeof(recovered);
            bool decapsulate_ok=encapsulate_ok && hrsa_kem_decapsulate(&ctx,keys[i],ciphertext,ciphertext_length,recovered,&recovered_length);
            bool same=decapsulate_ok && (ciphertext_length==key_bytes) && (shared_secret_length==key_bytes)
                      && hrsa_kem_test_equals(recovered,recovered_length,shared_secret,shared_secret_length);
            printf("hcrypto rsasve roundtrip %zu bit: %s\r\n",hrsa_key_bits(keys[i]),same?"ok":"failed");
            ok=(ok && same);
        }
    }

    /*
     * 密文范围与长度检查。
     */
    {
        uint8_t z[256];
        uint8_t ciphertext[256];
        uint8_t shared_secret[256];
        size_t ciphertext_length=sizeof(ciphertext);
        size_t shared_secret_length=sizeof(shared_secret);
        bool z_ok=hrsa_kem_test_hex(z_hex,z,sizeof(z));
        bool encapsulate_ok=z_ok && hrsa_kem_encapsulate_with_secret(&ctx,&key2048,z,sizeof(z),ciphertext,&ciphertext_length,shared_secret,&shared_secret_length);
        ok=(ok && encapsulate_ok);
        if(encapsulate_ok)
        {
            uint8_t bad[256];
            uint8_t recovered[256];
            size_t recovered_length=sizeof(recovered);
            memset(bad,0,sizeof(bad));
            bool reject_zero=!hrsa_kem_decapsulate(&ctx,&key2048,bad,sizeof(bad),recovered,&recovered_length);
            memset(bad,0,sizeof(bad));
            bad[sizeof(bad)-1]=1;
            bool reject_one=!hrsa_kem_decapsulate(&ctx,&key2048,bad,sizeof(bad),recovered,&recovered_length);
            memcpy(bad,key2048.n,key2048.n_length);
            hrsa_kem_test_decrement(bad,sizeof(bad));
            bool reject_n_minus_one=!hrsa_kem_decapsulate(&ctx,&key2048,bad,sizeof(bad),recovered,&recovered_length);
            memcpy(bad,key2048.n,key2048.n_length);
            bool reject_n=!hrsa_kem_decapsulate(&ctx,&key2048,bad,sizeof(bad),recovered,&recovered_length);
            bool reject_short=!hrsa_kem_decapsulate(&ctx,&key2048,ciphertext,sizeof(ciphertext)-1,recovered,&recovered_length);
            bool reject_long=!hrsa_kem_decapsulate(&ctx,&key2048,ciphertext,sizeof(ciphertext)+1,recovered,&recovered_length);
            printf("hcrypto rsasve ciphertext range/length: %s\r\n",(reject_zero && reject_one && reject_n_minus_one && reject_n && reject_short && reject_long)?"ok":"failed");
            ok=(ok && reject_zero && reject_one && reject_n_minus_one && reject_n && reject_short && reject_long);
        }
    }

    /*
     * 错误密钥与缓冲区检查。
     */
    {
        uint8_t z[256];
        uint8_t ciphertext[256];
        uint8_t shared_secret[256];
        size_t ciphertext_length=sizeof(ciphertext);
        size_t shared_secret_length=sizeof(shared_secret);
        bool z_ok=hrsa_kem_test_hex(z_hex,z,sizeof(z));
        bool encapsulate_ok=z_ok && hrsa_kem_encapsulate_with_secret(&ctx,&key2048,z,sizeof(z),ciphertext,&ciphertext_length,shared_secret,&shared_secret_length);
        ok=(ok && encapsulate_ok);
        if(encapsulate_ok)
        {
            hrsa_key_t wrong_key=key2048;
            wrong_key.d[wrong_key.d_length-1]^=0x01;
            uint8_t recovered[256];
            size_t recovered_length=sizeof(recovered);
            bool decapsulate_ok=hrsa_kem_decapsulate(&ctx,&wrong_key,ciphertext,ciphertext_length,recovered,&recovered_length);
            bool different=decapsulate_ok && (!hrsa_kem_test_equals(recovered,recovered_length,z,sizeof(z)));
            printf("hcrypto rsasve wrong private key: %s\r\n",different?"ok":"failed");
            ok=(ok && different);

            size_t small_length=128;
            uint8_t small_ciphertext[256];
            uint8_t small_secret[256];
            bool reject_cipher_capacity=!hrsa_kem_encapsulate_with_secret(&ctx,&key2048,z,sizeof(z),small_ciphertext,&small_length,small_secret,&shared_secret_length);
            size_t secret_length=128;
            size_t cipher_length=sizeof(small_ciphertext);
            bool reject_secret_capacity=!hrsa_kem_encapsulate_with_secret(&ctx,&key2048,z,sizeof(z),small_ciphertext,&cipher_length,small_secret,&secret_length);
            size_t z_length=sizeof(z)-1;
            size_t cipher_length2=sizeof(small_ciphertext);
            size_t secret_length2=sizeof(small_secret);
            bool reject_z_length=!hrsa_kem_encapsulate_with_secret(&ctx,&key2048,z,z_length,small_ciphertext,&cipher_length2,small_secret,&secret_length2);
            size_t recover_length=128;
            bool reject_recover_capacity=!hrsa_kem_decapsulate(&ctx,&key2048,ciphertext,ciphertext_length,small_secret,&recover_length);
            printf("hcrypto rsasve buffer/length checks: %s\r\n",(reject_cipher_capacity && reject_secret_capacity && reject_z_length && reject_recover_capacity)?"ok":"failed");
            ok=(ok && reject_cipher_capacity && reject_secret_capacity && reject_z_length && reject_recover_capacity);
        }
    }

    /*
     * NULL参数检查。
     */
    {
        uint8_t buffer[512];
        size_t length=sizeof(buffer);
        size_t secret_length=sizeof(buffer);
        bool encapsulate_null_key=!hrsa_kem_encapsulate(&ctx,NULL,buffer,&length,buffer,&secret_length);
        bool encapsulate_null_ctx=!hrsa_kem_encapsulate(NULL,&key2048,buffer,&length,buffer,&secret_length);
        bool encapsulate_null_length=!hrsa_kem_encapsulate(&ctx,&key2048,buffer,NULL,buffer,&secret_length);
        bool decapsulate_null_key=!hrsa_kem_decapsulate(&ctx,NULL,buffer,sizeof(buffer),buffer,&secret_length);
        bool decapsulate_null_ciphertext=!hrsa_kem_decapsulate(&ctx,&key2048,NULL,sizeof(buffer),buffer,&secret_length);
        bool decapsulate_null_length=!hrsa_kem_decapsulate(&ctx,&key2048,buffer,sizeof(buffer),buffer,NULL);
        printf("hcrypto rsasve null arguments: %s\r\n",(encapsulate_null_key && encapsulate_null_ctx && encapsulate_null_length && decapsulate_null_key && decapsulate_null_ciphertext && decapsulate_null_length)?"ok":"failed");
        ok=(ok && encapsulate_null_key && encapsulate_null_ctx && encapsulate_null_length && decapsulate_null_key && decapsulate_null_ciphertext && decapsulate_null_length);
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hrsa_kem_test(argc,argv);
}
