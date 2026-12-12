/*
 * hbox 单元测试
 * IKEv2 KDF(RFC 7296)测试，向量来自OpenSSL evpkdf_ikev2.txt。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"

static bool ikev2kdf_test_from_hex(const char *hex,std::vector<uint8_t> &output)
{
    if(hex==NULL)
    {
        output.clear();
        return true;
    }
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

static bool ikev2kdf_test_equal(const std::vector<uint8_t> &expected,const uint8_t *actual,size_t actual_length)
{
    return (expected.size()==actual_length)&&((actual_length==0)||(memcmp(expected.data(),actual,actual_length)==0));
}

int hikev2kdf_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    static const char *ni="3651FEF5C9C35E93";
    static const char *nr="C09A8B90A3F04D59";
    static const char *secret1="D084A30166A50FB7325C3960874A839449EF9741C2F4F947D0201DD8C1269273D79509F37E3CA3EB4FA2FE2A28254E289CD3F34DAD4EB4DF1A07685A4B8A94FA61E2491F7598B3CE65547FF133B3F63D1AC4175EAA695033F3CEDB026A6873A36455172A8540B8A5D23A0143BED0390EE49B168269D75FFFEE9FB62BE965993C";
    static const char *secret2="52F00AB174C25D5B7139AE5FF4E8E9EDDEE5992D2E36ADF8A559FFD90DAB1442E4FBE429D320C0F33552A17D1557FA41EA70E8FB916C4FA27ED52B5F8EBD8461AFA78F1159159A64055AC5F6319E29C28EAE58CBC6847770F32C3FED1D04750484F854790F95E9EC01BC5BC461F24966462E359511329305038E94DEB6DD42C2";
    static const char *seed="EFAA7AB0EAA85A3D0BE2100CD4B6FE00FF5025A9EAFDDB3EF518E9F0D3FE60E6";
    static const char *sk_d="462B9DD525D4FD71169174272779E704BAF62C6231779AE9EFE8C58B21916B42";

    struct ikev2_vector_t
    {
        hikev2kdf_mode_t mode;
        const char *secret;
        const char *key;
        const char *spii;
        const char *spir;
        const char *output;
    };
    static const ikev2_vector_t vectors[]=
    {
        {HIKEV2KDF_MODE_GEN,secret1,NULL,NULL,NULL,"EFAA7AB0EAA85A3D0BE2100CD4B6FE00FF5025A9EAFDDB3EF518E9F0D3FE60E6"},
        {HIKEV2KDF_MODE_DKM,NULL,seed,"8E5C3AE507221684","B1F201BB155C3ACD","462B9DD525D4FD71169174272779E704BAF62C6231779AE9EFE8C58B21916B42010164AF2111EBD762F6916CA9A6F0EE05C8B320E4EE27705521DE2589ADEA1878F1A551738AF7C88DC4F0BB0C096A3F7D1F1A670FC79F49F678D60D665BB3710C8657F03BA9F62B9A818D7A228968C506E237AE9502AA6DB395C61EA6A3E79504F86B7368BFB5423DF79E48809BBCCD49FD826D024F63D7C2A5566400A12E736AA034510428F5EA008FE2FC16886FA388274EA6C2B4FCFC6141BF04F8207EF8AFC224EA1059CB220DC0B23AC0E4CCDA495A4E131B1D56E223ABA5A48E8ED1F5"},
        {HIKEV2KDF_MODE_DKM,NULL,sk_d,NULL,NULL,"23647677E7D403FA1E3006F19840AEE18AD9FECC4215814C4131BDEBA98433D8B0E31BFBBDDF822ABCCE5E06486AA388022B75E27E1E68AA5983028B65282C730C5D49EF7606770376CFDEC41F7CC435D816029989BC353D3B67B9FD1168DDCB8978850DA9B752AEE6A30D0086D2C4D74EC0E03648A0DAD334FAF5FE88084E67B0F3E8FEE8B5E1BD3850DB540F1FB8CFFE23C9E92CDA209373F354880C246C753E2A0ECA9CB73B9910A8531C4010E6768FA29F909E60AF777FED6E739C3CFDA03467E915D6F03FCE9C41F5F9D578F8912D66A75457E79EE1D5BCC2BE5C2F9BAE"},
        {HIKEV2KDF_MODE_DKM,secret2,sk_d,NULL,NULL,"6A919387A5FA2835FE8A8237E4A14845BD2B9930DB87EFF7ADF268F62186004902DBA9AA942D0259A0EDC4120B932A503865B57BA8FB88117EF5DF7B26799CD8BA37AA5438108CB1A4FE117907C9D0597B708C3F11151FEFD624D2317202B7C81430600E6FCBB6E1A8DF2B4861EF2363D53DE1BE69057B0CF6634A7E7BFA97B3C2810623E2BD6757738777177036E9C3A39794456954BD41FC444A12507AB9CAC69A0540D13C29DB8510F566A691691BAA2D9569DACC990D56A454BB444BCBBE8751B0550A5278812FC5AB4F28990DD6D608538D7DDDE24DC81BDAACA7751FDE"},
        {HIKEV2KDF_MODE_REKEY,secret2,sk_d,NULL,NULL,"90722C42BD849E9B72D240FC254174270FA8295DE6F0338DAFC303A9EC104F12"}
    };

    std::vector<uint8_t> ni_bytes,nr_bytes;
    bool base_ok=ikev2kdf_test_from_hex(ni,ni_bytes)&&ikev2kdf_test_from_hex(nr,nr_bytes);
    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        std::vector<uint8_t> secret,key,spii,spir,expected,actual;
        bool match=base_ok
                   &&ikev2kdf_test_from_hex(vectors[i].secret,secret)
                   &&ikev2kdf_test_from_hex(vectors[i].key,key)
                   &&ikev2kdf_test_from_hex(vectors[i].spii,spii)
                   &&ikev2kdf_test_from_hex(vectors[i].spir,spir)
                   &&ikev2kdf_test_from_hex(vectors[i].output,expected);
        actual.resize(expected.size());
        match=match
              &&(hikev2kdf(HHKDF_HASH_SHA256,vectors[i].mode,ni_bytes.data(),ni_bytes.size(),nr_bytes.data(),nr_bytes.size(),secret.empty()?NULL:secret.data(),secret.size(),key.empty()?NULL:key.data(),key.size(),spii.empty()?NULL:spii.data(),spii.size(),spir.empty()?NULL:spir.data(),spir.size(),actual.data(),actual.size())==0)
              &&ikev2kdf_test_equal(expected,actual.data(),actual.size());
        printf("ikev2kdf vector %zu: %s\r\n",i,match?"ok":"failed");
        ok=ok&&match;
    }

    {
        uint8_t ni_buf[8]= {0};
        uint8_t nr_buf[8]= {0};
        uint8_t secret_buf[128]= {0};
        uint8_t key_buf[32]= {0};
        uint8_t spi_buf[8]= {0};
        uint8_t output[64];
        bool match=true;
        match=match&&(hikev2kdf((hhkdf_hash_t)0,HIKEV2KDF_MODE_GEN,ni_buf,sizeof(ni_buf),nr_buf,sizeof(nr_buf),secret_buf,sizeof(secret_buf),NULL,0,NULL,0,NULL,0,output,32)!=0);
        match=match&&(hikev2kdf(HHKDF_HASH_SHA256,(hikev2kdf_mode_t)3,ni_buf,sizeof(ni_buf),nr_buf,sizeof(nr_buf),secret_buf,sizeof(secret_buf),NULL,0,NULL,0,NULL,0,output,32)!=0);
        match=match&&(hikev2kdf(HHKDF_HASH_SHA256,HIKEV2KDF_MODE_GEN,NULL,0,nr_buf,sizeof(nr_buf),secret_buf,sizeof(secret_buf),NULL,0,NULL,0,NULL,0,output,32)!=0);
        match=match&&(hikev2kdf(HHKDF_HASH_SHA256,HIKEV2KDF_MODE_GEN,ni_buf,sizeof(ni_buf),nr_buf,sizeof(nr_buf),NULL,0,NULL,0,NULL,0,NULL,0,output,32)!=0);
        match=match&&(hikev2kdf(HHKDF_HASH_SHA256,HIKEV2KDF_MODE_GEN,ni_buf,sizeof(ni_buf),nr_buf,sizeof(nr_buf),secret_buf,sizeof(secret_buf),NULL,0,NULL,0,NULL,0,output,16)!=0);
        match=match&&(hikev2kdf(HHKDF_HASH_SHA256,HIKEV2KDF_MODE_GEN,ni_buf,sizeof(ni_buf),nr_buf,sizeof(nr_buf),secret_buf,27,NULL,0,NULL,0,NULL,0,output,32)!=0);
        match=match&&(hikev2kdf(HHKDF_HASH_SHA256,HIKEV2KDF_MODE_REKEY,ni_buf,sizeof(ni_buf),nr_buf,sizeof(nr_buf),secret_buf,sizeof(secret_buf),key_buf,16,NULL,0,NULL,0,output,32)!=0);
        match=match&&(hikev2kdf(HHKDF_HASH_SHA256,HIKEV2KDF_MODE_DKM,ni_buf,sizeof(ni_buf),nr_buf,sizeof(nr_buf),NULL,0,key_buf,sizeof(key_buf),spi_buf,sizeof(spi_buf),NULL,0,output,32)!=0);
        match=match&&(hikev2kdf(HHKDF_HASH_SHA256,HIKEV2KDF_MODE_DKM,ni_buf,sizeof(ni_buf),nr_buf,sizeof(nr_buf),secret_buf,sizeof(secret_buf),key_buf,sizeof(key_buf),spi_buf,sizeof(spi_buf),spi_buf,sizeof(spi_buf),output,32)!=0);
        std::vector<uint8_t> too_long(HIKEV2KDF_MAX_DKM_LENGTH+1);
        match=match&&(hikev2kdf(HHKDF_HASH_SHA256,HIKEV2KDF_MODE_DKM,ni_buf,sizeof(ni_buf),nr_buf,sizeof(nr_buf),NULL,0,key_buf,sizeof(key_buf),NULL,0,NULL,0,too_long.data(),too_long.size())!=0);
        match=match&&(hikev2kdf(HHKDF_HASH_SHA256,HIKEV2KDF_MODE_GEN,ni_buf,sizeof(ni_buf),nr_buf,sizeof(nr_buf),secret_buf,sizeof(secret_buf),NULL,0,NULL,0,NULL,0,NULL,32)!=0);
        printf("ikev2kdf error parameters: %s\r\n",match?"ok":"failed");
        ok=ok&&match;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hikev2kdf_test(argc,argv);
}
