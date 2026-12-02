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

int cjson_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    h3rdparty_init();
    {
        //cJSON测试
        printf("h3rdparty_test:cJSON start!\r\n");
        hcjson_t * root=hcjson_parse("{\"cJSON\":\"Testing\"}");
        if(root==NULL)
        {
            ok=false;
        }
        if(root!=NULL)
        {
            hcjson_add_bool_to_object(root,"bool",true);
            hcjson_add_null_to_object(root,"null");
            hcjson_add_number_to_object(root,"number",12345);
            hcjson_add_string_to_object(root,"string","ok");
            {
                char buffer[4096];
                buffer[0]='\0';
                if(hcjson_print_preallocated(root,buffer,sizeof(buffer),true))
                {
                    printf("%s\r\n",buffer);
                }
            }
            hcjson_delete(root);
        }
        printf("h3rdparty_test:cJSON end!\r\n");
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return cjson_test(argc,argv);
}
