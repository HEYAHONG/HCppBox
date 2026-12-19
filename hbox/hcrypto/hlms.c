/***************************************************************
 * Name:      hlms.c
 * Purpose:   实现LMS/HSS(RFC 8554)接口
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-12
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "hlms.h"
#include "../hdefaults.h"
#include "hsha.h"
#include "hsecurezero.h"
#include "hconstanttime.h"
#include <string.h>

#define HLMS_SIZE_I                 16
#define HLMS_SIZE_Q                 4
#define HLMS_SIZE_LMS_TYPE          4
#define HLMS_SIZE_OTS_TYPE          4
#define HLMS_SIZE_CHECKSUM          2
#define HLMS_MAX_TREE_HEIGHT        25

#define HLMS_D_PBLC                 0x8080u
#define HLMS_D_MESG                 0x8181u
#define HLMS_D_LEAF                 0x8282u
#define HLMS_D_INTR                 0x8383u

typedef enum hlms_hash_kind
{
    HLMS_HASH_SHA256=1,
    HLMS_HASH_SHAKE256=2
} hlms_hash_kind_t;

typedef struct hlms_lms_param
{
    uint32_t type;
    uint32_t n;
    uint32_t h;
    hlms_hash_kind_t hash;
} hlms_lms_param_t;

typedef struct hlms_ots_param
{
    uint32_t type;
    uint32_t n;
    uint32_t w;
    uint32_t p;
    uint32_t ls;
    hlms_hash_kind_t hash;
} hlms_ots_param_t;

typedef struct hlms_hash_context
{
    hlms_hash_kind_t kind;
    uint32_t n;
    union
    {
        hsha2_sha256_context_t sha256;
        hsha3_shake256_context_t shake256;
    } context;
} hlms_hash_context_t;

static const hlms_lms_param_t hlms_lms_params_table[]=
{
    {HLMS_LMS_TYPE_SHA256_M32_H5,32,5,HLMS_HASH_SHA256},
    {HLMS_LMS_TYPE_SHA256_M32_H10,32,10,HLMS_HASH_SHA256},
    {HLMS_LMS_TYPE_SHA256_M32_H15,32,15,HLMS_HASH_SHA256},
    {HLMS_LMS_TYPE_SHA256_M32_H20,32,20,HLMS_HASH_SHA256},
    {HLMS_LMS_TYPE_SHA256_M32_H25,32,25,HLMS_HASH_SHA256},
    {HLMS_LMS_TYPE_SHA256_M24_H5,24,5,HLMS_HASH_SHA256},
    {HLMS_LMS_TYPE_SHA256_M24_H10,24,10,HLMS_HASH_SHA256},
    {HLMS_LMS_TYPE_SHA256_M24_H15,24,15,HLMS_HASH_SHA256},
    {HLMS_LMS_TYPE_SHA256_M24_H20,24,20,HLMS_HASH_SHA256},
    {HLMS_LMS_TYPE_SHA256_M24_H25,24,25,HLMS_HASH_SHA256},
    {HLMS_LMS_TYPE_SHAKE_M32_H5,32,5,HLMS_HASH_SHAKE256},
    {HLMS_LMS_TYPE_SHAKE_M32_H10,32,10,HLMS_HASH_SHAKE256},
    {HLMS_LMS_TYPE_SHAKE_M32_H15,32,15,HLMS_HASH_SHAKE256},
    {HLMS_LMS_TYPE_SHAKE_M32_H20,32,20,HLMS_HASH_SHAKE256},
    {HLMS_LMS_TYPE_SHAKE_M32_H25,32,25,HLMS_HASH_SHAKE256},
    {HLMS_LMS_TYPE_SHAKE_M24_H5,24,5,HLMS_HASH_SHAKE256},
    {HLMS_LMS_TYPE_SHAKE_M24_H10,24,10,HLMS_HASH_SHAKE256},
    {HLMS_LMS_TYPE_SHAKE_M24_H15,24,15,HLMS_HASH_SHAKE256},
    {HLMS_LMS_TYPE_SHAKE_M24_H20,24,20,HLMS_HASH_SHAKE256},
    {HLMS_LMS_TYPE_SHAKE_M24_H25,24,25,HLMS_HASH_SHAKE256}
};

static const hlms_ots_param_t hlms_ots_params_table[]=
{
    {HLMS_LMOTS_TYPE_SHA256_N32_W1,32,1,265,7,HLMS_HASH_SHA256},
    {HLMS_LMOTS_TYPE_SHA256_N32_W2,32,2,133,6,HLMS_HASH_SHA256},
    {HLMS_LMOTS_TYPE_SHA256_N32_W4,32,4,67,4,HLMS_HASH_SHA256},
    {HLMS_LMOTS_TYPE_SHA256_N32_W8,32,8,34,0,HLMS_HASH_SHA256},
    {HLMS_LMOTS_TYPE_SHA256_N24_W1,24,1,200,8,HLMS_HASH_SHA256},
    {HLMS_LMOTS_TYPE_SHA256_N24_W2,24,2,101,6,HLMS_HASH_SHA256},
    {HLMS_LMOTS_TYPE_SHA256_N24_W4,24,4,51,4,HLMS_HASH_SHA256},
    {HLMS_LMOTS_TYPE_SHA256_N24_W8,24,8,26,0,HLMS_HASH_SHA256},
    {HLMS_LMOTS_TYPE_SHAKE_N32_W1,32,1,265,7,HLMS_HASH_SHAKE256},
    {HLMS_LMOTS_TYPE_SHAKE_N32_W2,32,2,133,6,HLMS_HASH_SHAKE256},
    {HLMS_LMOTS_TYPE_SHAKE_N32_W4,32,4,67,4,HLMS_HASH_SHAKE256},
    {HLMS_LMOTS_TYPE_SHAKE_N32_W8,32,8,34,0,HLMS_HASH_SHAKE256},
    {HLMS_LMOTS_TYPE_SHAKE_N24_W1,24,1,200,8,HLMS_HASH_SHAKE256},
    {HLMS_LMOTS_TYPE_SHAKE_N24_W2,24,2,101,6,HLMS_HASH_SHAKE256},
    {HLMS_LMOTS_TYPE_SHAKE_N24_W4,24,4,51,4,HLMS_HASH_SHAKE256},
    {HLMS_LMOTS_TYPE_SHAKE_N24_W8,24,8,26,0,HLMS_HASH_SHAKE256}
};

static const hlms_lms_param_t *hlms_lms_param_find(uint32_t type)
{
    for(size_t i=0;i<(sizeof(hlms_lms_params_table)/sizeof(hlms_lms_params_table[0]));i++)
    {
        if(hlms_lms_params_table[i].type==type)
        {
            return &hlms_lms_params_table[i];
        }
    }
    return NULL;
}

static const hlms_ots_param_t *hlms_ots_param_find(uint32_t type)
{
    for(size_t i=0;i<(sizeof(hlms_ots_params_table)/sizeof(hlms_ots_params_table[0]));i++)
    {
        if(hlms_ots_params_table[i].type==type)
        {
            return &hlms_ots_params_table[i];
        }
    }
    return NULL;
}

static bool hlms_params_decode(const hlms_params_t *params,const hlms_lms_param_t **lms,const hlms_ots_param_t **ots)
{
    const hlms_lms_param_t *lms_param=NULL;
    const hlms_ots_param_t *ots_param=NULL;

    if((params==NULL) || (lms==NULL) || (ots==NULL))
    {
        return false;
    }
    lms_param=hlms_lms_param_find(params->lms_type);
    ots_param=hlms_ots_param_find(params->ots_type);
    if((lms_param==NULL) || (ots_param==NULL))
    {
        return false;
    }
    if((lms_param->n!=ots_param->n) || (lms_param->hash!=ots_param->hash))
    {
        return false;
    }
    *lms=lms_param;
    *ots=ots_param;
    return true;
}

static void hlms_store_u32(uint8_t *output,uint32_t value)
{
    output[0]=(uint8_t)(value>>24);
    output[1]=(uint8_t)(value>>16);
    output[2]=(uint8_t)(value>>8);
    output[3]=(uint8_t)value;
}

static void hlms_store_u16(uint8_t *output,uint16_t value)
{
    output[0]=(uint8_t)(value>>8);
    output[1]=(uint8_t)value;
}

static uint32_t hlms_load_u32(const uint8_t *input)
{
    return ((uint32_t)input[0]<<24)|((uint32_t)input[1]<<16)|((uint32_t)input[2]<<8)|((uint32_t)input[3]);
}

static bool hlms_hash_start(hlms_hash_context_t *context,hlms_hash_kind_t kind,uint32_t n)
{
    if((context==NULL) || (n>HLMS_MAX_HASH_BYTES) || (n==0))
    {
        return false;
    }
    memset(context,0,sizeof(*context));
    context->kind=kind;
    context->n=n;
    if(kind==HLMS_HASH_SHA256)
    {
        return hsha2_sha256_starts(&context->context.sha256)==0;
    }
    if(kind==HLMS_HASH_SHAKE256)
    {
        return hsha3_shake256_starts(&context->context.shake256)==0;
    }
    return false;
}

static bool hlms_hash_update(hlms_hash_context_t *context,const uint8_t *input,size_t length)
{
    if(context==NULL)
    {
        return false;
    }
    if((input==NULL) && (length!=0))
    {
        return false;
    }
    if(length==0)
    {
        return true;
    }
    if(context->kind==HLMS_HASH_SHA256)
    {
        return hsha2_sha256_update(&context->context.sha256,input,length)==0;
    }
    if(context->kind==HLMS_HASH_SHAKE256)
    {
        return hsha3_shake256_update(&context->context.shake256,input,length)==0;
    }
    return false;
}

static bool hlms_hash_finish(hlms_hash_context_t *context,uint8_t *output)
{
    uint8_t digest[HLMS_MAX_HASH_BYTES];
    bool result=false;

    if((context==NULL) || (output==NULL))
    {
        return false;
    }
    memset(digest,0,sizeof(digest));
    if(context->kind==HLMS_HASH_SHA256)
    {
        result=hsha2_sha256_finish(&context->context.sha256,digest)==0;
    }
    else if(context->kind==HLMS_HASH_SHAKE256)
    {
        result=hsha3_shake256_finish(&context->context.shake256,digest,context->n)==0;
    }
    if(result)
    {
        memcpy(output,digest,context->n);
    }
    hsecure_zero(digest,sizeof(digest));
    hsecure_zero(context,sizeof(*context));
    return result;
}

static uint8_t hlms_coefficient(const uint8_t *string,uint32_t index,uint32_t w)
{
    uint32_t bit_mask=(1u<<w)-1u;
    uint32_t shift=8u-(w*(index%(8u/w))+w);
    uint32_t byte_index=(index*w)/8u;

    return (uint8_t)((string[byte_index]>>shift)&bit_mask);
}

static uint16_t hlms_ots_checksum(const hlms_ots_param_t *ots,const uint8_t *string)
{
    uint32_t sum=0;
    uint32_t count=(8u*ots->n)/ots->w;
    uint32_t end=(1u<<ots->w)-1u;

    for(uint32_t i=0;i<count;i++)
    {
        sum+=end-hlms_coefficient(string,i,ots->w);
    }
    return (uint16_t)(sum<<ots->ls);
}

static bool hlms_ots_chain(const hlms_lms_param_t *lms,const hlms_ots_param_t *ots,const uint8_t *identifier,uint32_t leaf,uint32_t chain,uint32_t start,uint32_t end,const uint8_t *input,uint8_t *output)
{
    uint8_t prefix[HLMS_SIZE_I+HLMS_SIZE_Q+2+1];
    uint8_t current[HLMS_MAX_HASH_BYTES];
    uint8_t next[HLMS_MAX_HASH_BYTES];
    bool result=true;

    if((lms==NULL) || (ots==NULL) || (identifier==NULL) || (input==NULL) || (output==NULL))
    {
        return false;
    }
    if(start>end)
    {
        return false;
    }
    memcpy(current,input,ots->n);
    memcpy(prefix,identifier,HLMS_SIZE_I);
    hlms_store_u32(prefix+HLMS_SIZE_I,leaf);
    hlms_store_u16(prefix+HLMS_SIZE_I+HLMS_SIZE_Q,(uint16_t)chain);
    for(uint32_t j=start;j<end;j++)
    {
        prefix[HLMS_SIZE_I+HLMS_SIZE_Q+2]=(uint8_t)j;
        hlms_hash_context_t context;
        result=hlms_hash_start(&context,lms->hash,lms->n) &&
               hlms_hash_update(&context,prefix,sizeof(prefix)) &&
               hlms_hash_update(&context,current,ots->n) &&
               hlms_hash_finish(&context,next);
        if(!result)
        {
            break;
        }
        memcpy(current,next,ots->n);
    }
    if(result)
    {
        memcpy(output,current,ots->n);
    }
    hsecure_zero(current,sizeof(current));
    hsecure_zero(next,sizeof(next));
    return result;
}

static bool hlms_ots_private_element(const hlms_lms_param_t *lms,const hlms_ots_param_t *ots,const uint8_t *identifier,uint32_t leaf,uint32_t index,const uint8_t *seed,uint8_t *output)
{
    uint8_t prefix[HLMS_SIZE_I+HLMS_SIZE_Q+2+1];
    hlms_hash_context_t context;

    if((lms==NULL) || (ots==NULL) || (identifier==NULL) || (seed==NULL) || (output==NULL))
    {
        return false;
    }
    memcpy(prefix,identifier,HLMS_SIZE_I);
    hlms_store_u32(prefix+HLMS_SIZE_I,leaf);
    hlms_store_u16(prefix+HLMS_SIZE_I+HLMS_SIZE_Q,(uint16_t)index);
    prefix[HLMS_SIZE_I+HLMS_SIZE_Q+2]=0xFF;
    return hlms_hash_start(&context,lms->hash,lms->n) &&
           hlms_hash_update(&context,prefix,sizeof(prefix)) &&
           hlms_hash_update(&context,seed,ots->n) &&
           hlms_hash_finish(&context,output);
}

static bool hlms_ots_public_key(const hlms_lms_param_t *lms,const hlms_ots_param_t *ots,const uint8_t *identifier,uint32_t leaf,const uint8_t *seed,uint8_t *public_key)
{
    uint8_t element[HLMS_MAX_HASH_BYTES];
    uint8_t value[HLMS_MAX_HASH_BYTES];
    uint8_t domain_buffer[2];
    uint8_t number_buffer[HLMS_SIZE_Q];
    hlms_hash_context_t context;
    bool result=false;

    if((lms==NULL) || (ots==NULL) || (identifier==NULL) || (seed==NULL) || (public_key==NULL))
    {
        return false;
    }
    hlms_store_u32(number_buffer,leaf);
    hlms_store_u16(domain_buffer,HLMS_D_PBLC);
    result=hlms_hash_start(&context,lms->hash,lms->n) &&
           hlms_hash_update(&context,identifier,HLMS_SIZE_I) &&
           hlms_hash_update(&context,number_buffer,sizeof(number_buffer)) &&
           hlms_hash_update(&context,domain_buffer,sizeof(domain_buffer));
    for(uint32_t i=0;(i<ots->p) && result;i++)
    {
        result=hlms_ots_private_element(lms,ots,identifier,leaf,i,seed,element) &&
               hlms_ots_chain(lms,ots,identifier,leaf,i,0,(1u<<ots->w)-1u,element,value) &&
               hlms_hash_update(&context,value,ots->n);
    }
    if(result)
    {
        result=hlms_hash_finish(&context,public_key);
    }
    hsecure_zero(element,sizeof(element));
    hsecure_zero(value,sizeof(value));
    return result;
}

static bool hlms_ots_sign(const hlms_lms_param_t *lms,const hlms_ots_param_t *ots,const uint8_t *identifier,uint32_t leaf,const uint8_t *seed,const uint8_t *message,size_t message_length,const uint8_t *randomizer,uint8_t *signature)
{
    uint8_t prefix[HLMS_SIZE_I+HLMS_SIZE_Q+2];
    uint8_t digest[HLMS_MAX_HASH_BYTES+HLMS_SIZE_CHECKSUM];
    uint8_t element[HLMS_MAX_HASH_BYTES];
    uint8_t value[HLMS_MAX_HASH_BYTES];
    hlms_hash_context_t context;
    bool result=false;

    if((lms==NULL) || (ots==NULL) || (identifier==NULL) || (seed==NULL) || (randomizer==NULL) || (signature==NULL))
    {
        return false;
    }
    if((message==NULL) && (message_length!=0))
    {
        return false;
    }
    hlms_store_u32(signature,ots->type);
    memcpy(signature+HLMS_SIZE_OTS_TYPE,randomizer,ots->n);
    memcpy(prefix,identifier,HLMS_SIZE_I);
    hlms_store_u32(prefix+HLMS_SIZE_I,leaf);
    hlms_store_u16(prefix+HLMS_SIZE_I+HLMS_SIZE_Q,HLMS_D_MESG);
    result=hlms_hash_start(&context,lms->hash,lms->n) &&
           hlms_hash_update(&context,prefix,sizeof(prefix)) &&
           hlms_hash_update(&context,randomizer,ots->n) &&
           hlms_hash_update(&context,message,message_length) &&
           hlms_hash_finish(&context,digest);
    if(!result)
    {
        return false;
    }
    hlms_store_u16(digest+ots->n,hlms_ots_checksum(ots,digest));
    for(uint32_t i=0;(i<ots->p) && result;i++)
    {
        uint8_t coefficient=hlms_coefficient(digest,i,ots->w);
        result=hlms_ots_private_element(lms,ots,identifier,leaf,i,seed,element) &&
               hlms_ots_chain(lms,ots,identifier,leaf,i,0,coefficient,element,value);
        if(result)
        {
            memcpy(signature+HLMS_SIZE_OTS_TYPE+ots->n+i*ots->n,value,ots->n);
        }
    }
    hsecure_zero(digest,sizeof(digest));
    hsecure_zero(element,sizeof(element));
    hsecure_zero(value,sizeof(value));
    return result;
}

static bool hlms_ots_compute_public_key(const hlms_lms_param_t *lms,const hlms_ots_param_t *ots,const uint8_t *identifier,uint32_t leaf,const uint8_t *ots_signature,size_t ots_signature_length,const uint8_t *message,size_t message_length,uint8_t *public_key)
{
    uint8_t prefix[HLMS_SIZE_I+HLMS_SIZE_Q+2];
    uint8_t digest[HLMS_MAX_HASH_BYTES+HLMS_SIZE_CHECKSUM];
    uint8_t value[HLMS_MAX_HASH_BYTES];
    uint8_t domain_buffer[2];
    uint8_t number_buffer[HLMS_SIZE_Q];
    const uint8_t *randomizer=NULL;
    const uint8_t *signature_values=NULL;
    hlms_hash_context_t context;
    bool result=false;

    if((lms==NULL) || (ots==NULL) || (identifier==NULL) || (ots_signature==NULL) || (public_key==NULL))
    {
        return false;
    }
    if(ots_signature_length!=(size_t)(HLMS_SIZE_OTS_TYPE+ots->n*(1+ots->p)))
    {
        return false;
    }
    if((message==NULL) && (message_length!=0))
    {
        return false;
    }
    if(hlms_load_u32(ots_signature)!=ots->type)
    {
        return false;
    }
    randomizer=ots_signature+HLMS_SIZE_OTS_TYPE;
    signature_values=randomizer+ots->n;
    memcpy(prefix,identifier,HLMS_SIZE_I);
    hlms_store_u32(prefix+HLMS_SIZE_I,leaf);
    hlms_store_u16(prefix+HLMS_SIZE_I+HLMS_SIZE_Q,HLMS_D_MESG);
    result=hlms_hash_start(&context,lms->hash,lms->n) &&
           hlms_hash_update(&context,prefix,sizeof(prefix)) &&
           hlms_hash_update(&context,randomizer,ots->n) &&
           hlms_hash_update(&context,message,message_length) &&
           hlms_hash_finish(&context,digest);
    if(!result)
    {
        return false;
    }
    hlms_store_u16(digest+ots->n,hlms_ots_checksum(ots,digest));
    hlms_store_u32(number_buffer,leaf);
    hlms_store_u16(domain_buffer,HLMS_D_PBLC);
    result=hlms_hash_start(&context,lms->hash,lms->n) &&
           hlms_hash_update(&context,identifier,HLMS_SIZE_I) &&
           hlms_hash_update(&context,number_buffer,sizeof(number_buffer)) &&
           hlms_hash_update(&context,domain_buffer,sizeof(domain_buffer));
    for(uint32_t i=0;(i<ots->p) && result;i++)
    {
        uint8_t coefficient=hlms_coefficient(digest,i,ots->w);
        const uint8_t *element=signature_values+i*ots->n;
        result=hlms_ots_chain(lms,ots,identifier,leaf,i,coefficient,(1u<<ots->w)-1u,element,value) &&
               hlms_hash_update(&context,value,ots->n);
    }
    if(result)
    {
        result=hlms_hash_finish(&context,public_key);
    }
    hsecure_zero(digest,sizeof(digest));
    hsecure_zero(value,sizeof(value));
    return result;
}

static bool hlms_tree_leaf_hash(const hlms_lms_param_t *lms,const uint8_t *identifier,uint32_t node,const uint8_t *ots_public_key,uint8_t *output)
{
    hlms_hash_context_t context;

    if((lms==NULL) || (identifier==NULL) || (ots_public_key==NULL) || (output==NULL))
    {
        return false;
    }
    uint8_t number_buffer[HLMS_SIZE_Q];
    uint8_t domain_buffer[2];

    hlms_store_u32(number_buffer,node);
    hlms_store_u16(domain_buffer,HLMS_D_LEAF);
    return hlms_hash_start(&context,lms->hash,lms->n) &&
           hlms_hash_update(&context,identifier,HLMS_SIZE_I) &&
           hlms_hash_update(&context,number_buffer,sizeof(number_buffer)) &&
           hlms_hash_update(&context,domain_buffer,sizeof(domain_buffer)) &&
           hlms_hash_update(&context,ots_public_key,lms->n) &&
           hlms_hash_finish(&context,output);
}

static bool hlms_tree_internal_hash(const hlms_lms_param_t *lms,const uint8_t *identifier,uint32_t node,const uint8_t *left,const uint8_t *right,uint8_t *output)
{
    hlms_hash_context_t context;

    if((lms==NULL) || (identifier==NULL) || (left==NULL) || (right==NULL) || (output==NULL))
    {
        return false;
    }
    uint8_t number_buffer[HLMS_SIZE_Q];
    uint8_t domain_buffer[2];

    hlms_store_u32(number_buffer,node);
    hlms_store_u16(domain_buffer,HLMS_D_INTR);
    return hlms_hash_start(&context,lms->hash,lms->n) &&
           hlms_hash_update(&context,identifier,HLMS_SIZE_I) &&
           hlms_hash_update(&context,number_buffer,sizeof(number_buffer)) &&
           hlms_hash_update(&context,domain_buffer,sizeof(domain_buffer)) &&
           hlms_hash_update(&context,left,lms->n) &&
           hlms_hash_update(&context,right,lms->n) &&
           hlms_hash_finish(&context,output);
}

static bool hlms_tree_build(const hlms_lms_param_t *lms,const hlms_ots_param_t *ots,const uint8_t *identifier,const uint8_t *seed,uint32_t target_leaf,uint8_t *root,uint8_t *path)
{
    uint8_t stack[HLMS_MAX_TREE_HEIGHT+1][HLMS_MAX_HASH_BYTES];
    uint8_t ots_public_key[HLMS_MAX_HASH_BYTES];
    uint8_t node_value[HLMS_MAX_HASH_BYTES];
    uint8_t parent_value[HLMS_MAX_HASH_BYTES];
    uint32_t leaves=1u<<lms->h;
    uint32_t target_node=leaves+target_leaf;
    bool result=true;

    if((lms==NULL) || (ots==NULL) || (identifier==NULL) || (seed==NULL) || (root==NULL))
    {
        return false;
    }
    if((path!=NULL) && (target_leaf>=leaves))
    {
        return false;
    }
    memset(stack,0,sizeof(stack));
    for(uint32_t i=0;(i<leaves) && result;i++)
    {
        uint32_t node=leaves+i;
        uint32_t level=0;
        result=hlms_ots_public_key(lms,ots,identifier,i,seed,ots_public_key) &&
               hlms_tree_leaf_hash(lms,identifier,node,ots_public_key,node_value);
        if(!result)
        {
            break;
        }
        while((i>>level)&1u)
        {
            node>>=1;
            if((path!=NULL) && (node==(target_node>>(level+1))))
            {
                if(((target_leaf>>level)&1u)!=0)
                {
                    memcpy(path+level*lms->n,stack[level],lms->n);
                }
                else
                {
                    memcpy(path+level*lms->n,node_value,lms->n);
                }
            }
            result=hlms_tree_internal_hash(lms,identifier,node,stack[level],node_value,parent_value);
            if(!result)
            {
                break;
            }
            memcpy(node_value,parent_value,lms->n);
            level++;
        }
        if(!result)
        {
            break;
        }
        memcpy(stack[level],node_value,lms->n);
    }
    if(result)
    {
        memcpy(root,stack[lms->h],lms->n);
    }
    hsecure_zero(stack,sizeof(stack));
    hsecure_zero(ots_public_key,sizeof(ots_public_key));
    hsecure_zero(node_value,sizeof(node_value));
    hsecure_zero(parent_value,sizeof(parent_value));
    return result;
}

static bool hlms_public_key_decode(const uint8_t *public_key,size_t public_key_length,const hlms_lms_param_t **lms,const hlms_ots_param_t **ots,const uint8_t **identifier,const uint8_t **root)
{
    const hlms_lms_param_t *lms_param=NULL;
    const hlms_ots_param_t *ots_param=NULL;

    if((public_key==NULL) || (lms==NULL) || (ots==NULL) || (identifier==NULL) || (root==NULL))
    {
        return false;
    }
    if(public_key_length<(size_t)(HLMS_SIZE_LMS_TYPE+HLMS_SIZE_OTS_TYPE+HLMS_SIZE_I))
    {
        return false;
    }
    lms_param=hlms_lms_param_find(hlms_load_u32(public_key));
    ots_param=hlms_ots_param_find(hlms_load_u32(public_key+HLMS_SIZE_LMS_TYPE));
    if((lms_param==NULL) || (ots_param==NULL))
    {
        return false;
    }
    if((lms_param->n!=ots_param->n) || (lms_param->hash!=ots_param->hash))
    {
        return false;
    }
    if(public_key_length!=(size_t)(2*4+HLMS_SIZE_I+lms_param->n))
    {
        return false;
    }
    *lms=lms_param;
    *ots=ots_param;
    *identifier=public_key+2*4;
    *root=public_key+2*4+HLMS_SIZE_I;
    return true;
}

static bool hlms_lms_signature_length(const uint8_t *signature,size_t signature_length,const hlms_lms_param_t *lms,const hlms_ots_param_t *ots,size_t *consumed)
{
    size_t length=0;

    if((signature==NULL) || (lms==NULL) || (ots==NULL) || (consumed==NULL))
    {
        return false;
    }
    if(signature_length<(size_t)(HLMS_SIZE_Q+HLMS_SIZE_OTS_TYPE))
    {
        return false;
    }
    if(hlms_load_u32(signature+HLMS_SIZE_Q)!=ots->type)
    {
        return false;
    }
    length=(size_t)(HLMS_SIZE_Q+HLMS_SIZE_OTS_TYPE+ots->n*(1+ots->p)+HLMS_SIZE_LMS_TYPE+lms->h*lms->n);
    if(signature_length<length)
    {
        return false;
    }
    if(hlms_load_u32(signature+HLMS_SIZE_Q+HLMS_SIZE_OTS_TYPE+ots->n*(1+ots->p))!=lms->type)
    {
        return false;
    }
    if(hlms_load_u32(signature)>=((uint32_t)1<<lms->h))
    {
        return false;
    }
    *consumed=length;
    return true;
}

static bool hlms_lms_verify(const uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,const uint8_t *identifier,const hlms_lms_param_t *lms,const hlms_ots_param_t *ots,const uint8_t *root)
{
    uint8_t ots_public_key[HLMS_MAX_HASH_BYTES];
    uint8_t node_value[HLMS_MAX_HASH_BYTES];
    uint8_t candidate[HLMS_MAX_HASH_BYTES];
    uint32_t leaf=0;
    uint32_t node=0;
    size_t ots_signature_length=(size_t)(HLMS_SIZE_OTS_TYPE+ots->n*(1+ots->p));
    const uint8_t *path=NULL;
    bool result=false;

    if((signature==NULL) || (identifier==NULL) || (lms==NULL) || (ots==NULL) || (root==NULL))
    {
        return false;
    }
    if(signature_length!=(size_t)(HLMS_SIZE_Q+ots_signature_length+HLMS_SIZE_LMS_TYPE+lms->h*lms->n))
    {
        return false;
    }
    leaf=hlms_load_u32(signature);
    if((leaf>=((uint32_t)1<<lms->h)) || (hlms_load_u32(signature+HLMS_SIZE_Q)!=ots->type))
    {
        return false;
    }
    if(hlms_load_u32(signature+HLMS_SIZE_Q+ots_signature_length)!=lms->type)
    {
        return false;
    }
    path=signature+HLMS_SIZE_Q+ots_signature_length+HLMS_SIZE_LMS_TYPE;
    result=hlms_ots_compute_public_key(lms,ots,identifier,leaf,signature+HLMS_SIZE_Q,ots_signature_length,message,message_length,ots_public_key);
    node=((uint32_t)1<<lms->h)+leaf;
    if(result)
    {
        result=hlms_tree_leaf_hash(lms,identifier,node,ots_public_key,node_value);
    }
    for(uint32_t level=0;(level<lms->h) && result;level++)
    {
        bool odd=(node&1u)!=0;
        node>>=1;
        if(odd)
        {
            result=hlms_tree_internal_hash(lms,identifier,node,path+level*lms->n,node_value,candidate);
        }
        else
        {
            result=hlms_tree_internal_hash(lms,identifier,node,node_value,path+level*lms->n,candidate);
        }
        memcpy(node_value,candidate,lms->n);
    }
    if(result)
    {
        result=hconstant_time_memcmp(node_value,root,lms->n)==0;
    }
    hsecure_zero(ots_public_key,sizeof(ots_public_key));
    hsecure_zero(node_value,sizeof(node_value));
    hsecure_zero(candidate,sizeof(candidate));
    return result;
}

static bool hlms_public_key_generate(const hlms_lms_param_t *lms,const hlms_ots_param_t *ots,const uint8_t *seed,const uint8_t *identifier,uint8_t *public_key)
{
    uint8_t root[HLMS_MAX_HASH_BYTES];
    bool result=false;

    if((lms==NULL) || (ots==NULL) || (seed==NULL) || (identifier==NULL) || (public_key==NULL))
    {
        return false;
    }
    result=hlms_tree_build(lms,ots,identifier,seed,0,root,NULL);
    if(result)
    {
        hlms_store_u32(public_key,lms->type);
        hlms_store_u32(public_key+HLMS_SIZE_LMS_TYPE,ots->type);
        memcpy(public_key+2*4,identifier,HLMS_SIZE_I);
        memcpy(public_key+2*4+HLMS_SIZE_I,root,lms->n);
    }
    hsecure_zero(root,sizeof(root));
    return result;
}

static bool hlms_keypair_derive(const hlms_lms_param_t *lms,const hlms_ots_param_t *ots,uint8_t *public_key,uint8_t *private_key,const uint8_t *seed,const uint8_t *identifier)
{
    if((lms==NULL) || (ots==NULL) || (public_key==NULL) || (private_key==NULL) || (seed==NULL) || (identifier==NULL))
    {
        return false;
    }
    if(!hlms_public_key_generate(lms,ots,seed,identifier,public_key))
    {
        return false;
    }
    memcpy(private_key,seed,lms->n);
    memcpy(private_key+lms->n,identifier,HLMS_SIZE_I);
    hlms_store_u32(private_key+lms->n+HLMS_SIZE_I,0);
    return true;
}

static bool hlms_sign_internal(const hlms_lms_param_t *lms,const hlms_ots_param_t *ots,uint8_t *signature,const uint8_t *message,size_t message_length,const uint8_t *seed,const uint8_t *identifier,uint32_t leaf,const uint8_t *randomizer)
{
    uint8_t path[HLMS_MAX_TREE_HEIGHT*HLMS_MAX_HASH_BYTES];
    uint8_t root[HLMS_MAX_HASH_BYTES];
    size_t ots_signature_length=(size_t)(HLMS_SIZE_OTS_TYPE+ots->n*(1+ots->p));
    bool result=false;

    if((lms==NULL) || (ots==NULL) || (signature==NULL) || (seed==NULL) || (identifier==NULL) || (randomizer==NULL))
    {
        return false;
    }
    if(leaf>=((uint32_t)1<<lms->h))
    {
        return false;
    }
    if((message==NULL) && (message_length!=0))
    {
        return false;
    }
    hlms_store_u32(signature,leaf);
    result=hlms_ots_sign(lms,ots,identifier,leaf,seed,message,message_length,randomizer,signature+HLMS_SIZE_Q);
    if(result)
    {
        result=hlms_tree_build(lms,ots,identifier,seed,leaf,root,path);
    }
    if(result)
    {
        hlms_store_u32(signature+HLMS_SIZE_Q+ots_signature_length,lms->type);
        memcpy(signature+HLMS_SIZE_Q+ots_signature_length+HLMS_SIZE_LMS_TYPE,path,lms->h*lms->n);
    }
    hsecure_zero(path,sizeof(path));
    hsecure_zero(root,sizeof(root));
    return result;
}

static bool hlms_random_bytes(uint8_t *buffer,size_t length)
{
    if(hgetrandom(buffer,length,0)!=(hgetrandom_ssize_t)length)
    {
        hsecure_zero(buffer,length);
        return false;
    }
    return true;
}

bool hlms_params_init(hlms_params_t *params,uint32_t lms_type,uint32_t ots_type)
{
    const hlms_lms_param_t *lms=NULL;
    const hlms_ots_param_t *ots=NULL;

    if(params==NULL)
    {
        return false;
    }
    params->lms_type=lms_type;
    params->ots_type=ots_type;
    return hlms_params_decode(params,&lms,&ots);
}

size_t hlms_public_key_size(const hlms_params_t *params)
{
    const hlms_lms_param_t *lms=NULL;
    const hlms_ots_param_t *ots=NULL;

    if(!hlms_params_decode(params,&lms,&ots))
    {
        return 0;
    }
    return 2*4+HLMS_SIZE_I+lms->n;
}

size_t hlms_private_key_size(const hlms_params_t *params)
{
    const hlms_lms_param_t *lms=NULL;
    const hlms_ots_param_t *ots=NULL;

    if(!hlms_params_decode(params,&lms,&ots))
    {
        return 0;
    }
    return (size_t)lms->n+HLMS_SIZE_I+HLMS_SIZE_Q;
}

size_t hlms_signature_size(const hlms_params_t *params)
{
    const hlms_lms_param_t *lms=NULL;
    const hlms_ots_param_t *ots=NULL;

    if(!hlms_params_decode(params,&lms,&ots))
    {
        return 0;
    }
    return (size_t)(HLMS_SIZE_Q+HLMS_SIZE_OTS_TYPE+ots->n*(1+ots->p)+HLMS_SIZE_LMS_TYPE+lms->h*lms->n);
}

bool hlms_keypair(const hlms_params_t *params,uint8_t *public_key,size_t public_key_length,uint8_t *private_key,size_t private_key_length)
{
    const hlms_lms_param_t *lms=NULL;
    const hlms_ots_param_t *ots=NULL;
    uint8_t seed[HLMS_MAX_HASH_BYTES];
    uint8_t identifier[HLMS_SIZE_I];
    bool result=false;

    if(!hlms_params_decode(params,&lms,&ots))
    {
        return false;
    }
    size_t public_size=hlms_public_key_size(params);
    size_t private_size=hlms_private_key_size(params);
    if((public_key==NULL) || (private_key==NULL)
            || (public_key_length!=public_size) || (private_key_length!=private_size))
    {
        if((public_key!=NULL) && (public_key_length==public_size) && (public_size!=0))
        {
            hsecure_zero(public_key,public_size);
        }
        if((private_key!=NULL) && (private_key_length==private_size) && (private_size!=0))
        {
            hsecure_zero(private_key,private_size);
        }
        return false;
    }
    if(!hlms_random_bytes(seed,lms->n) || !hlms_random_bytes(identifier,sizeof(identifier)))
    {
        hsecure_zero(seed,sizeof(seed));
        hsecure_zero(identifier,sizeof(identifier));
        hsecure_zero(public_key,public_size);
        hsecure_zero(private_key,private_size);
        return false;
    }
    result=hlms_keypair_derive(lms,ots,public_key,private_key,seed,identifier);
    hsecure_zero(seed,sizeof(seed));
    hsecure_zero(identifier,sizeof(identifier));
    if(!result)
    {
        hsecure_zero(public_key,public_size);
        hsecure_zero(private_key,private_size);
    }
    return result;
}

bool hlms_keypair_derand(const hlms_params_t *params,uint8_t *public_key,size_t public_key_length,uint8_t *private_key,size_t private_key_length,const uint8_t *seed,const uint8_t *identifier)
{
    const hlms_lms_param_t *lms=NULL;
    const hlms_ots_param_t *ots=NULL;

    if(!hlms_params_decode(params,&lms,&ots))
    {
        return false;
    }
    size_t public_size=hlms_public_key_size(params);
    size_t private_size=hlms_private_key_size(params);
    if((public_key==NULL) || (private_key==NULL) || (seed==NULL) || (identifier==NULL)
            || (public_key_length!=public_size) || (private_key_length!=private_size))
    {
        if((public_key!=NULL) && (public_key_length==public_size) && (public_size!=0))
        {
            hsecure_zero(public_key,public_size);
        }
        if((private_key!=NULL) && (private_key_length==private_size) && (private_size!=0))
        {
            hsecure_zero(private_key,private_size);
        }
        return false;
    }
    bool result=hlms_keypair_derive(lms,ots,public_key,private_key,seed,identifier);
    if(!result)
    {
        hsecure_zero(public_key,public_size);
        hsecure_zero(private_key,private_size);
    }
    return result;
}

bool hlms_sign_derand(const hlms_params_t *params,uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,uint8_t *private_key,size_t private_key_length,const uint8_t *randomizer)
{
    const hlms_lms_param_t *lms=NULL;
    const hlms_ots_param_t *ots=NULL;
    const uint8_t *seed=NULL;
    const uint8_t *identifier=NULL;
    uint32_t leaf=0;
    bool result=false;

    if(!hlms_params_decode(params,&lms,&ots))
    {
        return false;
    }
    size_t signature_bytes=hlms_signature_size(params);
    size_t private_bytes=hlms_private_key_size(params);
    if((signature==NULL) || (private_key==NULL) || (randomizer==NULL)
            || (signature_length!=signature_bytes) || (private_key_length!=private_bytes))
    {
        if((signature!=NULL) && (signature_length==signature_bytes) && (signature_bytes!=0))
        {
            hsecure_zero(signature,signature_bytes);
        }
        return false;
    }
    seed=private_key;
    identifier=private_key+lms->n;
    leaf=hlms_load_u32(private_key+lms->n+HLMS_SIZE_I);
    if(leaf>=((uint32_t)1<<lms->h))
    {
        hsecure_zero(signature,signature_bytes);
        return false;
    }
    result=hlms_sign_internal(lms,ots,signature,message,message_length,seed,identifier,leaf,randomizer);
    if(result)
    {
        hlms_store_u32(private_key+lms->n+HLMS_SIZE_I,leaf+1);
    }
    else
    {
        hsecure_zero(signature,signature_bytes);
    }
    return result;
}

bool hlms_sign(const hlms_params_t *params,uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,uint8_t *private_key,size_t private_key_length)
{
    const hlms_lms_param_t *lms=NULL;
    const hlms_ots_param_t *ots=NULL;
    uint8_t randomizer[HLMS_MAX_HASH_BYTES];
    bool result=false;

    if(!hlms_params_decode(params,&lms,&ots))
    {
        return false;
    }
    size_t signature_bytes=hlms_signature_size(params);
    if(!hlms_random_bytes(randomizer,lms->n))
    {
        hsecure_zero(randomizer,sizeof(randomizer));
        if((signature!=NULL) && (signature_length==signature_bytes) && (signature_bytes!=0))
        {
            hsecure_zero(signature,signature_bytes);
        }
        return false;
    }
    result=hlms_sign_derand(params,signature,signature_length,message,message_length,private_key,private_key_length,randomizer);
    hsecure_zero(randomizer,sizeof(randomizer));
    return result;
}

static size_t hlms_signature_size_from_params(const hlms_lms_param_t *lms,const hlms_ots_param_t *ots)
{
    if((lms==NULL) || (ots==NULL))
    {
        return 0;
    }
    return (size_t)(HLMS_SIZE_Q+HLMS_SIZE_OTS_TYPE+ots->n*(1+ots->p)+HLMS_SIZE_LMS_TYPE+lms->h*lms->n);
}

bool hlms_verify(const uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,const uint8_t *public_key,size_t public_key_length)
{
    const hlms_lms_param_t *lms=NULL;
    const hlms_ots_param_t *ots=NULL;
    const uint8_t *identifier=NULL;
    const uint8_t *root=NULL;

    if((message==NULL) && (message_length!=0))
    {
        return false;
    }
    if(!hlms_public_key_decode(public_key,public_key_length,&lms,&ots,&identifier,&root))
    {
        return false;
    }
    if((signature==NULL) || (signature_length!=hlms_signature_size_from_params(lms,ots)))
    {
        return false;
    }
    return hlms_lms_verify(signature,signature_length,message,message_length,identifier,lms,ots,root);
}

bool hhss_params_init(hhss_params_t *params,size_t levels,const hlms_params_t *level_params)
{
    if((params==NULL) || (level_params==NULL) || (levels==0) || (levels>HLMS_MAX_LEVELS))
    {
        return false;
    }
    memset(params,0,sizeof(*params));
    params->levels=levels;
    for(size_t i=0;i<levels;i++)
    {
        const hlms_lms_param_t *lms=NULL;
        const hlms_ots_param_t *ots=NULL;
        params->level[i]=level_params[i];
        if(!hlms_params_decode(&params->level[i],&lms,&ots))
        {
            memset(params,0,sizeof(*params));
            return false;
        }
    }
    return true;
}

size_t hhss_public_key_size(const hhss_params_t *params)
{
    size_t size=0;

    if((params==NULL) || (params->levels==0) || (params->levels>HLMS_MAX_LEVELS))
    {
        return 0;
    }
    for(size_t i=0;i<params->levels;i++)
    {
        const hlms_lms_param_t *lms=NULL;
        const hlms_ots_param_t *ots=NULL;
        if(!hlms_params_decode(&params->level[i],&lms,&ots))
        {
            return 0;
        }
        if(i==0)
        {
            size=2*4+HLMS_SIZE_I+lms->n;
        }
    }
    return HLMS_SIZE_Q+size;
}

size_t hhss_private_key_size(const hhss_params_t *params)
{
    size_t size=HLMS_SIZE_Q;

    if((params==NULL) || (params->levels==0) || (params->levels>HLMS_MAX_LEVELS))
    {
        return 0;
    }
    for(size_t i=0;i<params->levels;i++)
    {
        const hlms_lms_param_t *lms=NULL;
        const hlms_ots_param_t *ots=NULL;
        if(!hlms_params_decode(&params->level[i],&lms,&ots))
        {
            return 0;
        }
        size+=2*4+lms->n+HLMS_SIZE_I+HLMS_SIZE_Q;
        if(i>0)
        {
            size+=2*4+HLMS_SIZE_I+lms->n;
        }
        if(i+1<params->levels)
        {
            size+=hlms_signature_size(&params->level[i]);
        }
    }
    return size;
}

size_t hhss_signature_size(const hhss_params_t *params)
{
    size_t size=HLMS_SIZE_Q;

    if((params==NULL) || (params->levels==0) || (params->levels>HLMS_MAX_LEVELS))
    {
        return 0;
    }
    for(size_t i=0;i<params->levels;i++)
    {
        const hlms_lms_param_t *lms=NULL;
        const hlms_ots_param_t *ots=NULL;
        if(!hlms_params_decode(&params->level[i],&lms,&ots))
        {
            return 0;
        }
        if(i+1<params->levels)
        {
            size+=hlms_signature_size(&params->level[i]);
            const hlms_lms_param_t *next_lms=NULL;
            const hlms_ots_param_t *next_ots=NULL;
            if(!hlms_params_decode(&params->level[i+1],&next_lms,&next_ots))
            {
                return 0;
            }
            size+=2*4+HLMS_SIZE_I+next_lms->n;
        }
        else
        {
            size+=hlms_signature_size(&params->level[i]);
        }
    }
    return size;
}

typedef struct hhss_private_layout
{
    size_t levels;
    size_t level_offset[HLMS_MAX_LEVELS];
    size_t public_offset[HLMS_MAX_LEVELS];
    size_t signature_offset[HLMS_MAX_LEVELS];
    const hlms_lms_param_t *lms[HLMS_MAX_LEVELS];
    const hlms_ots_param_t *ots[HLMS_MAX_LEVELS];
} hhss_private_layout_t;

static bool hhss_private_layout_from_private(const uint8_t *private_key,size_t private_key_length,hhss_private_layout_t *layout)
{
    size_t offset=HLMS_SIZE_Q;
    size_t levels=0;

    if((private_key==NULL) || (layout==NULL))
    {
        return false;
    }
    if(private_key_length<HLMS_SIZE_Q)
    {
        return false;
    }
    memset(layout,0,sizeof(*layout));
    levels=hlms_load_u32(private_key);
    if((levels==0) || (levels>HLMS_MAX_LEVELS))
    {
        return false;
    }
    layout->levels=levels;
    for(size_t i=0;i<levels;i++)
    {
        const hlms_lms_param_t *lms=NULL;
        const hlms_ots_param_t *ots=NULL;

        if((offset+2*4)>private_key_length)
        {
            return false;
        }
        lms=hlms_lms_param_find(hlms_load_u32(private_key+offset));
        ots=hlms_ots_param_find(hlms_load_u32(private_key+offset+HLMS_SIZE_LMS_TYPE));
        if((lms==NULL) || (ots==NULL) || (lms->n!=ots->n) || (lms->hash!=ots->hash))
        {
            return false;
        }
        layout->level_offset[i]=offset;
        layout->lms[i]=lms;
        layout->ots[i]=ots;
        offset+=2*4+lms->n+HLMS_SIZE_I+HLMS_SIZE_Q;
        if(offset>private_key_length)
        {
            return false;
        }
    }
    for(size_t i=1;i<levels;i++)
    {
        layout->public_offset[i]=offset;
        offset+=2*4+HLMS_SIZE_I+layout->lms[i]->n;
        if(offset>private_key_length)
        {
            return false;
        }
    }
    for(size_t i=0;i+1<levels;i++)
    {
        layout->signature_offset[i]=offset;
        offset+=hlms_signature_size_from_params(layout->lms[i],layout->ots[i]);
        if(offset>private_key_length)
        {
            return false;
        }
    }
    return offset==private_key_length;
}

static size_t hhss_signature_size_from_layout(const hhss_private_layout_t *layout)
{
    size_t size=HLMS_SIZE_Q;

    if(layout==NULL)
    {
        return 0;
    }
    for(size_t i=0;i<layout->levels;i++)
    {
        if(i+1<layout->levels)
        {
            size+=hlms_signature_size_from_params(layout->lms[i],layout->ots[i]);
            size+=2*4+HLMS_SIZE_I+layout->lms[i+1]->n;
        }
        else
        {
            size+=hlms_signature_size_from_params(layout->lms[i],layout->ots[i]);
        }
    }
    return size;
}

static bool hhss_public_key_decode(const uint8_t *public_key,size_t public_key_length,size_t *levels,const hlms_lms_param_t **lms,const hlms_ots_param_t **ots,const uint8_t **identifier,const uint8_t **root)
{
    uint32_t level_count=0;

    if((public_key==NULL) || (levels==NULL) || (lms==NULL) || (ots==NULL) || (identifier==NULL) || (root==NULL))
    {
        return false;
    }
    if(public_key_length<HLMS_SIZE_Q+2*4+HLMS_SIZE_I)
    {
        return false;
    }
    level_count=hlms_load_u32(public_key);
    if((level_count==0) || (level_count>HLMS_MAX_LEVELS))
    {
        return false;
    }
    if(!hlms_public_key_decode(public_key+HLMS_SIZE_Q,public_key_length-HLMS_SIZE_Q,lms,ots,identifier,root))
    {
        return false;
    }
    *levels=level_count;
    return true;
}

bool hhss_keypair(const hhss_params_t *params,uint8_t *public_key,size_t public_key_length,uint8_t *private_key,size_t private_key_length)
{
    hhss_private_layout_t layout;
    size_t offset=HLMS_SIZE_Q;
    bool result=false;

    if(params==NULL)
    {
        return false;
    }
    if((params->levels==0) || (params->levels>HLMS_MAX_LEVELS))
    {
        return false;
    }
    size_t public_size=hhss_public_key_size(params);
    size_t private_size=hhss_private_key_size(params);
    if((public_key==NULL) || (private_key==NULL)
            || (public_key_length!=public_size) || (private_key_length!=private_size))
    {
        if((public_key!=NULL) && (public_key_length==public_size) && (public_size!=0))
        {
            hsecure_zero(public_key,public_size);
        }
        if((private_key!=NULL) && (private_key_length==private_size) && (private_size!=0))
        {
            hsecure_zero(private_key,private_size);
        }
        return false;
    }
    memset(private_key,0,private_key_length);
    hlms_store_u32(private_key,params->levels);
    for(size_t i=0;i<params->levels;i++)
    {
        const hlms_lms_param_t *lms=NULL;
        const hlms_ots_param_t *ots=NULL;

        if(!hlms_params_decode(&params->level[i],&lms,&ots))
        {
            goto cleanup;
        }
        hlms_store_u32(private_key+offset,lms->type);
        hlms_store_u32(private_key+offset+HLMS_SIZE_LMS_TYPE,ots->type);
        offset+=2*4;
        if(!hlms_random_bytes(private_key+offset,lms->n))
        {
            goto cleanup;
        }
        offset+=lms->n;
        if(!hlms_random_bytes(private_key+offset,HLMS_SIZE_I))
        {
            goto cleanup;
        }
        offset+=HLMS_SIZE_I;
        hlms_store_u32(private_key+offset,0);
        offset+=HLMS_SIZE_Q;
    }
    if(!hhss_private_layout_from_private(private_key,private_key_length,&layout))
    {
        goto cleanup;
    }
    hlms_store_u32(public_key,params->levels);
    if(!hlms_public_key_generate(layout.lms[0],layout.ots[0],private_key+layout.level_offset[0]+2*4,private_key+layout.level_offset[0]+2*4+layout.lms[0]->n,public_key+HLMS_SIZE_Q))
    {
        goto cleanup;
    }
    for(size_t i=1;i<layout.levels;i++)
    {
        const uint8_t *seed=private_key+layout.level_offset[i]+2*4;
        const uint8_t *identifier=seed+layout.lms[i]->n;
        if(!hlms_public_key_generate(layout.lms[i],layout.ots[i],seed,identifier,private_key+layout.public_offset[i]))
        {
            goto cleanup;
        }
    }
    for(size_t i=0;i+1<layout.levels;i++)
    {
        uint8_t randomizer[HLMS_MAX_HASH_BYTES];
        const uint8_t *seed=private_key+layout.level_offset[i]+2*4;
        const uint8_t *identifier=seed+layout.lms[i]->n;
        uint8_t *leaf_state=private_key+layout.level_offset[i]+2*4+layout.lms[i]->n+HLMS_SIZE_I;
        uint32_t leaf=hlms_load_u32(leaf_state);
        size_t next_public_key_length=2*4+HLMS_SIZE_I+layout.lms[i+1]->n;
        bool sign_result=false;

        if(!hlms_random_bytes(randomizer,layout.lms[i]->n))
        {
            hsecure_zero(randomizer,sizeof(randomizer));
            goto cleanup;
        }
        sign_result=hlms_sign_internal(layout.lms[i],layout.ots[i],private_key+layout.signature_offset[i],private_key+layout.public_offset[i+1],next_public_key_length,seed,identifier,leaf,randomizer);
        hsecure_zero(randomizer,sizeof(randomizer));
        if(!sign_result)
        {
            goto cleanup;
        }
        hlms_store_u32(leaf_state,leaf+1);
    }
    result=true;
cleanup:
    if(!result)
    {
        hsecure_zero(public_key,public_size);
        hsecure_zero(private_key,private_size);
    }
    return result;
}

bool hhss_sign(uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,uint8_t *private_key,size_t private_key_length)
{
    hhss_private_layout_t layout;
    size_t offset=HLMS_SIZE_Q;
    size_t bottom=0;
    uint8_t randomizer[HLMS_MAX_HASH_BYTES];
    const uint8_t *seed=NULL;
    const uint8_t *identifier=NULL;
    uint32_t leaf=0;
    bool result=false;

    if((signature==NULL) || (private_key==NULL))
    {
        return false;
    }
    if(!hhss_private_layout_from_private(private_key,private_key_length,&layout))
    {
        return false;
    }
    size_t signature_bytes=hhss_signature_size_from_layout(&layout);
    if((signature_bytes==0) || (signature_length!=signature_bytes))
    {
        return false;
    }
    if((message==NULL) && (message_length!=0))
    {
        hsecure_zero(signature,signature_bytes);
        return false;
    }
    bottom=layout.levels-1;
    seed=private_key+layout.level_offset[bottom]+2*4;
    identifier=seed+layout.lms[bottom]->n;
    leaf=hlms_load_u32(identifier+HLMS_SIZE_I);
    if(leaf>=((uint32_t)1<<layout.lms[bottom]->h))
    {
        hsecure_zero(signature,signature_bytes);
        return false;
    }
    if(!hlms_random_bytes(randomizer,layout.lms[bottom]->n))
    {
        hsecure_zero(randomizer,sizeof(randomizer));
        hsecure_zero(signature,signature_bytes);
        return false;
    }
    hlms_store_u32(signature,layout.levels-1);
    for(size_t i=0;i+1<layout.levels;i++)
    {
        size_t current_signature_length=hlms_signature_size_from_params(layout.lms[i],layout.ots[i]);
        size_t next_public_key_length=2*4+HLMS_SIZE_I+layout.lms[i+1]->n;
        memcpy(signature+offset,private_key+layout.signature_offset[i],current_signature_length);
        offset+=current_signature_length;
        memcpy(signature+offset,private_key+layout.public_offset[i+1],next_public_key_length);
        offset+=next_public_key_length;
    }
    result=hlms_sign_internal(layout.lms[bottom],layout.ots[bottom],signature+offset,message,message_length,seed,identifier,leaf,randomizer);
    hsecure_zero(randomizer,sizeof(randomizer));
    if(result)
    {
        hlms_store_u32((uint8_t *)identifier+HLMS_SIZE_I,leaf+1);
    }
    else
    {
        hsecure_zero(signature,signature_bytes);
    }
    return result;
}

bool hhss_verify(const uint8_t *signature,size_t signature_length,const uint8_t *message,size_t message_length,const uint8_t *public_key,size_t public_key_length)
{
    size_t levels=0;
    size_t offset=HLMS_SIZE_Q;
    const hlms_lms_param_t *lms=NULL;
    const hlms_ots_param_t *ots=NULL;
    const uint8_t *identifier=NULL;
    const uint8_t *root=NULL;
    uint32_t signed_public_keys=0;

    if((signature==NULL) || (public_key==NULL))
    {
        return false;
    }
    if((message==NULL) && (message_length!=0))
    {
        return false;
    }
    if(signature_length<HLMS_SIZE_Q)
    {
        return false;
    }
    if(!hhss_public_key_decode(public_key,public_key_length,&levels,&lms,&ots,&identifier,&root))
    {
        return false;
    }
    signed_public_keys=hlms_load_u32(signature);
    if((signed_public_keys+1)!=levels)
    {
        return false;
    }
    for(uint32_t i=0;i<signed_public_keys;i++)
    {
        size_t signature_part_length=0;
        size_t next_public_key_length=0;
        const hlms_lms_param_t *next_lms=NULL;
        const hlms_ots_param_t *next_ots=NULL;
        const uint8_t *next_identifier=NULL;
        const uint8_t *next_root=NULL;

        if(!hlms_lms_signature_length(signature+offset,signature_length-offset,lms,ots,&signature_part_length))
        {
            return false;
        }
        if((signature_length-offset-signature_part_length)<(size_t)(2*4+HLMS_SIZE_I))
        {
            return false;
        }
        next_lms=hlms_lms_param_find(hlms_load_u32(signature+offset+signature_part_length));
        next_ots=hlms_ots_param_find(hlms_load_u32(signature+offset+signature_part_length+HLMS_SIZE_LMS_TYPE));
        if((next_lms==NULL) || (next_ots==NULL) || (next_lms->n!=next_ots->n) || (next_lms->hash!=next_ots->hash))
        {
            return false;
        }
        next_public_key_length=2*4+HLMS_SIZE_I+next_lms->n;
        if((signature_length-offset-signature_part_length)<next_public_key_length)
        {
            return false;
        }
        if(!hlms_public_key_decode(signature+offset+signature_part_length,next_public_key_length,&next_lms,&next_ots,&next_identifier,&next_root))
        {
            return false;
        }
        if(!hlms_lms_verify(signature+offset,signature_part_length,signature+offset+signature_part_length,next_public_key_length,identifier,lms,ots,root))
        {
            return false;
        }
        offset+=signature_part_length+next_public_key_length;
        lms=next_lms;
        ots=next_ots;
        identifier=next_identifier;
        root=next_root;
    }
    {
        size_t signature_part_length=0;

        if(!hlms_lms_signature_length(signature+offset,signature_length-offset,lms,ots,&signature_part_length))
        {
            return false;
        }
        if((offset+signature_part_length)!=signature_length)
        {
            return false;
        }
        return hlms_lms_verify(signature+offset,signature_part_length,message,message_length,identifier,lms,ots,root);
    }
}
