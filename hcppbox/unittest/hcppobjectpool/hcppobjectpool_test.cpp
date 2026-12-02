/*
 * hcppbox 单元测试
 * 本文件用于测试 HCPPObjectPool 组件。
 */
#include <stdio.h>
#include <string>
#include <vector>
#include "HCPPBox.h"

class HCPPObjectPoolTestItem:public HCPPObject
{
    O_HCPPOBJECT
public:
    HCPPObjectPoolTestItem(HCPPObject *parent=NULL):HCPPObject(parent)
    {
    }
};

int hcppobjectpool_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    std::vector<std::string> id_list= {"root","child","0"};
    std::string id=HCPPObjectPool_Id_Helper(id_list);
    std::vector<std::string> id_list2=HCPPObjectPool_Id_Helper(id);
    printf("hcppobjectpool:id=%s,id_list_size=%d\r\n",id.c_str(),(int)id_list2.size());
    if(id!="root.child.0" || id_list2.size()!=id_list.size())
    {
        ok=false;
    }

    HCPPObjectPoolTestItem *obj=new HCPPObjectPoolTestItem;
    HCPPObjectPool_Set(id,obj);
    if(HCPPObjectPool_Get(id)!=obj)
    {
        ok=false;
    }

    size_t enum_count=0;
    HCPPObjectPool_Enum([&enum_count](std::string enum_id,HCPPObject *enum_obj)
    {
        (void)enum_obj;
        printf("hcppobjectpool:enum id=%s\r\n",enum_id.c_str());
        enum_count++;
    });
    if(enum_count==0)
    {
        ok=false;
    }

    delete obj;
    if(HCPPObjectPool_Get(id)!=NULL)
    {
        ok=false;
    }

    printf("hcppobjectpool_test:%s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcppobjectpool_test(argc,argv);
}
