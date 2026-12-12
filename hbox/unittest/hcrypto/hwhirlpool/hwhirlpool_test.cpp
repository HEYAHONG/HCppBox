/*
 * hbox 单元测试
 * Whirlpool（ISO 10118-3）标准向量、增量与参数测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "hbox.h"

static bool hwhirlpool_test_hex(const char *hex,uint8_t *output,size_t length)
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

static bool hwhirlpool_test_check(const char *name,const uint8_t *digest,const char *expected)
{
    uint8_t value[sizeof(hwhirlpool_whirlpool_t)]= {0};
    bool ok=hwhirlpool_test_hex(expected,value,sizeof(value))
            && (memcmp(digest,value,sizeof(value))==0);
    printf("hcrypto whirlpool %s: %s\r\n",name,ok?"ok":"failed");
    return ok;
}

static bool hwhirlpool_test_incremental(const uint8_t *input,size_t length,size_t chunk,const char *expected)
{
    hwhirlpool_context_t ctx;
    hwhirlpool_whirlpool_t digest= {0};
    uint8_t value[sizeof(hwhirlpool_whirlpool_t)]= {0};
    if(!hwhirlpool_test_hex(expected,value,sizeof(value)))
    {
        return false;
    }
    if(hwhirlpool_starts(&ctx)!=0)
    {
        return false;
    }
    size_t offset=0;
    while(offset<length)
    {
        size_t step=(length-offset<chunk)?(length-offset):chunk;
        if(hwhirlpool_update(&ctx,input+offset,step)!=0)
        {
            return false;
        }
        offset+=step;
    }
    if(hwhirlpool_finish(&ctx,digest)!=0)
    {
        return false;
    }
    return memcmp(digest,value,sizeof(digest))==0;
}

int hwhirlpool_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    static const char *messages[]=
    {
        "",
        "a",
        "abc",
        "message digest",
        "abcdefghijklmnopqrstuvwxyz",
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789",
        "12345678901234567890123456789012345678901234567890123456789012345678901234567890",
        "abcdbcdecdefdefgefghfghighijhijk",
    };
    static const char *expected[]=
    {
        "19FA61D75522A4669B44E39C1D2E1726C530232130D407F89AFEE0964997F7A73E83BE698B288FEBCF88E3E03C4F0757EA8964E59B63D93708B138CC42A66EB3",
        "8ACA2602792AEC6F11A67206531FB7D7F0DFF59413145E6973C45001D0087B42D11BC645413AEFF63A42391A39145A591A92200D560195E53B478584FDAE231A",
        "4E2448A4C6F486BB16B6562C73B4020BF3043E3A731BCE721AE1B303D97E6D4C7181EEBDB6C57E277D0E34957114CBD6C797FC9D95D8B582D225292076D4EEF5",
        "378C84A4126E2DC6E56DCC7458377AAC838D00032230F53CE1F5700C0FFB4D3B8421557659EF55C106B4B52AC5A4AAA692ED920052838F3362E86DBD37A8903E",
        "F1D754662636FFE92C82EBB9212A484A8D38631EAD4238F5442EE13B8054E41B08BF2A9251C30B6A0B8AAE86177AB4A6F68F673E7207865D5D9819A3DBA4EB3B",
        "DC37E008CF9EE69BF11F00ED9ABA26901DD7C28CDEC066CC6AF42E40F82F3A1E08EBA26629129D8FB7CB57211B9281A65517CC879D7B962142C65F5A7AF01467",
        "466EF18BABB0154D25B9D38A6414F5C08784372BCCB204D6549C4AFADB6014294D5BD8DF2A6C44E538CD047B2681A51A2C60481E88C5A20B2C2A80CF3A9A083B",
        "2A987EA40F917061F5D6F0A0E4644F488A7A5A52DEEE656207C562F988E95C6916BDC8031BC5BE1B7B947639FE050B56939BAAA0ADFF9AE6745B7B181C3BE3FD",
    };
    static const size_t chunk_sizes[]= {1,7,63,64,65,127};

    for(size_t i=0; i<sizeof(messages)/sizeof(messages[0]); i++)
    {
        size_t length=strlen(messages[i]);
        hwhirlpool_whirlpool_t digest= {0};
        bool local=(hwhirlpool((const uint8_t *)messages[i],length,digest)==0)
                   && hwhirlpool_test_check(messages[i][0]==0?"empty":messages[i],digest,expected[i]);
        for(size_t j=0; j<sizeof(chunk_sizes)/sizeof(chunk_sizes[0]); j++)
        {
            local=(local && hwhirlpool_test_incremental((const uint8_t *)messages[i],length,chunk_sizes[j],expected[i]));
        }
        ok=(ok && local);
    }

    {
        std::vector<uint8_t> data(1000,'a');
        hwhirlpool_whirlpool_t digest= {0};
        hwhirlpool_context_t ctx;
        bool local=(hwhirlpool_starts(&ctx)==0);
        for(size_t i=0; i<1000 && local; i++)
        {
            local=(hwhirlpool_update(&ctx,data.data(),data.size())==0);
        }
        local=(local && hwhirlpool_finish(&ctx,digest)==0)
              && hwhirlpool_test_check("1000000*'a'",digest,
                                       "0C99005BEB57EFF50A7CF005560DDF5D29057FD86B20BFD62DECA0F1CCEA4AF51FC15490EDDC47AF32BB2B66C34FF9AD8C6008AD677F77126953B226E4ED8B01");
        ok=(ok && local);
    }

    {
        uint8_t data[65];
        for(size_t i=0; i<sizeof(data); i++)
        {
            data[i]=(uint8_t)(i*7+3);
        }
        for(size_t length=0; length<=sizeof(data); length++)
        {
            hwhirlpool_whirlpool_t one= {0};
            hwhirlpool_context_t ctx;
            hwhirlpool_whirlpool_t inc= {0};
            bool local=(hwhirlpool(data,length,one)==0)
                       && (hwhirlpool_starts(&ctx)==0)
                       && (length==0 || hwhirlpool_update(&ctx,data,length)==0)
                       && (hwhirlpool_finish(&ctx,inc)==0)
                       && (memcmp(one,inc,sizeof(one))==0);
            if(!local)
            {
                printf("hcrypto whirlpool boundary length=%zu: failed\r\n",length);
                ok=false;
            }
        }
        printf("hcrypto whirlpool boundary: %s\r\n",ok?"ok":"failed");
    }

    {
        hwhirlpool_context_t ctx;
        hwhirlpool_whirlpool_t digest= {0};
        bool local=(hwhirlpool_starts(NULL)!=0)
                   && (hwhirlpool_starts(&ctx)==0)
                   && (hwhirlpool_update(NULL,NULL,0)!=0)
                   && (hwhirlpool_update(&ctx,NULL,0)==0)
                   && (hwhirlpool_update(&ctx,(const uint8_t *)"abc",3)==0)
                   && (hwhirlpool_update(&ctx,NULL,1)!=0)
                   && (hwhirlpool_finish(&ctx,NULL)!=0)
                   && (hwhirlpool_finish(&ctx,digest)==0)
                   && (hwhirlpool((const uint8_t *)"abc",3,NULL)!=0);
        printf("hcrypto whirlpool parameters: %s\r\n",local?"ok":"failed");
        ok=(ok && local);
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hwhirlpool_test(argc,argv);
}
