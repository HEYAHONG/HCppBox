/*
 * hcppbox 单元测试
 * 本文件参考 test/HCPPObjectTest/Parent.cpp 中的测试内容。
 */
#include <stdio.h>
#include <stdint.h>
#include <utility>
#include "HCPPBox.h"

class HCPPObjectParentTestItem:public HCPPObject
{
    O_HCPPOBJECT
public:
    HCPPObjectParentTestItem(HCPPObject *parent=NULL):HCPPObject(parent)
    {
        printf("hcppobject parent:new item %p\r\n",GetVoidPtr());
    }
    HCPPObjectParentTestItem(HCPPObjectParentTestItem &other):HCPPObject(other)
    {
        printf("hcppobject parent:new item(copy) %p\r\n",GetVoidPtr());
    }
    HCPPObjectParentTestItem(HCPPObjectParentTestItem &&other):HCPPObject(std::forward<HCPPObjectParentTestItem>(other))
    {
        printf("hcppobject parent:new item(move) %p\r\n",GetVoidPtr());
    }
    ~HCPPObjectParentTestItem()
    {
        printf("hcppobject parent:delete item %p\r\n",GetVoidPtr());
    }
};

static size_t hcppobject_parent_child_count(HCPPObject *obj)
{
    size_t count=0;
    obj->EnumChild([&count](const HCPPObject * const child)
    {
        (void)child;
        count++;
    });
    return count;
}

int hcppobject_parent_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    {
        printf("hcppobject parent:base test\r\n");
        HCPPObjectParentTestItem *root=new HCPPObjectParentTestItem;
        HCPPObjectParentTestItem *leaf_1=new HCPPObjectParentTestItem(root);
        new HCPPObjectParentTestItem(root);
        new HCPPObjectParentTestItem(root);
        HCPPObjectParentTestItem *leaf_2_1=new HCPPObjectParentTestItem(leaf_1);
        new HCPPObjectParentTestItem(leaf_1);
        new HCPPObjectParentTestItem(leaf_1);

        if(leaf_1->GetParent()!=root || leaf_2_1->GetParent()!=leaf_1)
        {
            ok=false;
        }
        if(leaf_2_1->GetTopHCPPObject()!=root)
        {
            ok=false;
        }
        if(hcppobject_parent_child_count(root)!=3 || hcppobject_parent_child_count(leaf_1)!=3)
        {
            ok=false;
        }
        delete root;
    }

    {
        printf("hcppobject parent:copy test\r\n");
        HCPPObjectParentTestItem *root=new HCPPObjectParentTestItem;
        HCPPObjectParentTestItem *leaf_1=new HCPPObjectParentTestItem(root);
        new HCPPObjectParentTestItem(leaf_1);
        new HCPPObjectParentTestItem(leaf_1);

        HCPPObjectParentTestItem *copy=new HCPPObjectParentTestItem(*leaf_1);
        if(copy->GetParent()!=root || hcppobject_parent_child_count(copy)!=0)
        {
            ok=false;
        }
        delete root;
    }

    {
        printf("hcppobject parent:move test\r\n");
        HCPPObjectParentTestItem *root=new HCPPObjectParentTestItem;
        HCPPObjectParentTestItem *leaf_1=new HCPPObjectParentTestItem(root);
        new HCPPObjectParentTestItem(leaf_1);
        new HCPPObjectParentTestItem(leaf_1);

        HCPPObjectParentTestItem *moved=new HCPPObjectParentTestItem(std::move(*leaf_1));
        if(moved->GetParent()!=root || hcppobject_parent_child_count(moved)!=2)
        {
            ok=false;
        }
        delete root;
    }

    printf("hcppobject_parent_test:%s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcppobject_parent_test(argc,argv);
}
