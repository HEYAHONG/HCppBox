/*
 * hbox 单元测试
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hbox.h"

static bool hblake2_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

int hblake2_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        const char *inputs[]={"","61","616263","6D65737361676520646967657374"};
        const char *outputs[]=
        {
            "69217A3079908094E11121D042354A7C1F55B6482CA1A51E1B250DFD1ED0EEF9",
            "4A0D129873403037C2CD9B9048203687F6233FB6738956E0349BD4320FEC3E90",
            "508C5E8C327C14E2E1A72BA34EEB452F37458B209ED63A294D999B4C86675982",
            "FA10AB775ACF89B7D3C8A6E823D586F6B67BDBAC4CE207FE145B7D3AC25CD28C"
        };
        for(size_t i=0; i<sizeof(inputs)/sizeof(inputs[0]); i++)
        {
            uint8_t input[64];
            size_t input_length=strlen(inputs[i])/2;
            uint8_t expected[32];
            hblake2s_t output;
            bool same=hblake2_test_hex(inputs[i],input,input_length)
                      && hblake2_test_hex(outputs[i],expected,sizeof(expected))
                      && (hblake2s(input,input_length,output,sizeof(output))==0)
                      && (memcmp(output,expected,sizeof(expected))==0);
            printf("hcrypto blake2s256 test %d: %s\r\n",(int)i,same?"ok":"failed");
            ok=(ok && same);
        }
    }
    {
        const char *inputs[]={"","61","616263","6D65737361676520646967657374"};
        const char *outputs[]=
        {
            "786A02F742015903C6C6FD852552D272912F4740E15847618A86E217F71F5419D25E1031AFEE585313896444934EB04B903A685B1448B755D56F701AFE9BE2CE",
            "333FCB4EE1AA7C115355EC66CEAC917C8BFD815BF7587D325AEC1864EDD24E34D5ABE2C6B1B5EE3FACE62FED78DBEF802F2A85CB91D455A8F5249D330853CB3C",
            "BA80A53F981C4D0D6A2797B69F12F6E94C212F14685AC4B74B12BB6FDBFFA2D17D87C5392AAB792DC252D5DE4533CC9518D38AA8DBF1925AB92386EDD4009923",
            "3C26CE487B1C0F062363AFA3C675EBDBF5F4EF9BDC022CFBEF91E3111CDC283840D8331FC30A8A0906CFF4BC DBCD230C61AAEC60FDFAD457ED96B709A382359A"
        };
        for(size_t i=0; i<sizeof(inputs)/sizeof(inputs[0]); i++)
        {
            uint8_t input[64];
            size_t input_length=strlen(inputs[i])/2;
            uint8_t expected[64];
            hblake2b_t output;
            char compact[129];
            size_t n=0;
            for(size_t j=0; outputs[i][j]!='\0' && n<sizeof(compact)-1; j++)
            {
                if(outputs[i][j]!=' ')
                {
                    compact[n++]=outputs[i][j];
                }
            }
            compact[n]='\0';
            bool same=hblake2_test_hex(inputs[i],input,input_length)
                      && hblake2_test_hex(compact,expected,sizeof(expected))
                      && (hblake2b(input,input_length,output,sizeof(output))==0)
                      && (memcmp(output,expected,sizeof(expected))==0);
            printf("hcrypto blake2b512 test %d: %s\r\n",(int)i,same?"ok":"failed");
            ok=(ok && same);
        }
    }
    {
        uint8_t output[16];
        uint8_t expected[16];
        bool same=hblake2_test_hex("64550D6FFE2C0A01A14ABA1EADE0200C",expected,sizeof(expected))
                  && (hblake2s(NULL,0,output,sizeof(output))==0)
                  && (memcmp(output,expected,sizeof(expected))==0);
        printf("hcrypto blake2s256 output size test: %s\r\n",same?"ok":"failed");
        ok=(ok && same);
    }
    {
        uint8_t expected[32];
        uint8_t output[32]= {0};
        bool same=hblake2_test_hex("BDDD813C634239723171EF3FEE98579B94964E3BB1CB3E427262C8C068D52319",expected,sizeof(expected))
                  && (hblake2b((const uint8_t *)"abc",3,output,sizeof(output))==0)
                  && (memcmp(output,expected,sizeof(expected))==0);
        printf("hcrypto blake2b256 kat test: %s\r\n",same?"ok":"failed");
        ok=(ok && same);
    }
    {
        hblake2b_context_t ctx;
        uint8_t expected[32];
        uint8_t output[32]= {0};
        uint8_t short_output[16];
        memset(short_output,0xAA,sizeof(short_output));
        bool same=hblake2_test_hex("BDDD813C634239723171EF3FEE98579B94964E3BB1CB3E427262C8C068D52319",expected,sizeof(expected))
                  && (hblake2b_starts(&ctx,sizeof(expected))==0)
                  && (hblake2b_update(&ctx,(const uint8_t *)"abc",3)==0)
                  && (hblake2b_finish(&ctx,short_output,sizeof(short_output))!=0);
        for(size_t i=0; i<sizeof(short_output); i++)
        {
            same=(same && (short_output[i]==0xAA));
        }
        same=(same && (hblake2b_finish(&ctx,output,sizeof(output))==0))
             && (memcmp(output,expected,sizeof(expected))==0);
        printf("hcrypto blake2b256 exact output length test: %s\r\n",same?"ok":"failed");
        ok=(ok && same);
    }
    {
        hblake2s_context_t ctx;
        uint8_t expected[16];
        uint8_t output[16]= {0};
        uint8_t short_output[8];
        memset(short_output,0xAA,sizeof(short_output));
        bool same=hblake2_test_hex("64550D6FFE2C0A01A14ABA1EADE0200C",expected,sizeof(expected))
                  && (hblake2s_starts(&ctx,sizeof(expected))==0)
                  && (hblake2s_finish(&ctx,short_output,sizeof(short_output))!=0);
        for(size_t i=0; i<sizeof(short_output); i++)
        {
            same=(same && (short_output[i]==0xAA));
        }
        same=(same && (hblake2s_finish(&ctx,output,sizeof(output))==0))
             && (memcmp(output,expected,sizeof(expected))==0);
        printf("hcrypto blake2s128 exact output length test: %s\r\n",same?"ok":"failed");
        ok=(ok && same);
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hblake2_test(argc,argv);
}
