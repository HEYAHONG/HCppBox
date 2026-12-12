/*
 * hbox 单元测试
 * cSHAKE（NIST SP 800-185）标准向量、增量与参数测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "hbox.h"

static bool hcshake_test_hex(const char *hex,uint8_t *output,size_t length)
{
    if(strlen(hex)!=length*2)
    {
        return false;
    }
    for(size_t i=0; i<length; i++)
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

static bool hcshake_test_check(const char *name,const uint8_t *output,const char *expected,size_t length)
{
    uint8_t value[64]= {0};
    bool ok=(length<=sizeof(value))
            && hcshake_test_hex(expected,value,length)
            && (memcmp(output,value,length)==0);
    printf("hcrypto cshake %s: %s\r\n",name,ok?"ok":"failed");
    return ok;
}

static bool hcshake_test_incremental(bool is256,const uint8_t *input,size_t length,const char *n,const char *s,size_t chunk,const char *expected,size_t expected_length)
{
    hcshake_context_t ctx;
    uint8_t output[64]= {0};
    uint8_t value[64]= {0};
    size_t nlen=(n==NULL)?0:strlen(n);
    size_t slen=(s==NULL)?0:strlen(s);
    if(expected_length>sizeof(output) || !hcshake_test_hex(expected,value,expected_length))
    {
        return false;
    }
    int ret=is256?hcshake256_starts(&ctx,(const uint8_t *)n,nlen,(const uint8_t *)s,slen)
             :hcshake128_starts(&ctx,(const uint8_t *)n,nlen,(const uint8_t *)s,slen);
    if(ret!=0)
    {
        return false;
    }
    size_t offset=0;
    while(offset<length)
    {
        size_t step=(length-offset<chunk)?(length-offset):chunk;
        ret=is256?hcshake256_update(&ctx,input+offset,step):hcshake128_update(&ctx,input+offset,step);
        if(ret!=0)
        {
            return false;
        }
        offset+=step;
    }
    ret=is256?hcshake256_finish(&ctx,output,expected_length):hcshake128_finish(&ctx,output,expected_length);
    return ret==0 && memcmp(output,value,expected_length)==0;
}

int hcshake_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    static const uint8_t short_input[]= {0x00,0x01,0x02,0x03};
    uint8_t long_input[200];
    for(size_t i=0; i<sizeof(long_input); i++)
    {
        long_input[i]=(uint8_t)i;
    }
    const char *custom="Email Signature";

    {
        uint8_t digest[64]= {0};
        bool local=(hcshake128(short_input,sizeof(short_input),NULL,0,(const uint8_t *)custom,strlen(custom),digest,32)==0)
                   && hcshake_test_check("128/short",digest,"C1C36925B6409A04F1B504FCBCA9D82B4017277CB5ED2B2065FC1D3814D5AAF5",32);
        ok=(ok && local);
    }
    {
        uint8_t digest[64]= {0};
        bool local=(hcshake128(long_input,sizeof(long_input),NULL,0,(const uint8_t *)custom,strlen(custom),digest,32)==0)
                   && hcshake_test_check("128/long",digest,"C5221D50E4F822D96A2E8881A961420F294B7B24FE3D2094BAED2C6524CC166B",32);
        ok=(ok && local);
    }
    {
        uint8_t digest[64]= {0};
        bool local=(hcshake256(short_input,sizeof(short_input),NULL,0,(const uint8_t *)custom,strlen(custom),digest,64)==0)
                   && hcshake_test_check("256/short",digest,"D008828E2B80AC9D2218FFEE1D070C48B8E4C87BFF32C9699D5B6896EEE0EDD164020E2BE0560858D9C00C037E34A96937C561A74C412BB4C746469527281C8C",64);
        ok=(ok && local);
    }
    {
        uint8_t digest[64]= {0};
        bool local=(hcshake256(long_input,sizeof(long_input),NULL,0,(const uint8_t *)custom,strlen(custom),digest,64)==0)
                   && hcshake_test_check("256/long",digest,"07DC27B11E51FBAC75BC7B3C1D983E8B4B85FB1DEFAF218912AC86430273091727F42B17ED1DF63E8EC118F04B23633C1DFB1574C8FB55CB45DA8E25AFB092BB",64);
        ok=(ok && local);
    }
    {
        static const uint8_t acvp_input[]= {0xCA,0x88,0xF7,0x08,0xFA};
        static const char *acvp_custom="`kiEF`&I))7]yq0?*sKa q)[jP`4R=)lV_9tyvT$kAbH$)1}p].bbeomb.";
        uint8_t digest[64]= {0};
        bool local=(hcshake128(acvp_input,sizeof(acvp_input),(const uint8_t *)"KMAC",4,(const uint8_t *)acvp_custom,strlen(acvp_custom),digest,39)==0)
                   && hcshake_test_check("128/KMAC",digest,"BEBB534CCFCCD300F731D2911FB4351D5FCC95AC2509E9ABAE8F9DC51106E28D7F25AE11738334",39);
        ok=(ok && local);
    }

    {
        static const size_t chunk_sizes[]= {1,3,7,64,136,168};
        for(size_t i=0; i<sizeof(chunk_sizes)/sizeof(chunk_sizes[0]); i++)
        {
            bool local=hcshake_test_incremental(false,long_input,sizeof(long_input),NULL,custom,chunk_sizes[i],"C5221D50E4F822D96A2E8881A961420F294B7B24FE3D2094BAED2C6524CC166B",32)
                       && hcshake_test_incremental(true,long_input,sizeof(long_input),NULL,custom,chunk_sizes[i],"07DC27B11E51FBAC75BC7B3C1D983E8B4B85FB1DEFAF218912AC86430273091727F42B17ED1DF63E8EC118F04B23633C1DFB1574C8FB55CB45DA8E25AFB092BB",64);
            printf("hcrypto cshake incremental chunk=%zu: %s\r\n",chunk_sizes[i],local?"ok":"failed");
            ok=(ok && local);
        }
    }

    {
        uint8_t cshake[64]= {0};
        uint8_t shake[64]= {0};
        const uint8_t empty_input=0;
        bool local=(hcshake128(short_input,sizeof(short_input),NULL,0,NULL,0,cshake,32)==0)
                   && (hsha3_shake128(short_input,sizeof(short_input),shake,32)==0)
                   && (memcmp(cshake,shake,32)==0)
                   && (hcshake256(short_input,sizeof(short_input),NULL,0,NULL,0,cshake,64)==0)
                   && (hsha3_shake256(short_input,sizeof(short_input),shake,64)==0)
                   && (memcmp(cshake,shake,64)==0)
                   && (hcshake128(NULL,0,NULL,0,NULL,0,cshake,32)==0)
                   && (hsha3_shake128(&empty_input,0,shake,32)==0)
                   && (memcmp(cshake,shake,32)==0)
                   && (hcshake256(NULL,0,NULL,0,NULL,0,cshake,64)==0)
                   && (hsha3_shake256(&empty_input,0,shake,64)==0)
                   && (memcmp(cshake,shake,64)==0);
        printf("hcrypto cshake empty-strings==shake: %s\r\n",local?"ok":"failed");
        ok=(ok && local);
    }

    {
        uint8_t full[64]= {0};
        uint8_t prefix[32]= {0};
        bool local=(hcshake128(short_input,sizeof(short_input),NULL,0,(const uint8_t *)custom,strlen(custom),full,64)==0)
                   && (hcshake128(short_input,sizeof(short_input),NULL,0,(const uint8_t *)custom,strlen(custom),prefix,32)==0)
                   && (memcmp(full,prefix,32)==0);
        printf("hcrypto cshake prefix: %s\r\n",local?"ok":"failed");
        ok=(ok && local);
    }

    {
        hcshake_context_t ctx;
        uint8_t digest[64]= {0};
        bool local=(hcshake128_starts(NULL,NULL,0,NULL,0)!=0)
                   && (hcshake256_starts(NULL,NULL,0,NULL,0)!=0)
                   && (hcshake128_starts(&ctx,NULL,1,NULL,0)!=0)
                   && (hcshake128_starts(&ctx,NULL,0,NULL,1)!=0)
                   && (hcshake128_starts(&ctx,NULL,0,NULL,0)==0)
                   && (hcshake128_update(NULL,(const uint8_t *)"abc",3)!=0)
                   && (hcshake128_update(&ctx,NULL,1)!=0)
                   && (hcshake128_update(&ctx,(const uint8_t *)"abc",3)==0)
                   && (hcshake128_finish(NULL,digest,32)!=0)
                   && (hcshake128_finish(&ctx,NULL,1)!=0)
                   && (hcshake128_finish(&ctx,digest,32)==0)
                   && (hcshake128(short_input,sizeof(short_input),NULL,0,NULL,0,NULL,1)!=0)
                   && (hcshake256_starts(&ctx,NULL,0,NULL,0)==0)
                   && (hcshake256_finish(&ctx,digest,64)==0)
                   && (hcshake256(short_input,sizeof(short_input),NULL,0,NULL,0,NULL,1)!=0);
        printf("hcrypto cshake parameters: %s\r\n",local?"ok":"failed");
        ok=(ok && local);
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcshake_test(argc,argv);
}
