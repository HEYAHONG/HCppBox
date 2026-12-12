/*
 * hbox 单元测试
 * SipHash-2-4 / SipHash-1-3 测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hsiphash_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hsiphash_test_one(bool is13,const uint8_t *key,const uint8_t *message,size_t message_length,const uint8_t *expected)
{
    uint8_t tag[HSIPHASH_TAG_SIZE]= {0};
    bool same=is13?(hsiphash13(message,message_length,key,tag)==0):(hsiphash(message,message_length,key,tag)==0);
    same=same && (memcmp(tag,expected,sizeof(tag))==0);
    if(same)
    {
        hsiphash_context_t ctx;
        same=is13?(hsiphash13_starts(&ctx,key)==0):(hsiphash_starts(&ctx,key)==0);
        size_t offset=0;
        size_t chunk=1;
        while(same && (offset<message_length))
        {
            size_t current=chunk;
            if(current>message_length-offset)
            {
                current=message_length-offset;
            }
            same=is13?(hsiphash13_update(&ctx,&message[offset],current)==0):(hsiphash_update(&ctx,&message[offset],current)==0);
            offset+=current;
            chunk=(chunk%6)+1;
        }
        same=same && (is13?(hsiphash13_finish(&ctx,tag)==0):(hsiphash_finish(&ctx,tag)==0))
             && (memcmp(tag,expected,sizeof(tag))==0);
    }
    return same;
}

static bool hsiphash_test_reference_vectors(void)
{
    uint8_t key[HSIPHASH_KEY_SIZE];
    uint8_t message[64];
    bool same=hsiphash_test_hex("000102030405060708090a0b0c0d0e0f",key,sizeof(key));
    for(size_t i=0; i<sizeof(message); i++)
    {
        message[i]=(uint8_t)i;
    }
    const char *expected[]=
    {
        "310e0edd47db6f72",
        "fd67dc93c539f874",
        "5a4fa9d909806c0d",
        "2d7efbd796666785",
        "b7877127e09427cf",
        "8da699cd64557618",
        "cee3fe586e46c9cb",
        "37d1018bf50002ab",
        "6224939a79f5f593",
        "b0e4a90bdf82009e",
        "f3b9dd94c5bb5d7a",
        "a7ad6b22462fb3f4",
        "fbe50e86bc8f1e75",
        "903d84c02756ea14",
        "eef27a8e90ca23f7",
        "e545be4961ca29a1",
        "db9bc2577fcc2a3f",
        "9447be2cf5e99a69",
        "9cd38d96f0b3c14b",
        "bd6179a71dc96dbb",
        "98eea21af25cd6be",
        "c7673b2eb0cbf2d0",
        "883ea3e395675393",
        "c8ce5ccd8c030ca8",
        "94af49f6c650adb8",
        "eab8858ade92e1bc",
        "f315bb5bb835d817",
        "adcf6b0763612e2f",
        "a5c91da7acaa4dde",
        "716595876650a2a6",
        "28ef495c53a387ad",
        "42c341d8fa92d832",
        "ce7cf2722f512771",
        "e37859f94623f3a7",
        "381205bb1ab0e012",
        "ae97a10fd434e015",
        "b4a31508beff4d31",
        "81396229f0907902",
        "4d0cf49ee5d4dcca",
        "5c73336a76d8bf9a",
        "d0a704536ba93e0e",
        "925958fcd6420cad",
        "a915c29bc8067318",
        "952b79f3bc0aa6d4",
        "f21df2e41d4535f9",
        "87577519048f53a9",
        "10a56cf5dfcd9adb",
        "eb75095ccd986cd0",
        "51a9cb9ecba312e6",
        "96afadfc2ce666c7",
        "72fe52975a4364ee",
        "5a1645b276d592a1",
        "b274cb8ebf87870a",
        "6f9bb4203de7b381",
        "eaecb2a30b22a87f",
        "9924a43cc1315724",
        "bd838d3aafbf8db7",
        "0b1a2a3265d51aea",
        "135079a3231ce660",
        "932b2846e4d70666",
        "e1915f5cb1eca46c",
        "f325965ca16d629f",
        "575ff28e60381be5",
        "724506eb4c328a95"
    };
    for(size_t i=0; (i<sizeof(expected)/sizeof(expected[0])) && same; i++)
    {
        uint8_t tag[HSIPHASH_TAG_SIZE];
        same=hsiphash_test_hex(expected[i],tag,sizeof(tag))
             && hsiphash_test_one(false,key,message,i,tag);
        if(!same)
        {
            printf("hcrypto hsiphash reference vector %d: failed\r\n",(int)i);
        }
    }
    printf("hcrypto hsiphash reference vectors: %s\r\n",same?"ok":"failed");
    return same;
}

static bool hsiphash_test_13_vectors(void)
{
    struct
    {
        const char *key;
        const char *message;
        const char *tag;
    } vectors[]=
    {
        {"e7ab5e259fe55d624340e495e65a5bf8","","4e2113cd24d3fa47"},
        {"60d83b209822c0d9b7033dca86444fa1","313f08031f5cbac1","29c7fa4f0dac6b85"},
        {"e7b9a8e55075013d75ab1903e9f908c9","1dbd54754bd61f8c21c12a89cc8d249a","57b99c7338e5a20d"},
        {"fd64738a57136b746fbd4fa787898150","cc8c537b498b7dc05e50058ac060d459138119a076f5a36fb470902dc7152839","0930f1e038b1753b"}
    };
    bool same=true;
    for(size_t i=0; (i<sizeof(vectors)/sizeof(vectors[0])) && same; i++)
    {
        uint8_t key[HSIPHASH_KEY_SIZE];
        uint8_t message[64];
        uint8_t tag[HSIPHASH_TAG_SIZE];
        size_t message_length=strlen(vectors[i].message)/2;
        same=(message_length<=sizeof(message))
             && hsiphash_test_hex(vectors[i].key,key,sizeof(key))
             && ((message_length==0) || hsiphash_test_hex(vectors[i].message,message,message_length))
             && hsiphash_test_hex(vectors[i].tag,tag,sizeof(tag))
             && hsiphash_test_one(true,key,message,message_length,tag);
        if(!same)
        {
            printf("hcrypto hsiphash13 vector %d: failed\r\n",(int)i);
        }
    }
    printf("hcrypto hsiphash13 vectors: %s\r\n",same?"ok":"failed");
    return same;
}

int hsiphash_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=hsiphash_test_reference_vectors() && ok;
    ok=hsiphash_test_13_vectors() && ok;
    {
        uint8_t key[HSIPHASH_KEY_SIZE]= {0};
        uint8_t tag[HSIPHASH_TAG_SIZE];
        hsiphash_context_t ctx;
        bool same=(hsiphash_starts(NULL,key)!=0)
                  && (hsiphash_starts(&ctx,NULL)!=0)
                  && (hsiphash_starts(&ctx,key)==0)
                  && (hsiphash_update(&ctx,NULL,0)==0)
                  && (hsiphash_update(&ctx,NULL,1)!=0)
                  && (hsiphash_finish(&ctx,tag)==0)
                  && (hsiphash_finish(&ctx,tag)!=0)
                  && (hsiphash_update(&ctx,NULL,0)!=0)
                  && (hsiphash(NULL,0,NULL,tag)!=0)
                  && (hsiphash(NULL,0,key,NULL)!=0);
        printf("hcrypto hsiphash invalid parameters: %s\r\n",same?"ok":"failed");
        ok=same && ok;
    }
    {
        uint8_t key[HSIPHASH_KEY_SIZE];
        uint8_t message[8]= {1,2,3,4,5,6,7,8};
        uint8_t tag1[HSIPHASH_TAG_SIZE];
        uint8_t tag2[HSIPHASH_TAG_SIZE];
        bool same=hsiphash_test_hex("000102030405060708090a0b0c0d0e0f",key,sizeof(key))
                  && (hsiphash(message,sizeof(message),key,tag1)==0);
        message[0]^=0x01;
        same=same && (hsiphash(message,sizeof(message),key,tag2)==0)
             && (memcmp(tag1,tag2,sizeof(tag1))!=0);
        message[0]^=0x01;
        key[0]^=0x01;
        same=same && (hsiphash(message,sizeof(message),key,tag2)==0)
             && (memcmp(tag1,tag2,sizeof(tag1))!=0);
        printf("hcrypto hsiphash tamper: %s\r\n",same?"ok":"failed");
        ok=same && ok;
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hsiphash_test(argc,argv);
}
