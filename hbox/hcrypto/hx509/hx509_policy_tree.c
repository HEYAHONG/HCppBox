/***************************************************************
 * Name:      hx509_policy_tree.c
 * Purpose:   实现证书策略树
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-03
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hx509.h"
#include "../../hdefaults.h"
#include "../hasn1.h"
#include <stddef.h>

/** 策略OID最大长度 */
#define HX509_POLICY_OID_MAX            (32)
/** 单个节点保存的期望策略最大数量 */
#define HX509_POLICY_EXPECTED_MAX       (16)
/** 策略树节点上限,避免恶意证书导致策略树无限增长 */
#define HX509_POLICY_NODE_MAX           (1024)

/*
 * 证书策略树节点。
 *
 * 证书策略树是按证书层级展开的N叉树:每个节点通过parent/first_child/next_sibling
 * 表示父子与兄弟关系;同一层的节点再通过level_next串成链表,便于逐层处理。
 * 不能用hrbtree表示,hrbtree是按节点值组织的二叉搜索树,只能表达"集合",
 * 无法表达策略树所需的层级、父子关系与期望策略集。
 *
 * expected为节点的期望策略集合。普通节点的期望策略为自身OID;
 * 策略映射会向对应节点追加映射后的subjectDomainPolicy。
 */
typedef struct hx509_policy_node
{
    uint8_t oid[HX509_POLICY_OID_MAX];
    size_t length;
    uint8_t expected[HX509_POLICY_EXPECTED_MAX][HX509_POLICY_OID_MAX];
    size_t expected_length[HX509_POLICY_EXPECTED_MAX];
    size_t expected_count;
    bool mapped;
    struct hx509_policy_node *parent;
    struct hx509_policy_node *first_child;
    struct hx509_policy_node *last_child;
    struct hx509_policy_node *prev_sibling;
    struct hx509_policy_node *next_sibling;
    struct hx509_policy_node *level_next;
    size_t child_count;
} hx509_policy_node_t;

struct hx509_policy_tree
{
    hx509_policy_node_t *root;
    hx509_policy_node_t *frontier;
    size_t depth;
    size_t node_count;
    size_t explicit_policy;
    size_t inhibit_any_policy;
    size_t policy_mapping;
    size_t max_depth;
};

static const uint8_t hx509_policy_any_policy[] = {0x55,0x1D,0x20,0x00};
static const uint8_t hx509_oid_certificate_policies[] = {0x55,0x1D,0x20};
static const uint8_t hx509_oid_policy_mappings[] = {0x55,0x1D,0x21};
static const uint8_t hx509_oid_policy_constraints[] = {0x55,0x1D,0x24};
static const uint8_t hx509_oid_inhibit_any_policy[] = {0x55,0x1D,0x36};

static bool hx509_policy_oid_equals(const uint8_t *left,size_t left_length,const uint8_t *right,size_t right_length)
{
    return (left_length==right_length) && (memcmp(left,right,left_length)==0);
}

static bool hx509_policy_is_any(const uint8_t *oid,size_t length)
{
    return hx509_policy_oid_equals(oid,length,hx509_policy_any_policy,sizeof(hx509_policy_any_policy));
}

static bool hx509_policy_node_expected_contains(const hx509_policy_node_t *node,const uint8_t *oid,size_t length)
{
    if((node==NULL) || (oid==NULL))
    {
        return false;
    }
    for(size_t i=0; i<node->expected_count; i++)
    {
        if(hx509_policy_oid_equals(node->expected[i],node->expected_length[i],oid,length))
        {
            return true;
        }
    }
    return false;
}

static bool hx509_policy_node_expected_any(const hx509_policy_node_t *node)
{
    return hx509_policy_node_expected_contains(node,hx509_policy_any_policy,sizeof(hx509_policy_any_policy));
}

static bool hx509_policy_node_add_expected(hx509_policy_node_t *node,const uint8_t *oid,size_t length)
{
    if((node==NULL) || (oid==NULL) || (length==0) || (length>HX509_POLICY_OID_MAX))
    {
        return false;
    }
    if(hx509_policy_node_expected_contains(node,oid,length))
    {
        return true;
    }
    if(node->expected_count>=HX509_POLICY_EXPECTED_MAX)
    {
        return false;
    }
    memcpy(node->expected[node->expected_count],oid,length);
    node->expected_length[node->expected_count]=length;
    node->expected_count++;
    return true;
}

static hx509_policy_node_t *hx509_policy_node_new(const uint8_t *oid,size_t length)
{
    if((oid==NULL) || (length==0) || (length>HX509_POLICY_OID_MAX))
    {
        return NULL;
    }
    hx509_policy_node_t *node=(hx509_policy_node_t *)hmalloc(sizeof(hx509_policy_node_t));
    if(node==NULL)
    {
        return NULL;
    }
    memset(node,0,sizeof(*node));
    memcpy(node->oid,oid,length);
    node->length=length;
    if(!hx509_policy_node_add_expected(node,oid,length))
    {
        hfree(node);
        return NULL;
    }
    return node;
}

static void hx509_policy_node_free(hx509_policy_node_t *node)
{
    if(node==NULL)
    {
        return;
    }
    hx509_policy_node_t *child=node->first_child;
    while(child!=NULL)
    {
        hx509_policy_node_t *next=child->next_sibling;
        hx509_policy_node_free(child);
        child=next;
    }
    hfree(node);
}

static hx509_policy_node_t *hx509_policy_node_find_child(const hx509_policy_node_t *parent,const uint8_t *oid,size_t length)
{
    if(parent==NULL)
    {
        return NULL;
    }
    for(hx509_policy_node_t *child=parent->first_child; child!=NULL; child=child->next_sibling)
    {
        if(hx509_policy_oid_equals(child->oid,child->length,oid,length))
        {
            return child;
        }
    }
    return NULL;
}

static void hx509_policy_node_append_child(hx509_policy_node_t *parent,hx509_policy_node_t *child)
{
    child->parent=parent;
    child->prev_sibling=parent->last_child;
    child->next_sibling=NULL;
    if(parent->last_child!=NULL)
    {
        parent->last_child->next_sibling=child;
    }
    else
    {
        parent->first_child=child;
    }
    parent->last_child=child;
    parent->child_count++;
}

static void hx509_policy_node_unlink(hx509_policy_node_t *node)
{
    if((node==NULL) || (node->parent==NULL))
    {
        return;
    }
    if(node->prev_sibling!=NULL)
    {
        node->prev_sibling->next_sibling=node->next_sibling;
    }
    else
    {
        node->parent->first_child=node->next_sibling;
    }
    if(node->next_sibling!=NULL)
    {
        node->next_sibling->prev_sibling=node->prev_sibling;
    }
    else
    {
        node->parent->last_child=node->prev_sibling;
    }
    node->parent->child_count--;
    node->parent=NULL;
    node->prev_sibling=NULL;
    node->next_sibling=NULL;
}

static void hx509_policy_list_append(hx509_policy_node_t **head,hx509_policy_node_t **tail,hx509_policy_node_t *node)
{
    node->level_next=NULL;
    if(*tail!=NULL)
    {
        (*tail)->level_next=node;
    }
    else
    {
        *head=node;
    }
    *tail=node;
}

/** 在parent下追加子节点,并同时加入本层链表
 *
 * 返回NULL表示内存不足或节点数超过上限。
 */
static hx509_policy_node_t *hx509_policy_add_child(hx509_policy_tree_t *tree,hx509_policy_node_t *parent,const uint8_t *oid,size_t length,hx509_policy_node_t **head,hx509_policy_node_t **tail)
{
    if((tree==NULL) || (parent==NULL))
    {
        return NULL;
    }
    hx509_policy_node_t *existing=hx509_policy_node_find_child(parent,oid,length);
    if(existing!=NULL)
    {
        return existing;
    }
    if(tree->node_count>=HX509_POLICY_NODE_MAX)
    {
        return NULL;
    }
    hx509_policy_node_t *node=hx509_policy_node_new(oid,length);
    if(node==NULL)
    {
        return NULL;
    }
    hx509_policy_node_append_child(parent,node);
    hx509_policy_list_append(head,tail,node);
    tree->node_count++;
    return node;
}

/** 清理当前层所有节点(保留根节点) */
static void hx509_policy_clear_frontier(hx509_policy_tree_t *tree)
{
    hx509_policy_node_t *node=tree->frontier;
    while(node!=NULL)
    {
        hx509_policy_node_t *next=node->level_next;
        if(node->parent!=NULL)
        {
            hx509_policy_node_unlink(node);
            tree->node_count--;
            hfree(node);
        }
        node=next;
    }
    tree->frontier=NULL;
}

/** 丢弃本次新生成的节点 */
static void hx509_policy_discard_new(hx509_policy_tree_t *tree,hx509_policy_node_t *head)
{
    while(head!=NULL)
    {
        hx509_policy_node_t *next=head->level_next;
        hx509_policy_node_unlink(head);
        tree->node_count--;
        hfree(head);
        head=next;
    }
}

/** 策略映射被抑制时删除由映射产生的节点 */
static void hx509_policy_drop_mapped(hx509_policy_tree_t *tree)
{
    hx509_policy_node_t *head=NULL;
    hx509_policy_node_t *tail=NULL;
    hx509_policy_node_t *node=tree->frontier;
    while(node!=NULL)
    {
        hx509_policy_node_t *next=node->level_next;
        if((node->parent!=NULL) && node->mapped)
        {
            hx509_policy_node_unlink(node);
            tree->node_count--;
            hfree(node);
        }
        else
        {
            hx509_policy_list_append(&head,&tail,node);
        }
        node=next;
    }
    tree->frontier=head;
}

/** 删除当前层中没有子节点的节点 */
static void hx509_policy_prune(hx509_policy_tree_t *tree)
{
    hx509_policy_node_t *node=tree->frontier;
    while(node!=NULL)
    {
        hx509_policy_node_t *next=node->level_next;
        if((node->parent!=NULL) && (node->child_count==0))
        {
            hx509_policy_node_unlink(node);
            tree->node_count--;
            hfree(node);
        }
        node=next;
    }
}

typedef struct
{
    hx509_policy_tree_t *tree;
    hx509_policy_node_t *head;
    hx509_policy_node_t *tail;
    bool allow_any;
} hx509_policy_link_context_t;

static bool hx509_policy_link_policy(hx509_policy_link_context_t *context,const uint8_t *oid,size_t length)
{
    if((context==NULL) || (context->tree==NULL))
    {
        return false;
    }
    if(hx509_policy_is_any(oid,length))
    {
        if(!context->allow_any)
        {
            return true;
        }
        /*
         * 证书中的anyPolicy可以匹配上一层节点的全部期望策略,
         * 为每个期望策略生成子节点。
         */
        for(hx509_policy_node_t *node=context->tree->frontier; node!=NULL; node=node->level_next)
        {
            for(size_t i=0; i<node->expected_count; i++)
            {
                if(hx509_policy_add_child(context->tree,node,node->expected[i],node->expected_length[i],&context->head,&context->tail)==NULL)
                {
                    return false;
                }
            }
        }
        return true;
    }
    for(hx509_policy_node_t *node=context->tree->frontier; node!=NULL; node=node->level_next)
    {
        if(hx509_policy_node_expected_contains(node,oid,length) || hx509_policy_node_expected_any(node))
        {
            if(hx509_policy_add_child(context->tree,node,oid,length,&context->head,&context->tail)==NULL)
            {
                return false;
            }
        }
    }
    return true;
}

static bool hx509_policy_link_callback(void *usr,const uint8_t *oid,size_t oid_length)
{
    return hx509_policy_link_policy((hx509_policy_link_context_t *)usr,oid,oid_length);
}

typedef struct
{
    hx509_policy_tree_t *tree;
    bool valid;
} hx509_policy_mapping_context_t;

static bool hx509_policy_mapping_callback(void *usr,const uint8_t *issuer_oid,size_t issuer_oid_length,const uint8_t *subject_oid,size_t subject_oid_length)
{
    hx509_policy_mapping_context_t *context=(hx509_policy_mapping_context_t *)usr;
    if(hx509_policy_is_any(issuer_oid,issuer_oid_length) || hx509_policy_is_any(subject_oid,subject_oid_length))
    {
        context->valid=false;
        return false;
    }
    for(hx509_policy_node_t *node=context->tree->frontier; node!=NULL; node=node->level_next)
    {
        if(hx509_policy_oid_equals(node->oid,node->length,issuer_oid,issuer_oid_length))
        {
            if(!hx509_policy_node_add_expected(node,subject_oid,subject_oid_length))
            {
                context->valid=false;
                return false;
            }
            node->mapped=true;
        }
    }
    return true;
}

static bool hx509_policy_get_extension(const uint8_t *der,size_t length,const uint8_t *oid,size_t oid_length,const uint8_t **value,size_t *value_length)
{
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(der,length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    bool critical=false;
    return hx509_extension_get(&object.data.certificate.extensions,oid,oid_length,value,value_length,&critical);
}

static bool hx509_policy_certificate_self_issued(const uint8_t *der,size_t length)
{
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(der,length,"CERTIFICATE",&object,NULL,NULL)
            || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
    {
        return false;
    }
    return (object.data.certificate.issuer.length==object.data.certificate.subject.length)
           && (memcmp(object.data.certificate.issuer.data,object.data.certificate.subject.data,
                      object.data.certificate.issuer.length)==0);
}

static bool hx509_policy_tree_valid(const hx509_policy_tree_t *tree)
{
    return (tree!=NULL) && (tree->frontier!=NULL) && (tree->frontier!=tree->root);
}

hx509_policy_tree_t *hx509_policy_tree_create(const hx509_policy_tree_params_t *params)
{
    hx509_policy_tree_t *tree=(hx509_policy_tree_t *)hmalloc(sizeof(hx509_policy_tree_t));
    if(tree==NULL)
    {
        return NULL;
    }
    memset(tree,0,sizeof(*tree));
    size_t max_depth=(params==NULL || params->max_depth==0)?16:params->max_depth;
    tree->max_depth=max_depth;
    tree->explicit_policy=(params!=NULL && params->initial_explicit_policy)?0:(max_depth+1);
    tree->inhibit_any_policy=(params!=NULL && params->initial_any_policy_inhibit)?0:(max_depth+1);
    tree->policy_mapping=(params!=NULL && params->initial_policy_mapping_inhibit)?0:(max_depth+1);

    tree->root=hx509_policy_node_new(hx509_policy_any_policy,sizeof(hx509_policy_any_policy));
    if(tree->root==NULL)
    {
        hfree(tree);
        return NULL;
    }
    /*
     * 根节点只作为策略树的起点,其期望策略集合由初始策略集决定。
     */
    tree->root->expected_count=0;
    tree->node_count=1;
    tree->frontier=tree->root;
    if((params!=NULL) && (params->initial_policies!=NULL) && (params->initial_policy_count>0))
    {
        for(size_t i=0; i<params->initial_policy_count; i++)
        {
            if(!hx509_policy_node_add_expected(tree->root,params->initial_policies[i].oid,params->initial_policies[i].length))
            {
                hx509_policy_tree_free(tree);
                return NULL;
            }
        }
    }
    else
    {
        if(!hx509_policy_node_add_expected(tree->root,hx509_policy_any_policy,sizeof(hx509_policy_any_policy)))
        {
            hx509_policy_tree_free(tree);
            return NULL;
        }
    }
    return tree;
}

void hx509_policy_tree_free(hx509_policy_tree_t *tree)
{
    if(tree==NULL)
    {
        return;
    }
    hx509_policy_node_free(tree->root);
    hfree(tree);
}

size_t hx509_policy_tree_policy_count(const hx509_policy_tree_t *tree)
{
    if(tree==NULL)
    {
        return 0;
    }
    size_t count=0;
    for(const hx509_policy_node_t *node=tree->frontier; node!=NULL; node=node->level_next)
    {
        if(node->parent!=NULL)
        {
            count++;
        }
    }
    return count;
}

static bool hx509_policy_tree_apply_internal(hx509_policy_tree_t *tree,const uint8_t *cert_der,size_t cert_length,bool is_ca,bool is_final)
{
    if((tree==NULL) || (cert_der==NULL))
    {
        return false;
    }
    if(tree->depth>=tree->max_depth)
    {
        return false;
    }

    bool self_issued=hx509_policy_certificate_self_issued(cert_der,cert_length);
    const uint8_t *value=NULL;
    size_t value_length=0;

    bool has_policies=hx509_policy_get_extension(cert_der,cert_length,hx509_oid_certificate_policies,sizeof(hx509_oid_certificate_policies),&value,&value_length);
    if(!has_policies)
    {
        /*
         * 证书没有CertificatePolicies扩展,当前层的策略无法继续向下传递。
         */
        hx509_policy_clear_frontier(tree);
    }
    else if(tree->frontier!=NULL)
    {
        if(tree->policy_mapping==0)
        {
            hx509_policy_drop_mapped(tree);
        }
        hx509_policy_link_context_t context;
        memset(&context,0,sizeof(context));
        context.tree=tree;
        context.allow_any=(tree->inhibit_any_policy!=0) || (self_issued && !is_final);
        if(!hasn1_x509_certificate_policies_parse(value,value_length,hx509_policy_link_callback,&context))
        {
            hx509_policy_discard_new(tree,context.head);
            return false;
        }
        hx509_policy_prune(tree);
        tree->frontier=context.head;
    }
    tree->depth++;

    if((tree->explicit_policy==0) && !hx509_policy_tree_valid(tree))
    {
        return false;
    }

    if(!is_final)
    {
        if(is_ca && (tree->policy_mapping!=0)
                && hx509_policy_get_extension(cert_der,cert_length,hx509_oid_policy_mappings,sizeof(hx509_oid_policy_mappings),&value,&value_length))
        {
            hx509_policy_mapping_context_t context={tree,true};
            if(!hasn1_x509_policy_mappings_parse(value,value_length,hx509_policy_mapping_callback,&context) || !context.valid)
            {
                return false;
            }
        }

        if(!self_issued)
        {
            if(tree->explicit_policy>0)
            {
                tree->explicit_policy--;
            }
            if(tree->policy_mapping>0)
            {
                tree->policy_mapping--;
            }
            if(tree->inhibit_any_policy>0)
            {
                tree->inhibit_any_policy--;
            }
        }

        if(hx509_policy_get_extension(cert_der,cert_length,hx509_oid_policy_constraints,sizeof(hx509_oid_policy_constraints),&value,&value_length))
        {
            bool has_require=false;
            bool has_inhibit=false;
            size_t require=0;
            size_t inhibit=0;
            if(!hasn1_x509_policy_constraints_parse(value,value_length,&has_require,&require,&has_inhibit,&inhibit))
            {
                return false;
            }
            if(has_require && (require<tree->explicit_policy))
            {
                tree->explicit_policy=require;
            }
            if(has_inhibit && (inhibit<tree->policy_mapping))
            {
                tree->policy_mapping=inhibit;
            }
        }

        if(hx509_policy_get_extension(cert_der,cert_length,hx509_oid_inhibit_any_policy,sizeof(hx509_oid_inhibit_any_policy),&value,&value_length))
        {
            size_t skip=0;
            if(!hasn1_x509_inhibit_any_policy_parse(value,value_length,&skip))
            {
                return false;
            }
            if(skip<tree->inhibit_any_policy)
            {
                tree->inhibit_any_policy=skip;
            }
        }
    }
    else
    {
        if(tree->explicit_policy>0)
        {
            tree->explicit_policy--;
        }
        if(hx509_policy_get_extension(cert_der,cert_length,hx509_oid_policy_constraints,sizeof(hx509_oid_policy_constraints),&value,&value_length))
        {
            bool has_require=false;
            bool has_inhibit=false;
            size_t require=0;
            size_t inhibit=0;
            if(!hasn1_x509_policy_constraints_parse(value,value_length,&has_require,&require,&has_inhibit,&inhibit))
            {
                return false;
            }
            if(has_require && (require==0))
            {
                tree->explicit_policy=0;
            }
        }
    }
    return true;
}

bool hx509_policy_tree_apply(hx509_policy_tree_t *tree,const uint8_t *cert_der,size_t cert_length,bool is_ca)
{
    return hx509_policy_tree_apply_internal(tree,cert_der,cert_length,is_ca,!is_ca);
}

static int hx509_policy_process_path(const hx509_path_node_t *chain,size_t count,const hx509_path_validation_params_t *params)
{
    if(count<=1)
    {
        return HX509_PATH_VALIDATION_OK;
    }
    hx509_policy_tree_params_t tree_params;
    memset(&tree_params,0,sizeof(tree_params));
    tree_params.initial_policies=params->initial_policies;
    tree_params.initial_policy_count=params->initial_policy_count;
    tree_params.initial_explicit_policy=params->initial_explicit_policy;
    tree_params.initial_policy_mapping_inhibit=params->initial_policy_mapping_inhibit;
    tree_params.initial_any_policy_inhibit=params->initial_any_policy_inhibit;
    tree_params.max_depth=count-1;
    hx509_policy_tree_t *tree=hx509_policy_tree_create(&tree_params);
    if(tree==NULL)
    {
        return HX509_PATH_VALIDATION_ERROR_INVALID;
    }
    int result=HX509_PATH_VALIDATION_OK;
    for(size_t index=count-2; ; index--)
    {
        if(!hx509_policy_tree_apply_internal(tree,chain[index].der,chain[index].length,index>0,index==0))
        {
            result=HX509_PATH_VALIDATION_ERROR_POLICY;
            break;
        }
        if(index==0)
        {
            break;
        }
    }
    if(result==HX509_PATH_VALIDATION_OK
            && !((tree->explicit_policy>0) || hx509_policy_tree_valid(tree)))
    {
        result=HX509_PATH_VALIDATION_ERROR_POLICY;
    }
    hx509_policy_tree_free(tree);
    return result;
}
