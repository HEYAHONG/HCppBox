/*
 * hbox 单元测试
 * Kerberos 5 KDF(RFC 3961)测试，向量来自OpenSSL evpkdf_krb5.txt。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool krb5kdf_test_from_hex(const char *hex,std::vector<uint8_t> &output)
{
    size_t length=strlen(hex);
    if((length%2)!=0)
    {
        return false;
    }
    output.resize(length/2);
    for(size_t i=0; i<output.size(); i++)
    {
        unsigned int value=0;
        if(sscanf(&hex[i*2],"%02x",&value)!=1)
        {
            return false;
        }
        output[i]=(uint8_t)value;
    }
    return true;
}

static bool krb5kdf_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

int hkrb5kdf_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    struct krb5_vector_t
    {
        hkrb5kdf_cipher_t cipher;
        const char *key;
        const char *constant;
        const char *output;
    };
    static const krb5_vector_t vectors[]=
    {
        {HKRB5KDF_CIPHER_DES3_CBC,"dce06b1f64c857a11c3db57c51899b2cc1791008ce973b92","0000000155","925179d04591a79b5d3192c4a7e9c289b049c71f6ee604cd"},
        {HKRB5KDF_CIPHER_DES3_CBC,"5e13d31c70ef765746578531cb51c15bf11ca82c97cee9f2","00000001aa","9e58e5a146d9942a101c469845d67a20e3c4259ed913f207"},
        {HKRB5KDF_CIPHER_DES3_CBC,"98e6fd8a04a4b6859b75a176540b9752bad3ecd610a252bc","0000000155","13fef80d763e94ec6d13fd2ca1d085070249dad39808eabf"},
        {HKRB5KDF_CIPHER_AES128_CBC,"42263C6E89F4FC28B8DF68EE09799F15","0000000299","34280A382BC92769B2DA2F9EF066854B"},
        {HKRB5KDF_CIPHER_AES128_CBC,"42263C6E89F4FC28B8DF68EE09799F15","00000002AA","5B14FC4E250E14DDF9DCCF1AF6674F53"},
        {HKRB5KDF_CIPHER_AES256_CBC,"FE697B52BC0D3CE14432BA036A92E65BBB52280990A2FA27883998D72AF30161","0000000299","BFAB388BDCB238E9F9C98D6A878304F04D30C82556375AC507A7A852790F4674"},
        {HKRB5KDF_CIPHER_DES3_CBC,"dce06b1f64c857a11c3db57c51899b2cc1791008ce973b92","0000000155","935079d14490a75c3093c4a6e8c3b049c71e6ee705"}
    };

    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        std::vector<uint8_t> key,constant,expected,actual;
        bool match=krb5kdf_test_from_hex(vectors[i].key,key)
                   &&krb5kdf_test_from_hex(vectors[i].constant,constant)
                   &&krb5kdf_test_from_hex(vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hkrb5kdf(vectors[i].cipher,key.data(),key.size(),constant.data(),constant.size(),actual.data(),actual.size())==0)
              &&krb5kdf_test_equal(expected,actual.data(),actual.size());
        printf("krb5kdf vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    {
        uint8_t key[24]= {0};
        uint8_t constant[8]= {0};
        uint8_t output[32];
        bool match=true;
        match=match&&(hkrb5kdf((hkrb5kdf_cipher_t)0,key,sizeof(key),constant,5,output,24)!=0);
        match=match&&(hkrb5kdf(HKRB5KDF_CIPHER_DES3_CBC,key,23,constant,5,output,24)!=0);
        match=match&&(hkrb5kdf(HKRB5KDF_CIPHER_DES3_CBC,key,sizeof(key),NULL,0,output,24)!=0);
        match=match&&(hkrb5kdf(HKRB5KDF_CIPHER_DES3_CBC,key,sizeof(key),constant,0,output,24)!=0);
        match=match&&(hkrb5kdf(HKRB5KDF_CIPHER_DES3_CBC,key,sizeof(key),constant,9,output,24)!=0);
        match=match&&(hkrb5kdf(HKRB5KDF_CIPHER_DES3_CBC,key,sizeof(key),constant,5,output,22)!=0);
        match=match&&(hkrb5kdf(HKRB5KDF_CIPHER_AES128_CBC,key,24,constant,5,output,16)!=0);
        match=match&&(hkrb5kdf(HKRB5KDF_CIPHER_AES128_CBC,key,16,constant,5,NULL,16)!=0);
        match=match&&(hkrb5kdf(HKRB5KDF_CIPHER_AES128_CBC,key,16,constant,5,output,0)!=0);
        printf("krb5kdf error parameters: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hkrb5kdf_test(argc,argv);
}
