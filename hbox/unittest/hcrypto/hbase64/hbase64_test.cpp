/*
 * hbox 单元测试
 * 本文件参考 test/HBoxTest 中的测试内容，按组件/子组件拆分。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <thread>
#include <chrono>
#include <functional>
#include <string>
#include <random>
#include <vector>
#include "hbox.h"

static bool hbase64_test_decode_ex_text(const char *encoded,unsigned int flags,const char *expected,size_t expected_length)
{
    uint8_t out[128];
    size_t out_length=0;
    hbase64_decode_status_t status=hbase64_decode_ex(out,sizeof(out),encoded,strlen(encoded),flags,&out_length);
    return (status==HBASE64_DECODE_STATUS_OK) && (out_length==expected_length)
           && ((expected_length==0) || (memcmp(out,expected,expected_length)==0));
}

static bool hbase64_test_decode_ex_invalid(const char *encoded,unsigned int flags)
{
    uint8_t out[128];
    size_t out_length=123;
    hbase64_decode_status_t status=hbase64_decode_ex(out,sizeof(out),encoded,strlen(encoded),flags,&out_length);
    return (status==HBASE64_DECODE_STATUS_INVALID) && (out_length==0);
}

int hbase64_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        {
            printf("hcrypto base64 test1:start!\r\n");
            uint8_t text[]="1";
            char text_encode[32]= {0};
            size_t text_encode_len=hbase64_encode(text_encode,sizeof(text_encode),text,strlen((char *)text));
            uint8_t text_decode[32]= {0};
            size_t text_decode_len=hbase64_decode(text_decode,sizeof(text_decode),text_encode,hbase64_get_encoding_length(text_encode));
            printf("text=%s,encode=%s(%d),decode=%s(%d)\r\n",(char *)text,(char *)text_encode,(int)text_encode_len,(char *)text_decode,(int)text_decode_len);
            bool same=(strcmp((char *)text,(char *)text_decode)==0);
            printf("hcrypto base64 test: %s\r\n",same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            printf("hcrypto base64 test1:end!\r\n");
        }
        {
            printf("hcrypto base64 test2:start!\r\n");
            uint8_t text[]="12";
            char text_encode[32]= {0};
            size_t text_encode_len=hbase64_encode(text_encode,sizeof(text_encode),text,strlen((char *)text));
            uint8_t text_decode[32]= {0};
            size_t text_decode_len=hbase64_decode(text_decode,sizeof(text_decode),text_encode,hbase64_get_encoding_length(text_encode));
            printf("text=%s,encode=%s(%d),decode=%s(%d)\r\n",(char *)text,(char *)text_encode,(int)text_encode_len,(char *)text_decode,(int)text_decode_len);
            bool same=(strcmp((char *)text,(char *)text_decode)==0);
            printf("hcrypto base64 test: %s\r\n",same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            printf("hcrypto base64 test2:end!\r\n");
        }
        {
            printf("hcrypto base64 test3:start!\r\n");
            uint8_t text[]="123";
            char text_encode[32]= {0};
            size_t text_encode_len=hbase64_encode(text_encode,sizeof(text_encode),text,strlen((char *)text));
            uint8_t text_decode[32]= {0};
            size_t text_decode_len=hbase64_decode(text_decode,sizeof(text_decode),text_encode,hbase64_get_encoding_length(text_encode));
            printf("text=%s,encode=%s(%d),decode=%s(%d)\r\n",(char *)text,(char *)text_encode,(int)text_encode_len,(char *)text_decode,(int)text_decode_len);
            bool same=(strcmp((char *)text,(char *)text_decode)==0);
            printf("hcrypto base64 test: %s\r\n",same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            printf("hcrypto base64 test3:end!\r\n");
        }
        {
            printf("hcrypto base64 test4:start!\r\n");
            uint8_t text[]="1234";
            char text_encode[32]= {0};
            size_t text_encode_len=hbase64_encode(text_encode,sizeof(text_encode),text,strlen((char *)text));
            uint8_t text_decode[32]= {0};
            size_t text_decode_len=hbase64_decode(text_decode,sizeof(text_decode),text_encode,hbase64_get_encoding_length(text_encode));
            printf("text=%s,encode=%s(%d),decode=%s(%d)\r\n",(char *)text,(char *)text_encode,(int)text_encode_len,(char *)text_decode,(int)text_decode_len);
            bool same=(strcmp((char *)text,(char *)text_decode)==0);
            printf("hcrypto base64 test: %s\r\n",same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            printf("hcrypto base64 test4:end!\r\n");
        }
        {
            printf("hcrypto base64 test5:start!\r\n");
            uint8_t text[]="12345";
            char text_encode[32]= {0};
            size_t text_encode_len=hbase64_encode(text_encode,sizeof(text_encode),text,strlen((char *)text));
            uint8_t text_decode[32]= {0};
            size_t text_decode_len=hbase64_decode(text_decode,sizeof(text_decode),text_encode,hbase64_get_encoding_length(text_encode));
            printf("text=%s,encode=%s(%d),decode=%s(%d)\r\n",(char *)text,(char *)text_encode,(int)text_encode_len,(char *)text_decode,(int)text_decode_len);
            bool same=(strcmp((char *)text,(char *)text_decode)==0);
            printf("hcrypto base64 test: %s\r\n",same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            printf("hcrypto base64 test5:end!\r\n");
        }
        {
            printf("hcrypto base64 test6:start!\r\n");
            uint8_t text[]="123456";
            char text_encode[32]= {0};
            size_t text_encode_len=hbase64_encode(text_encode,sizeof(text_encode),text,strlen((char *)text));
            uint8_t text_decode[32]= {0};
            size_t text_decode_len=hbase64_decode(text_decode,sizeof(text_decode),text_encode,hbase64_get_encoding_length(text_encode));
            printf("text=%s,encode=%s(%d),decode=%s(%d)\r\n",(char *)text,(char *)text_encode,(int)text_encode_len,(char *)text_decode,(int)text_decode_len);
            bool same=(strcmp((char *)text,(char *)text_decode)==0);
            printf("hcrypto base64 test: %s\r\n",same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            printf("hcrypto base64 test6:end!\r\n");
        }
        {
            printf("hcrypto base64 test7:start!\r\n");
            uint8_t text[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ";
            char text_encode[128]= {0};
            size_t text_encode_len=hbase64_encode(text_encode,sizeof(text_encode),text,strlen((char *)text));
            uint8_t text_decode[128]= {0};
            size_t text_decode_len=hbase64_decode(text_decode,sizeof(text_decode),text_encode,hbase64_get_encoding_length(text_encode));
            printf("text=%s,encode=%s(%d),decode=%s(%d)\r\n",(char *)text,(char *)text_encode,(int)text_encode_len,(char *)text_decode,(int)text_decode_len);
            bool same=(strcmp((char *)text,(char *)text_decode)==0);
            printf("hcrypto base64 test: %s\r\n",same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
            printf("hcrypto base64 test7:end!\r\n");
        }
    }

    {
        static const char encoded[]="QUJDREVGR0g=";
        uint8_t out[4]= {0};
        size_t out_len=hbase64_decode(out,sizeof(out),encoded,sizeof(encoded)-1);
        bool same=(out_len==3) && (memcmp(out,"ABC",3)==0);
        printf("hcrypto base64 capacity test: len=%d %s\r\n",(int)out_len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        static const char encoded[]="QUJD";
        uint8_t out[3]= {0};
        size_t out_len=hbase64_decode(out,sizeof(out),encoded,sizeof(encoded)-1);
        bool same=(out_len==3) && (memcmp(out,"ABC",3)==0);
        printf("hcrypto base64 exact test: len=%d %s\r\n",(int)out_len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        static const char encoded[]="QUJD";
        uint8_t out[2]= {0};
        size_t out_len=hbase64_decode(out,sizeof(out),encoded,sizeof(encoded)-1);
        bool same=(out_len==0);
        printf("hcrypto base64 short test: len=%d %s\r\n",(int)out_len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        static const char encoded[]="QUJDREVGR0g=";
        size_t out_len=hbase64_decode(NULL,0,encoded,sizeof(encoded)-1);
        bool same=(out_len==8);
        printf("hcrypto base64 null test: len=%d %s\r\n",(int)out_len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        static const char encoded[]="QUJDREVGR0g=";
        uint8_t out[8]= {0};
        size_t out_len=hbase64_decode(out,sizeof(out),encoded,sizeof(encoded)-1);
        bool same=(out_len==8) && (memcmp(out,"ABCDEFGH",8)==0);
        printf("hcrypto base64 full test: len=%d %s\r\n",(int)out_len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        char buffer[1]={'X'};
        size_t out_len=hbase64_encode_with_null_terminator(buffer,0,(const uint8_t *)"A",1);
        bool same=(out_len==0) && (buffer[0]=='X');
        printf("hcrypto base64 zero capacity test: len=%d %s\r\n",(int)out_len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        char buffer[5]= {'X','X','X','X','X'};
        size_t out_len=hbase64_encode_with_null_terminator(buffer,sizeof(buffer),(const uint8_t *)"A",1);
        bool same=(out_len==5) && (strcmp(buffer,"QQ==")==0);
        printf("hcrypto base64 exact terminator capacity test: len=%d %s\r\n",(int)out_len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        char buffer[4]= {'X','X','X','X'};
        size_t out_len=hbase64_encode_with_null_terminator(buffer,sizeof(buffer),(const uint8_t *)"A",1);
        bool same=(out_len==0) && (buffer[0]=='X') && (buffer[1]=='X') && (buffer[2]=='X') && (buffer[3]=='X');
        printf("hcrypto base64 exact encoding capacity test: len=%d %s\r\n",(int)out_len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        char buffer[3]= {'X','X','X'};
        size_t out_len=hbase64_encode_with_null_terminator(buffer,sizeof(buffer),(const uint8_t *)"A",1);
        bool same=(out_len==0) && (buffer[0]=='X') && (buffer[1]=='X') && (buffer[2]=='X');
        printf("hcrypto base64 short capacity test: len=%d %s\r\n",(int)out_len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    {
        size_t out_len=hbase64_encode_with_null_terminator(NULL,0,(const uint8_t *)"A",1);
        bool same=(out_len==5);
        printf("hcrypto base64 null terminator length test: len=%d %s\r\n",(int)out_len,same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        static const struct
        {
            const char *encoded;
            const char *decoded;
        } vectors[]=
        {
            {"",""},
            {"Zg==","f"},
            {"Zm8=","fo"},
            {"Zm9v","foo"},
            {"Zm9vYg==","foob"},
            {"Zm9vYmE=","fooba"},
            {"Zm9vYmFy","foobar"}
        };
        bool vectors_ok=true;
        for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
        {
            vectors_ok=vectors_ok && hbase64_test_decode_ex_text(vectors[i].encoded,0,vectors[i].decoded,strlen(vectors[i].decoded));
        }
        printf("hcrypto base64 strict rfc4648 vectors: %s\r\n",vectors_ok?"ok":"failed");
        if(!vectors_ok)
        {
            ok=false;
        }
    }
    {
        bool strict_ok=true;
        strict_ok=strict_ok && hbase64_test_decode_ex_text(" Zm9v\r\nYmFy ",HBASE64_DECODE_FLAG_ALLOW_WHITESPACE,"foobar",6);
        strict_ok=strict_ok && hbase64_test_decode_ex_invalid(" Zm9v\r\nYmFy ",0);
        strict_ok=strict_ok && hbase64_test_decode_ex_text("-_8=",HBASE64_DECODE_FLAG_URL_SAFE,"\xfb\xff",2);
        strict_ok=strict_ok && hbase64_test_decode_ex_invalid("-_8=",0);
        strict_ok=strict_ok && hbase64_test_decode_ex_invalid("+/8=",HBASE64_DECODE_FLAG_URL_SAFE);
        strict_ok=strict_ok && hbase64_test_decode_ex_invalid("QUJ!",0);
        strict_ok=strict_ok && hbase64_test_decode_ex_invalid("Q===",0);
        strict_ok=strict_ok && hbase64_test_decode_ex_invalid("QR==",0);
        strict_ok=strict_ok && hbase64_test_decode_ex_invalid("QQ==AAAA",0);
        strict_ok=strict_ok && hbase64_test_decode_ex_invalid("QQ=A",0);
        strict_ok=strict_ok && hbase64_test_decode_ex_invalid("QUJ=D",0);
        printf("hcrypto base64 strict invalid tests: %s\r\n",strict_ok?"ok":"failed");
        if(!strict_ok)
        {
            ok=false;
        }
    }
    {
        uint8_t out[6]= {0};
        size_t out_len=0;
        bool strict_ok=hbase64_decode_ex(NULL,0,"Zm9vYmFy",8,0,&out_len)==HBASE64_DECODE_STATUS_OK && (out_len==6);
        out_len=0;
        strict_ok=strict_ok && hbase64_decode_ex(out,5,"Zm9vYmFy",8,0,&out_len)==HBASE64_DECODE_STATUS_NO_SPACE && (out_len==6);
        out_len=0;
        strict_ok=strict_ok && hbase64_decode_ex(out,sizeof(out),"Zm9vYmFy",8,0,&out_len)==HBASE64_DECODE_STATUS_OK && (out_len==6)
                     && (memcmp(out,"foobar",6)==0);
        printf("hcrypto base64 strict capacity tests: %s\r\n",strict_ok?"ok":"failed");
        if(!strict_ok)
        {
            ok=false;
        }
    }
    {
        uint8_t out[8]= {0};
        size_t out_len=hbase64_decode(out,sizeof(out),"QR==",4);
        bool legacy_ok=(out_len==1) && (out[0]=='A');
        out_len=hbase64_decode(out,sizeof(out),"QQ==AAAA",8);
        legacy_ok=legacy_ok && (out_len==1) && (out[0]=='A');
        printf("hcrypto base64 legacy lenient tests: %s\r\n",legacy_ok?"ok":"failed");
        if(!legacy_ok)
        {
            ok=false;
        }
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hbase64_test(argc,argv);
}
