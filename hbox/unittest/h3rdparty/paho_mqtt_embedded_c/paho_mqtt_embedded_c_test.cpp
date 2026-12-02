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

//测试paho.mqtt.embedded-c头文件引入功能
#include H3RDPARTY_PAHO_MQTT_EMBEDDED_C_PACKET_HEADER

int paho_mqtt_embedded_c_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    printf("h3rdparty paho.mqtt.embedded-c header included\r\n");
    return 0;
}

int main(int argc,const char *argv[])
{
    return paho_mqtt_embedded_c_test(argc,argv);
}
