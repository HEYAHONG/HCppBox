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
#include "../../hmemory/hrbtree.h"
#include "../hasn1.h"
#include <stddef.h>

#define HX509_POLICY_OID_MAX        (32)

typedef struct
{
    hrbtree_node_t node;
    uint8_t oid[HX509_POLICY_OID_MAX];
    size_t length;
} hx509_policy_node_t;

struct hx509_policy_tree
{
    hrbtree_t policies;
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

static uintptr_t hx509_policy_hash(const uint8_t *oid,size_t length)
{
    uint64_t hash=1469598103934665603ULL;
    for(size_t i=0; i<length; i++)
    {
        hash^=oid[i];
        hash*=1099511628211ULL;
    }
    return (uintptr_t)hash;
}

static hx509_policy_node_t *hx509_policy_node_from_tree_node(hrbtree_node_t *node)
{
    return (hx509_policy_node_t *)((uint8_t *)node-offsetof(hx509_policy_node_t,node));
}

static bool hx509_policy_oid_equals(const uint8_t *left,size_t left_length,const uint8_t *right,size_t right_length)
{
    return (left_length==right_length) && (memcmp(left,right,left_length)==0);
}

static bool hx509_policy_is_any(const uint8_t *oid,size_t length)
{
    return hx509_policy_oid_equals(oid,length,hx509_policy_any_policy,sizeof(hx509_policy_any_policy));
}

typedef struct
{
    const uint8_t *oid;
    size_t length;
    hx509_policy_node_t *node;
} hx509_policy_find_context_t;

static void hx509_policy_find_callback(hrbtree_t *tree,hrbtree_node_t *node,void *usr)
{
    (void)tree;
    hx509_policy_find_context_t *context=(hx509_policy_find_context_t *)usr;
    hx509_policy_node_t *policy=hx509_policy_node_from_tree_node(node);
    if(hx509_policy_oid_equals(policy->oid,policy->length,context->oid,context->length))
    {
        context->node=policy;
    }
}

static hx509_policy_node_t *hx509_policy_find(const hx509_policy_tree_t *tree,const uint8_t *oid,size_t length)
{
    if(tree==NULL)
    {
        return NULL;
    }
    hx509_policy_find_context_t context={oid,length,NULL};
    hrbtree_find(&tree->policies,hx509_policy_hash(oid,length),hx509_policy_find_callback,&context);
    return context.node;
}

static bool hx509_policy_contains(const hx509_policy_tree_t *tree,const uint8_t *oid,size_t length)
{
    return hx509_policy_find(tree,oid,length)!=NULL;
}

static bool hx509_policy_add(hx509_policy_tree_t *tree,const uint8_t *oid,size_t length)
{
    if((tree==NULL) || (length==0) || (length>HX509_POLICY_OID_MAX))
    {
        return false;
    }
    if(hx509_policy_contains(tree,oid,length))
    {
        return true;
    }
    hx509_policy_node_t *node=(hx509_policy_node_t *)hmalloc(sizeof(hx509_policy_node_t));
    if(node==NULL)
    {
        return false;
    }
    memset(node,0,sizeof(*node));
    memcpy(node->oid,oid,length);
    node->length=length;
    hrbtree_node_init(&node->node,hx509_policy_hash(oid,length));
    if(!hrbtree_attach(&tree->policies,&node->node))
    {
        hfree(node);
        return false;
    }
    return true;
}

static bool hx509_policy_remove(hx509_policy_tree_t *tree,const uint8_t *oid,size_t length)
{
    hx509_policy_node_t *node=hx509_policy_find(tree,oid,length);
    if(node==NULL)
    {
        return false;
    }
    hrbtree_detach(&tree->policies,&node->node);
    hfree(node);
    return true;
}

static void hx509_policy_clear(hx509_policy_tree_t *tree)
{
    if(tree==NULL)
    {
        return;
    }
    while(!hrbtree_is_empty(&tree->policies))
    {
        hrbtree_node_t *node=hrbtree_first(&tree->policies);
        if(node==NULL)
        {
            break;
        }
        hrbtree_detach(&tree->policies,node);
        hfree(hx509_policy_node_from_tree_node(node));
    }
}

static bool hx509_policy_copy(hx509_policy_tree_t *dst,const hx509_policy_tree_t *src)
{
    if((dst==NULL) || (src==NULL))
    {
        return false;
    }
    HRBTREE_FOREACH(&src->policies,node)
    {
        hx509_policy_node_t *policy=hx509_policy_node_from_tree_node(node);
        if(!hx509_policy_add(dst,policy->oid,policy->length))
        {
            return false;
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

typedef struct
{
    hx509_policy_tree_t *tree;
} hx509_policy_parse_context_t;

static bool hx509_policy_add_callback(void *usr,const uint8_t *oid,size_t oid_length)
{
    hx509_policy_parse_context_t *context=(hx509_policy_parse_context_t *)usr;
    return hx509_policy_add(context->tree,oid,oid_length);
}

typedef struct
{
    hx509_policy_tree_t *tree;
    bool valid;
} hx509_policy_mapping_context_t;

static bool hx509_policy_mapping_callback(void *usr,const uint8_t *issuer_oid,size_t issuer_oid_length,const uint8_t *subject_oid,size_t subject_oid_length)
{
    hx509_policy_mapping_context_t *context=(hx509_policy_mapping_context_t *)usr;
    if(hx509_policy_is_any(subject_oid,subject_oid_length))
    {
        context->valid=false;
        return false;
    }
    if(hx509_policy_contains(context->tree,issuer_oid,issuer_oid_length))
    {
        hx509_policy_remove(context->tree,issuer_oid,issuer_oid_length);
        if(!hx509_policy_add(context->tree,subject_oid,subject_oid_length))
        {
            context->valid=false;
            return false;
        }
    }
    return true;
}

hx509_policy_tree_t *hx509_policy_tree_create(const hx509_policy_tree_params_t *params)
{
    hx509_policy_tree_t *tree=(hx509_policy_tree_t *)hmalloc(sizeof(hx509_policy_tree_t));
    if(tree==NULL)
    {
        return NULL;
    }
    memset(tree,0,sizeof(*tree));
    hrbtree_init(&tree->policies);
    size_t max_depth=(params==NULL || params->max_depth==0)?16:params->max_depth;
    tree->max_depth=max_depth;
    tree->explicit_policy=(params!=NULL && params->initial_explicit_policy)?0:(max_depth+1);
    tree->inhibit_any_policy=(params!=NULL && params->initial_any_policy_inhibit)?0:(max_depth+1);
    tree->policy_mapping=(params!=NULL && params->initial_policy_mapping_inhibit)?0:(max_depth+1);
    if((params!=NULL) && (params->initial_policies!=NULL) && (params->initial_policy_count>0))
    {
        for(size_t i=0; i<params->initial_policy_count; i++)
        {
            if(!hx509_policy_add(tree,params->initial_policies[i].oid,params->initial_policies[i].length))
            {
                hx509_policy_tree_free(tree);
                return NULL;
            }
        }
    }
    else
    {
        if(!hx509_policy_add(tree,hx509_policy_any_policy,sizeof(hx509_policy_any_policy)))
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
    hx509_policy_clear(tree);
    hfree(tree);
}

size_t hx509_policy_tree_policy_count(const hx509_policy_tree_t *tree)
{
    return (tree==NULL)?0:hrbtree_node_count(&tree->policies);
}

bool hx509_policy_tree_apply(hx509_policy_tree_t *tree,const uint8_t *cert_der,size_t cert_length,bool is_ca)
{
    if((tree==NULL) || (cert_der==NULL))
    {
        return false;
    }
    const uint8_t *value=NULL;
    size_t value_length=0;
    bool has_policies=hx509_policy_get_extension(cert_der,cert_length,hx509_oid_certificate_policies,sizeof(hx509_oid_certificate_policies),&value,&value_length);
    if(has_policies)
    {
        hx509_policy_tree_t *certificate_policies=(hx509_policy_tree_t *)hmalloc(sizeof(hx509_policy_tree_t));
        if(certificate_policies==NULL)
        {
            return false;
        }
        memset(certificate_policies,0,sizeof(*certificate_policies));
        hrbtree_init(&certificate_policies->policies);
        hx509_policy_parse_context_t context={certificate_policies};
        if(!hasn1_x509_certificate_policies_parse(value,value_length,hx509_policy_add_callback,&context))
        {
            hx509_policy_tree_free(certificate_policies);
            return false;
        }

        hx509_policy_tree_t *next=(hx509_policy_tree_t *)hmalloc(sizeof(hx509_policy_tree_t));
        if(next==NULL)
        {
            hx509_policy_tree_free(certificate_policies);
            return false;
        }
        memset(next,0,sizeof(*next));
        hrbtree_init(&next->policies);

        bool cert_has_any=hx509_policy_contains(certificate_policies,hx509_policy_any_policy,sizeof(hx509_policy_any_policy));
        bool current_has_any=hx509_policy_contains(tree,hx509_policy_any_policy,sizeof(hx509_policy_any_policy));
        bool ok=true;
        if(cert_has_any)
        {
            if(current_has_any && (tree->inhibit_any_policy==0))
            {
                ok=ok && hx509_policy_add(next,hx509_policy_any_policy,sizeof(hx509_policy_any_policy));
            }
            ok=ok && hx509_policy_copy(next,tree);
        }
        HRBTREE_FOREACH(&certificate_policies->policies,node)
        {
            hx509_policy_node_t *policy=hx509_policy_node_from_tree_node(node);
            if(hx509_policy_is_any(policy->oid,policy->length))
            {
                continue;
            }
            if(current_has_any || hx509_policy_contains(tree,policy->oid,policy->length))
            {
                ok=ok && hx509_policy_add(next,policy->oid,policy->length);
            }
        }
        hx509_policy_tree_free(certificate_policies);
        if(!ok || hx509_policy_tree_policy_count(next)==0)
        {
            hx509_policy_tree_free(next);
            return false;
        }
        hx509_policy_clear(tree);
        ok=hx509_policy_copy(tree,next);
        hx509_policy_tree_free(next);
        if(!ok)
        {
            return false;
        }
    }
    else if(tree->explicit_policy!=0)
    {
        return false;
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
        if(has_require && ((require+1)<tree->explicit_policy))
        {
            tree->explicit_policy=require+1;
        }
        if(has_inhibit && ((inhibit+1)<tree->policy_mapping))
        {
            tree->policy_mapping=inhibit+1;
        }
    }

    if(hx509_policy_get_extension(cert_der,cert_length,hx509_oid_inhibit_any_policy,sizeof(hx509_oid_inhibit_any_policy),&value,&value_length))
    {
        size_t skip=0;
        if(!hasn1_x509_inhibit_any_policy_parse(value,value_length,&skip))
        {
            return false;
        }
        if((skip+1)<tree->inhibit_any_policy)
        {
            tree->inhibit_any_policy=skip+1;
        }
    }

    if(is_ca && (tree->policy_mapping!=0) && hx509_policy_get_extension(cert_der,cert_length,hx509_oid_policy_mappings,sizeof(hx509_oid_policy_mappings),&value,&value_length))
    {
        hx509_policy_mapping_context_t context={tree,true};
        if(!hasn1_x509_policy_mappings_parse(value,value_length,hx509_policy_mapping_callback,&context) || !context.valid)
        {
            return false;
        }
    }

    if(is_ca)
    {
        if((tree->explicit_policy>0) && (tree->explicit_policy<((size_t)-1)))
        {
            tree->explicit_policy--;
        }
        if((tree->inhibit_any_policy>0) && (tree->inhibit_any_policy<((size_t)-1)))
        {
            tree->inhibit_any_policy--;
        }
        if((tree->policy_mapping>0) && (tree->policy_mapping<((size_t)-1)))
        {
            tree->policy_mapping--;
        }
    }
    return true;
}

static int hx509_policy_process_path(const hx509_path_node_t *chain,size_t count,const hx509_path_validation_params_t *params)
{
    if(count<=1)
    {
        return HX509_PATH_VALIDATION_OK;
    }
    if((params->initial_policy_count==0) && (!params->initial_explicit_policy))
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
    tree_params.max_depth=params->max_depth;
    hx509_policy_tree_t *tree=hx509_policy_tree_create(&tree_params);
    if(tree==NULL)
    {
        return HX509_PATH_VALIDATION_ERROR_INVALID;
    }
    int result=HX509_PATH_VALIDATION_OK;
    for(size_t index=count-2; ; index--)
    {
        if(!hx509_policy_tree_apply(tree,chain[index].der,chain[index].length,index>0))
        {
            result=HX509_PATH_VALIDATION_ERROR_POLICY;
            break;
        }
        if(index==0)
        {
            break;
        }
    }
    if(result==HX509_PATH_VALIDATION_OK && hx509_policy_tree_policy_count(tree)==0)
    {
        result=HX509_PATH_VALIDATION_ERROR_POLICY;
    }
    hx509_policy_tree_free(tree);
    return result;
}
