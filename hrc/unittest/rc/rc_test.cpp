/*
 * hrc 单元测试
 * 本文件参考 test/HRCTest 中的测试内容。
 */
#include <stdio.h>
#include <string.h>
#include "hrc.h"

static size_t rc_enum_count=0;
static size_t rc_enum_banner_length=0;
static size_t rc_enum_total_length=0;

int rc_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;

    const unsigned char *banner=RCGetHandle("banner");
    size_t banner_size=RCGetSize("banner");
    bool banner_found=(banner!=NULL && banner_size!=0);
    if(banner_found)
    {
        printf("hrc banner:\r\n%.*s\r\n",(int)banner_size,banner);
    }

    printf("hrc RCEnum:\r\n");
    printf("\t| %-64s\t| %s\r\n","Name","Length");
    rc_enum_count=0;
    rc_enum_banner_length=0;
    rc_enum_total_length=0;
    RCEnum([](const unsigned char *Name,size_t NameLength,const unsigned char *Resource,size_t ResourceLength)
    {
        (void)Resource;
        rc_enum_count++;
        rc_enum_total_length+=ResourceLength;
        size_t name_len=NameLength;
        if(name_len>0 && Name[name_len-1]=='\0')
        {
            name_len--;
        }
        if(name_len==strlen("banner") && memcmp(Name,"banner",name_len)==0)
        {
            rc_enum_banner_length=ResourceLength;
        }
        printf("\t| %-64.*s\t| %d\r\n",(int)NameLength,Name,(int)ResourceLength);
    });

    printf("hrc:resource_count=%d,total_length=%d,banner=%s(length=%d)\r\n",
           (int)rc_enum_count,
           (int)rc_enum_total_length,
           banner_found?"found":"not found",
           (int)rc_enum_banner_length);

    if(rc_enum_count==0)
    {
        /*
         * 未设置资源目录(HRC_FS_ROOT_DIR)时，RC不包含任何资源。
         * 此时仅打印提示，不将测试判为失败。
         */
        printf("rc_test:no resource,HRC_FS_ROOT_DIR may not be set,skip\r\n");
        return 0;
    }

    if(!banner_found || rc_enum_banner_length==0)
    {
        printf("rc_test:failed\r\n");
        return 1;
    }
    printf("rc_test:ok\r\n");
    return 0;
}

int main(int argc,const char *argv[])
{
    return rc_test(argc,argv);
}
