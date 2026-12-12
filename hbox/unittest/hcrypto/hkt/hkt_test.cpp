/*
 * hbox 单元测试
 * KangarooTwelve（RFC 9861）标准向量、增量与自定义字符串测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "hbox.h"

typedef struct
{
    bool is256;
    const uint8_t *input;
    size_t length;
    const uint8_t *custom;
    size_t custom_length;
    size_t output_length;
    const char *expected;
} hkt_test_vector_t;

static bool hkt_test_hex(const char *hex,uint8_t *output,size_t length)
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

static bool hkt_test_check(const char *name,const uint8_t *output,const char *expected,size_t length)
{
    uint8_t value[128]= {0};
    bool ok=(length<=sizeof(value))
            && hkt_test_hex(expected,value,length)
            && (memcmp(output,value,length)==0);
    printf("hcrypto kt %s: %s\r\n",name,ok?"ok":"failed");
    return ok;
}

static bool hkt_test_incremental(const hkt_test_vector_t *vector,size_t chunk)
{
    hkt_context_t ctx;
    uint8_t output[128]= {0};
    uint8_t value[128]= {0};
    if(vector->output_length>sizeof(output) || !hkt_test_hex(vector->expected,value,vector->output_length))
    {
        return false;
    }
    int ret=vector->is256?hkt256_starts(&ctx,vector->custom,vector->custom_length)
             :hkt128_starts(&ctx,vector->custom,vector->custom_length);
    if(ret!=0)
    {
        return false;
    }
    size_t offset=0;
    while(offset<vector->length)
    {
        size_t step=(vector->length-offset<chunk)?(vector->length-offset):chunk;
        ret=vector->is256?hkt256_update(&ctx,vector->input+offset,step):hkt128_update(&ctx,vector->input+offset,step);
        if(ret!=0)
        {
            return false;
        }
        offset+=step;
    }
    ret=vector->is256?hkt256_finish(&ctx,output,vector->output_length):hkt128_finish(&ctx,output,vector->output_length);
    return ret==0 && memcmp(output,value,vector->output_length)==0;
}

static void hkt_test_pattern(std::vector<uint8_t> &buffer,size_t length)
{
    buffer.resize(length);
    for(size_t i=0; i<length; i++)
    {
        buffer[i]=(uint8_t)(i%251);
    }
}

int hkt_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    std::vector<uint8_t> p1,p17,p41,p8191,p8192,p8189;
    hkt_test_pattern(p1,1);
    hkt_test_pattern(p17,17);
    hkt_test_pattern(p41,41);
    hkt_test_pattern(p8191,8191);
    hkt_test_pattern(p8192,8192);
    hkt_test_pattern(p8189,8189);
    static const uint8_t ff1[]= {0xFF};

    static const char *kt128_empty32="1AC2D450FC3B4205D19DA7BFCA1B37513C0803577AC7167F06FE2CE1F0EF39E5";
    static const char *kt128_empty64="1AC2D450FC3B4205D19DA7BFCA1B37513C0803577AC7167F06FE2CE1F0EF39E54269C056B8C82E48276038B6D292966CC07A3D4645272E31FF38508139EB0A71";
    static const char *kt256_empty64="B23D2E9CEA9F4904E02BEC06817FC10CE38CE8E93EF4C89E6537076AF8646404E3E8B68107B8833A5D30490AA33482353FD4ADC7148ECB782855003AAEBDE4A9";

    const hkt_test_vector_t vectors[]=
    {
        {false,NULL,0,NULL,0,32,kt128_empty32},
        {false,NULL,0,NULL,0,64,kt128_empty64},
        {false,p1.data(),p1.size(),NULL,0,32,"2BDA92450E8B147F8A7CB629E784A058EFCA7CF7D8218E02D345DFAA65244A1F"},
        {false,p17.data(),p17.size(),NULL,0,32,"6BF75FA2239198DB4772E36478F8E19B0F371205F6A9A93A273F51DF37122888"},
        {false,p8191.data(),p8191.size(),NULL,0,32,"1B577636F723643E990CC7D6A659837436FD6A103626600EB8301CD1DBE553D6"},
        {false,p8192.data(),p8192.size(),NULL,0,32,"48F256F6772F9EDFB6A8B661EC92DC93B95EBD05A08A17B39AE3490870C926C3"},
        {false,p8192.data(),p8192.size(),p8189.data(),p8189.size(),32,"3ED12F70FB05DDB58689510AB3E4D23C6C6033849AA01E1D8C220A297FEDCD0B"},
        {false,NULL,0,p1.data(),p1.size(),32,"FAB658DB63E94A246188BF7AF69A133045F46EE984C56E3C3328CAAF1AA1A583"},
        {false,ff1,1,p41.data(),p41.size(),32,"D848C5068CED736F4462159B9867FD4C20B808ACC3D5BC48E0B06BA0A3762EC4"},
        {true,NULL,0,NULL,0,64,kt256_empty64},
        {true,p1.data(),p1.size(),NULL,0,64,"0D005A194085360217128CF17F91E1F71314EFA5564539D444912E3437EFA17F82DB6F6FFE76E781EAA068BCE01F2BBF81EACB983D7230F2FB02834A21B1DDD0"},
        {true,p17.data(),p17.size(),NULL,0,64,"1BA3C02B1FC514474F06C8979978A9056C8483F4A1B63D0DCCEFE3A28A2F323E1CDCCA40EBF006AC76EF0397152346837B1277D3E7FAA9C9653B19075098527B"},
        {true,p8191.data(),p8191.size(),NULL,0,64,"3081434D93A4108D8D8A3305B89682CEBEDC7CA4EA8A3CE869FBB73CBE4A58EEF6F24DE38FFC170514C70E7AB2D01F03812616E863D769AFB3753193BA045B20"},
        {true,p8192.data(),p8192.size(),NULL,0,64,"C6EE8E2AD3200C018AC87AAA031CDAC22121B412D07DC6E0DCCBB53423747E9A1C18834D99DF596CF0CF4B8DFAFB7BF02D139D0C9035725ADC1A01B7230A41FA"},
        {true,p8192.data(),p8192.size(),p8189.data(),p8189.size(),64,"74E47879F10A9C5D11BD2DA7E194FE57E86378BF3C3F7448EFF3C576A0F18C5CAAE0999979512090A7F348AF4260D4DE3C37F1ECAF8D2C2C96C1D16C64B12496"},
        {true,ff1,1,p41.data(),p41.size(),64,"47EF96DD616F200937AA7847E34EC2FEAE8087E3761DC0F8C1A154F51DC9CCF845D7ADBCE57FF64B639722C6A1672E3BF5372D87E00AFF89BE97240756998853"},
    };

    static const size_t chunk_sizes[]= {1,63,8191,8192};
    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        char name[80];
        snprintf(name,sizeof(name),"%s/len=%zu/custom=%zu/out=%zu",vectors[i].is256?"256":"128",vectors[i].length,vectors[i].custom_length,vectors[i].output_length);
        uint8_t digest[128]= {0};
        int ret=vectors[i].is256
                ?hkt256(vectors[i].input,vectors[i].length,vectors[i].custom,vectors[i].custom_length,digest,vectors[i].output_length)
                :hkt128(vectors[i].input,vectors[i].length,vectors[i].custom,vectors[i].custom_length,digest,vectors[i].output_length);
        bool local=(ret==0) && hkt_test_check(name,digest,vectors[i].expected,vectors[i].output_length);
        for(size_t j=0; j<sizeof(chunk_sizes)/sizeof(chunk_sizes[0]); j++)
        {
            local=(local && hkt_test_incremental(&vectors[i],chunk_sizes[j]));
        }
        ok=(ok && local);
    }

    {
        uint8_t full[128]= {0};
        uint8_t prefix[32]= {0};
        bool local=(hkt128(NULL,0,NULL,0,full,64)==0)
                   && (hkt128(NULL,0,NULL,0,prefix,32)==0)
                   && (memcmp(full,prefix,32)==0)
                   && (hkt256(NULL,0,NULL,0,full,128)==0)
                   && (hkt256(NULL,0,NULL,0,prefix,32)==0)
                   && (memcmp(full,prefix,32)==0);
        printf("hcrypto kt prefix: %s\r\n",local?"ok":"failed");
        ok=(ok && local);
    }

    {
        hkt_context_t ctx;
        uint8_t digest[64]= {0};
        std::vector<uint8_t> too_long;
        hkt_test_pattern(too_long,HKT_MAX_CUSTOMIZATION+1);
        bool local=(hkt128_starts(NULL,NULL,0)!=0)
                   && (hkt256_starts(NULL,NULL,0)!=0)
                   && (hkt128_starts(&ctx,NULL,1)!=0)
                   && (hkt128_starts(&ctx,too_long.data(),too_long.size())!=0)
                   && (hkt128_starts(&ctx,NULL,0)==0)
                   && (hkt128_update(NULL,ff1,1)!=0)
                   && (hkt128_update(&ctx,NULL,1)!=0)
                   && (hkt128_update(&ctx,ff1,1)==0)
                   && (hkt128_finish(NULL,digest,32)!=0)
                   && (hkt128_finish(&ctx,NULL,1)!=0)
                   && (hkt128_finish(&ctx,digest,32)==0)
                   && (hkt128(ff1,1,NULL,0,NULL,1)!=0)
                   && (hkt128(ff1,1,too_long.data(),too_long.size(),digest,32)!=0)
                   && (hkt256(ff1,1,NULL,0,NULL,1)!=0);
        printf("hcrypto kt parameters: %s\r\n",local?"ok":"failed");
        ok=(ok && local);
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hkt_test(argc,argv);
}
