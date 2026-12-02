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

int huuid_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    {
        huuid_short16_t ble_uuid=0xFFF0;
        huuid_t simple_uuid0= {0};
        huuid_uuid_ble_set(simple_uuid0,ble_uuid);
        huuid_string_t uuid0_string= {0},uuid0_string_upper= {0},uuid0_string_lower= {0};
        huuid_unparse(uuid0_string,simple_uuid0);
        huuid_unparse_upper(uuid0_string_upper,simple_uuid0);
        huuid_unparse_lower(uuid0_string_lower,simple_uuid0);
        printf("huuid ble uuid(%04X):%s\tupper %s\tlower %s\r\n",(int)huuid_uuid_ble_get(simple_uuid0),uuid0_string,uuid0_string_upper,uuid0_string_lower);
    }
    {
        //测试uuid格式化
        srand(time(NULL));
        for(size_t i=0; i<10; i++)
        {
            huuid_t uuid= {0};
            for(size_t j=0; j<sizeof(uuid); j++)
            {
                uuid[j]=rand()%0x100;
            }
            {
                //随机uuid
                huuid_random_uuid_format(uuid);
                huuid_string_t uuid_string= {0};
                huuid_unparse(uuid_string,uuid);
                printf("huuid uuid_random:%s\r\n",uuid_string);
                {
                    //测试解析
                    huuid_t uuid1= {0};
                    huuid_parse(uuid1,uuid_string);
                    huuid_string_t uuid1_string= {0};
                    huuid_unparse(uuid1_string,uuid1);
                    printf("huuid uuid parse:%s\r\n",uuid1_string);
                    if(strcmp(uuid_string,uuid1_string)!=0)
                    {
                        ok=false;
                    }
                }
            }
            {
                //时间顺序+随机 uuid
                uint64_t unix_ts_ms=time(NULL)*1000; /**< 实际应用中应当使用getimeofday可获取毫秒数的函数，此处仅用于测试 */
                huuid_t uuid1;
                huuid_copy(uuid1,uuid);
                huuid_time_ordered_random_uuid_format(uuid1,unix_ts_ms);
                huuid_string_t uuid_string= {0};
                huuid_unparse(uuid_string,uuid1);
                printf("huuid uuid_time_ordered_random:%s\r\n",uuid_string);
            }
            {
                //自定义uuid
                huuid_t uuid1;
                huuid_copy(uuid1,uuid);
                huuid_custom_uuid_format(uuid1);
                huuid_string_t uuid_string= {0};
                huuid_unparse(uuid_string,uuid1);
                printf("huuid uuid_custom:%s\r\n",uuid_string);
            }
        }

        {
            huuid_node_t node= {0};
            for(size_t j=0; j<sizeof(node); j++)
            {
                node[j]=rand()%0x100;
            }
            huuid_node_format(node);
            uint64_t unix_ts_us =   time(NULL)*1000000; /**< 实际应用中应当使用getimeofday可获取毫秒数的函数，此处仅用于测试 */
            uint16_t clock_seq  =   0xf4f;/**< 此处需要实际的值，此处仅用于测试*/
            {
                huuid_t uuid;
                huuid_time_uuid_format(uuid,huuid_timestamp_convert(unix_ts_us),clock_seq,node);
                huuid_string_t uuid_string;
                huuid_unparse(uuid_string,uuid);
                printf("huuid uuid v1:%s\r\n",uuid_string);
            }
            {
                huuid_t uuid;
                huuid_time_be_uuid_format(uuid,huuid_timestamp_convert(unix_ts_us),clock_seq,node);
                huuid_string_t uuid_string;
                huuid_unparse(uuid_string,uuid);
                printf("huuid uuid v6:%s\r\n",uuid_string);
            }
        }

        {
            //uuid V3
            huuid_t uuid;
            const char *name="a";
            huuid_md5_uuid_generate(uuid,(const uint8_t *)name,strlen(name),huuid_url_uuid);
            huuid_string_t uuid_string;
            huuid_unparse(uuid_string,uuid);
            printf("huuid uuid v3:name=%s,uuid=%s\r\n",name,uuid_string);
        }

        {
            //uuid V5
            huuid_t uuid;
            const char *name="a";
            huuid_sha1_uuid_generate(uuid,(const uint8_t *)name,strlen(name),huuid_url_uuid);
            huuid_string_t uuid_string;
            huuid_unparse(uuid_string,uuid);
            printf("huuid uuid v5:name=%s,uuid=%s\r\n",name,uuid_string);
        }
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return huuid_test(argc,argv);
}
