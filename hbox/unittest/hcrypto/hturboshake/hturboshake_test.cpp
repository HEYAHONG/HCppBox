/*
 * hbox 单元测试
 * TurboSHAKE（RFC 9861）标准向量、增量、域分隔与参数测试。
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
    unsigned int domain;
    size_t output_length;
    const char *expected;
} hturboshake_test_vector_t;

static bool hturboshake_test_hex(const char *hex,uint8_t *output,size_t length)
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

static bool hturboshake_test_check(const char *name,const uint8_t *output,const char *expected,size_t length)
{
    uint8_t value[128]= {0};
    bool ok=(length<=sizeof(value))
            && hturboshake_test_hex(expected,value,length)
            && (memcmp(output,value,length)==0);
    printf("hcrypto turboshake %s: %s\r\n",name,ok?"ok":"failed");
    return ok;
}

static bool hturboshake_test_incremental(bool is256,const uint8_t *input,size_t length,unsigned int domain,size_t output_length,size_t chunk,const char *expected)
{
    hturboshake_context_t ctx;
    uint8_t output[128]= {0};
    uint8_t value[128]= {0};
    if(output_length>sizeof(output) || !hturboshake_test_hex(expected,value,output_length))
    {
        return false;
    }
    int ret=is256?hturboshake256_starts(&ctx,domain):hturboshake128_starts(&ctx,domain);
    if(ret!=0)
    {
        return false;
    }
    size_t offset=0;
    while(offset<length)
    {
        size_t step=(length-offset<chunk)?(length-offset):chunk;
        ret=is256?hturboshake256_update(&ctx,input+offset,step):hturboshake128_update(&ctx,input+offset,step);
        if(ret!=0)
        {
            return false;
        }
        offset+=step;
    }
    ret=is256?hturboshake256_finish(&ctx,output,output_length):hturboshake128_finish(&ctx,output,output_length);
    return ret==0 && memcmp(output,value,output_length)==0;
}

int hturboshake_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    static const uint8_t ff1[]= {0xFF};
    static const uint8_t ff3[]= {0xFF,0xFF,0xFF};
    static const uint8_t ff7[]= {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
    std::vector<uint8_t> ptn289(289);
    for(size_t i=0; i<ptn289.size(); i++)
    {
        ptn289[i]=(uint8_t)(i%251);
    }

    const hturboshake_test_vector_t vectors[]=
    {
        {false,NULL,0,0x1F,32,"1E415F1C5983AFF2169217277D17BB538CD945A397DDEC541F1CE41AF2C1B74C"},
        {false,NULL,0,0x1F,64,"1E415F1C5983AFF2169217277D17BB538CD945A397DDEC541F1CE41AF2C1B74C3E8CCAE2A4DAE56C84A04C2385C03C15E8193BDF58737363321691C05462C8DF"},
        {false,ff3,3,0x01,32,"BF323F940494E88EE1C540FE660BE8A0C93F43D15EC006998462FA994EED5DAB"},
        {false,ff1,1,0x06,32,"8EC9C66465ED0D4A6C35D13506718D687A25CB05C74CCA1E42501ABD83874A67"},
        {false,ff3,3,0x07,32,"B658576001CAD9B1E5F399A9F77723BBA05458042D68206F7252682DBA3663ED"},
        {false,ff7,7,0x0B,32,"8DEEAA1AEC47CCEE569F659C21DFA8E112DB3CEE37B18178B2ACD805B799CC37"},
        {false,ff1,1,0x30,32,"553122E2135E363C3292BED2C6421FA232BAB03DAA07C7D6636603286506325B"},
        {false,ff3,3,0x7F,32,"16274CC656D44CEFD422395D0F9053BDA6D28E122ABA15C765E5AD0E6EAF26F9"},
        {false,ptn289.data(),ptn289.size(),0x1F,32,"96C77C279E0126F7FC07C9B07F5CDAE1E0BE60BDBE10620040E75D7223A624D2"},
        {true,NULL,0,0x1F,64,"367A329DAFEA871C7802EC67F905AE13C57695DC2C6663C61035F59A18F8E7DB11EDC0E12E91EA60EB6B32DF06DD7F002FBAFABB6E13EC1CC20D995547600DB0"},
        {true,ff3,3,0x01,64,"D21C6FBBF587FA2282F29AEA620175FB0257413AF78A0B1B2A87419CE031D933AE7A4D383327A8A17641A34F8A1D1003AD7DA6B72DBA84BB62FEF28F62F12424"},
        {true,ff1,1,0x06,64,"738D7B4E37D18B7F22AD1B5313E357E3DD7D07056A26A303C433FA3533455280F4F5A7D4F700EFB437FE6D281405E07BE32A0A972E22E63ADC1B090DAEFE004B"},
        {true,ff3,3,0x07,64,"18B3B5B7061C2E67C1753A00E6AD7ED7BA1C906CF93EFB7092EAF27FBEEBB755AE6E292493C110E48D260028492B8E09B5500612B8F2578985DED5357D00EC67"},
        {true,ff7,7,0x0B,64,"BB36764951EC97E9D85F7EE9A67A7718FC005CF42556BE79CE12C0BDE50E5736D6632B0D0DFB202D1BBB8FFE3DD74CB00834FA756CB03471BAB13A1E2C16B3C0"},
        {true,ff1,1,0x30,64,"F3FE12873D34BCBB2E608779D6B70E7F86BEC7E90BF113CBD4FDD0C4E2F4625E148DD7EE1A52776CF77F240514D9CCFC3B5DDAB8EE255E39EE389072962C111A"},
        {true,ff3,3,0x7F,64,"ABE569C1F77EC340F02705E7D37C9AB7E155516E4A6A150021D70B6FAC0BB40C069F9A9828A0D575CD99F9BAE435AB1ACF7ED9110BA97CE0388D074BAC768776"},
        {true,ptn289.data(),ptn289.size(),0x1F,64,"66B810DB8E90780424C0847372FDC95710882FDE31C6DF75BEB9D4CD9305CFCAE35E7B83E8B7E6EB4B78605880116316FE2C078A09B94AD7B8213C0A738B65C0"},
    };

    static const size_t chunk_sizes[]= {1,7,136,168,200};
    for(size_t i=0; i<sizeof(vectors)/sizeof(vectors[0]); i++)
    {
        char name[64];
        snprintf(name,sizeof(name),"%s/domain=%02X/len=%zu",vectors[i].is256?"256":"128",vectors[i].domain,vectors[i].output_length);
        uint8_t digest[128]= {0};
        int ret=vectors[i].is256
                ?hturboshake256(vectors[i].input,vectors[i].length,vectors[i].domain,digest,vectors[i].output_length)
                :hturboshake128(vectors[i].input,vectors[i].length,vectors[i].domain,digest,vectors[i].output_length);
        bool local=(ret==0) && hturboshake_test_check(name,digest,vectors[i].expected,vectors[i].output_length);
        for(size_t j=0; j<sizeof(chunk_sizes)/sizeof(chunk_sizes[0]); j++)
        {
            local=(local && hturboshake_test_incremental(vectors[i].is256,vectors[i].input,vectors[i].length,vectors[i].domain,vectors[i].output_length,chunk_sizes[j],vectors[i].expected));
        }
        ok=(ok && local);
    }

    {
        uint8_t digest[128]= {0};
        bool local=(hturboshake128(NULL,0,0,digest,32)!=0)
                   && (hturboshake128(NULL,0,0x80,digest,32)!=0)
                   && (hturboshake128(NULL,0,1,digest,32)==0)
                   && (hturboshake128(NULL,0,0x7F,digest,32)==0)
                   && (hturboshake256(NULL,0,0,digest,64)!=0)
                   && (hturboshake256(NULL,0,0x80,digest,64)!=0)
                   && (hturboshake256(NULL,0,1,digest,64)==0)
                   && (hturboshake256(NULL,0,0x7F,digest,64)==0);
        printf("hcrypto turboshake domain range: %s\r\n",local?"ok":"failed");
        ok=(ok && local);
    }

    {
        uint8_t full[128]= {0};
        uint8_t prefix[32]= {0};
        bool local=(hturboshake128(NULL,0,0x1F,full,64)==0)
                   && (hturboshake128(NULL,0,0x1F,prefix,32)==0)
                   && (memcmp(full,prefix,32)==0)
                   && (hturboshake256(NULL,0,0x1F,full,128)==0)
                   && (hturboshake256(NULL,0,0x1F,prefix,32)==0)
                   && (memcmp(full,prefix,32)==0);
        printf("hcrypto turboshake prefix: %s\r\n",local?"ok":"failed");
        ok=(ok && local);
    }

    {
        hturboshake_context_t ctx;
        uint8_t digest[64]= {0};
        bool local=(hturboshake128_starts(NULL,0x1F)!=0)
                   && (hturboshake256_starts(NULL,0x1F)!=0)
                   && (hturboshake128_starts(&ctx,0)!=0)
                   && (hturboshake128_starts(&ctx,0x80)!=0)
                   && (hturboshake128_starts(&ctx,0x1F)==0)
                   && (hturboshake128_update(NULL,ff1,1)!=0)
                   && (hturboshake128_update(&ctx,NULL,1)!=0)
                   && (hturboshake128_update(&ctx,ff1,1)==0)
                   && (hturboshake128_finish(NULL,digest,32)!=0)
                   && (hturboshake128_finish(&ctx,NULL,1)!=0)
                   && (hturboshake128_finish(&ctx,digest,32)==0)
                   && (hturboshake128(ff1,1,0x1F,NULL,1)!=0)
                   && (hturboshake256(ff1,1,0x1F,NULL,1)!=0);
        printf("hcrypto turboshake parameters: %s\r\n",local?"ok":"failed");
        ok=(ok && local);
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hturboshake_test(argc,argv);
}
