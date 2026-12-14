/*
 * hbox 单元测试
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cstddef>
#include "hbox.h"
#ifdef HBOX_UNITTEST_WITH_RC
#include "hrc.h"
static const uint8_t *hbox_unittest_resource_get(const char *name)
{
    return RCGetHandle(name);
}
static size_t hbox_unittest_resource_size(const char *name)
{
    return RCGetSize(name);
}
#else
static const uint8_t *hbox_unittest_resource_get(const char *name)
{
    (void)name;
    return NULL;
}
static size_t hbox_unittest_resource_size(const char *name)
{
    (void)name;
    return 0;
}
#endif

typedef struct
{
    uint8_t der[8192];
    size_t length;
    char label[HASN1_FILE_PEM_LABEL_MAX_LENGTH+1];
} hrsa_dynamic_test_pem_block_t;

static bool hrsa_dynamic_test_pem_callback(void *usr,hasn1_file_pem_event_t event,const char *label,const uint8_t *data,size_t length)
{
    hrsa_dynamic_test_pem_block_t *current=(hrsa_dynamic_test_pem_block_t *)usr;
    if(event==HASN1_FILE_PEM_EVENT_BEGIN)
    {
        current->length=0;
        current->label[0]='\0';
        if(label!=NULL)
        {
            strncpy(current->label,label,HASN1_FILE_PEM_LABEL_MAX_LENGTH);
        }
    }
    else if((event==HASN1_FILE_PEM_EVENT_DATA) && (current->length+length<=sizeof(current->der)))
    {
        memcpy(&current->der[current->length],data,length);
        current->length+=length;
    }
    return true;
}

static bool hrsa_dynamic_test_decode_pem(const uint8_t *pem,size_t pem_length,hrsa_dynamic_test_pem_block_t *block,hasn1_file_pem_object_t *object)
{
    if((pem==NULL) || (pem_length==0) || (block==NULL) || (object==NULL))
    {
        return false;
    }
    hasn1_file_pem_decode_context_t decoder;
    memset(block,0,sizeof(*block));
    hasn1_file_pem_decode_init(&decoder,HASN1_FILE_PEM_MODE_PEM,hrsa_dynamic_test_pem_callback,block);
    if(!hasn1_file_pem_decode_update(&decoder,pem,pem_length) || !hasn1_file_pem_decode_finish(&decoder))
    {
        return false;
    }
    return hasn1_file_pem_parse_object(block->der,block->length,block->label,object,NULL,NULL);
}

static bool hrsa_dynamic_test_private_der(const hasn1_file_pem_object_t *object,hasn1_file_pem_slice_t *der)
{
    if((object==NULL) || (der==NULL))
    {
        return false;
    }
    if((object->type!=HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY && object->type!=HASN1_FILE_PEM_OBJECT_TYPE_RSA_PRIVATE_KEY)
            || (object->data.pkey.algorithm_type!=HASN1_FILE_PEM_PKEY_ALGORITHM_RSA))
    {
        return false;
    }
    if(object->type==HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY)
    {
        return hasn1_file_pem_slice_value(&object->data.rsa_private_key.private_key,der);
    }
    der->data=object->der.data;
    der->length=object->der.length;
    return true;
}

struct hrsa_dynamic_test_buffer_t
{
    std::vector<uint8_t> buffer;
    uint8_t *ptr;
    size_t size;
    hrsa_dynamic_test_buffer_t():ptr(NULL),size(0)
    {
    }
    bool init(size_t needed,size_t align)
    {
        if((needed==0) || (align==0))
        {
            return false;
        }
        buffer.assign(needed+align+1,0xA5);
        uintptr_t base=(uintptr_t)buffer.data();
        size_t mis=base%align;
        size_t pad=(mis==0)?0:(align-mis);
        ptr=&buffer[pad];
        size=needed;
        return true;
    }
};

static bool hrsa_dynamic_test_canary_ok(const hrsa_dynamic_test_buffer_t *storage)
{
    if((storage==NULL) || (storage->ptr==NULL))
    {
        return false;
    }
    const uint8_t *end=storage->ptr+storage->size;
    const uint8_t *buffer_end=storage->buffer.data()+storage->buffer.size();
    for(const uint8_t *p=end; p<buffer_end; p++)
    {
        if(*p!=0xA5)
        {
            return false;
        }
    }
    return true;
}

static bool hrsa_dynamic_test_load_fixed_crt_2048(const hasn1_file_pem_rsa_private_key_t *key,hrsa2048_private_key_crt_t *crt)
{
    hasn1_file_pem_slice_t value;
#define HRSA_DYNAMIC_TEST_LOAD_FIELD_2048(dst,field) do { if(!hasn1_file_pem_slice_value(&key->field,&value)) return false; huint2048_load_be(&crt->dst,value.data,value.length); } while(0)
    HRSA_DYNAMIC_TEST_LOAD_FIELD_2048(n,modulus);
    HRSA_DYNAMIC_TEST_LOAD_FIELD_2048(e,public_exponent);
    HRSA_DYNAMIC_TEST_LOAD_FIELD_2048(d,private_exponent);
    HRSA_DYNAMIC_TEST_LOAD_FIELD_2048(p,prime1);
    HRSA_DYNAMIC_TEST_LOAD_FIELD_2048(q,prime2);
    HRSA_DYNAMIC_TEST_LOAD_FIELD_2048(dp,exponent1);
    HRSA_DYNAMIC_TEST_LOAD_FIELD_2048(dq,exponent2);
    HRSA_DYNAMIC_TEST_LOAD_FIELD_2048(qinv,coefficient);
#undef HRSA_DYNAMIC_TEST_LOAD_FIELD_2048
    return true;
}

static bool hrsa_dynamic_test_load_fixed_crt_1024(const hasn1_file_pem_rsa_private_key_t *key,hrsa1024_private_key_crt_t *crt)
{
    hasn1_file_pem_slice_t value;
#define HRSA_DYNAMIC_TEST_LOAD_FIELD_1024(dst,field) do { if(!hasn1_file_pem_slice_value(&key->field,&value)) return false; huint1024_load_be(&crt->dst,value.data,value.length); } while(0)
    HRSA_DYNAMIC_TEST_LOAD_FIELD_1024(n,modulus);
    HRSA_DYNAMIC_TEST_LOAD_FIELD_1024(e,public_exponent);
    HRSA_DYNAMIC_TEST_LOAD_FIELD_1024(d,private_exponent);
    HRSA_DYNAMIC_TEST_LOAD_FIELD_1024(p,prime1);
    HRSA_DYNAMIC_TEST_LOAD_FIELD_1024(q,prime2);
    HRSA_DYNAMIC_TEST_LOAD_FIELD_1024(dp,exponent1);
    HRSA_DYNAMIC_TEST_LOAD_FIELD_1024(dq,exponent2);
    HRSA_DYNAMIC_TEST_LOAD_FIELD_1024(qinv,coefficient);
#undef HRSA_DYNAMIC_TEST_LOAD_FIELD_1024
    return true;
}

static bool hrsa_dynamic_test_sizes(void)
{
    bool ok=true;
    ok=ok && (hrsa_key_bytes(0)==0);
    ok=ok && (hrsa_key_bytes(1)==1);
    ok=ok && (hrsa_key_bytes(7)==1);
    ok=ok && (hrsa_key_bytes(8)==1);
    ok=ok && (hrsa_key_bytes(9)==2);
    ok=ok && (hrsa_key_bytes(1024)==128);
    ok=ok && (hrsa_key_bytes(2048)==256);
    ok=ok && (hrsa_key_bytes(4096)==512);
    ok=ok && (hrsa_key_bytes(6144)==768);
    ok=ok && (hrsa_key_bytes(8192)==1024);
    ok=ok && (hrsa_key_bytes(SIZE_MAX)==0);
    ok=ok && (hrsa_key_bytes(SIZE_MAX-6)==0);
    ok=ok && (hrsa_key_bytes(SIZE_MAX-7)==(SIZE_MAX/8));

    static const size_t bits_list[]= {1024,2048,4096,6144,8192};
    size_t previous_public=0;
    size_t previous_private=0;
    size_t previous_crt=0;
    size_t previous_context=0;
    for(size_t i=0; i<sizeof(bits_list)/sizeof(bits_list[0]); i++)
    {
        size_t bits=bits_list[i];
        size_t public_size=hrsa_public_key_size(bits);
        size_t private_size=hrsa_private_key_size(bits);
        size_t crt_size=hrsa_private_key_crt_size(bits);
        size_t context_size=hrsa_context_size(bits);
        ok=ok && (public_size>previous_public) && (private_size>previous_private)
             && (crt_size>previous_crt) && (context_size>previous_context);
        previous_public=public_size;
        previous_private=private_size;
        previous_crt=crt_size;
        previous_context=context_size;
        ok=ok && (public_size>0)
             && (private_size>0) && (crt_size>0) && (context_size>0);
        if((public_size==0) || (private_size==0) || (crt_size==0) || (context_size==0))
        {
            continue;
        }
        size_t align=alignof(std::max_align_t);
        hrsa_dynamic_test_buffer_t public_storage;
        hrsa_dynamic_test_buffer_t private_storage;
        hrsa_dynamic_test_buffer_t crt_storage;
        hrsa_dynamic_test_buffer_t context_storage;
        ok=ok && public_storage.init(public_size,align)
             && private_storage.init(private_size,align)
             && crt_storage.init(crt_size,align)
             && context_storage.init(context_size,align);
        if(public_storage.ptr==NULL || private_storage.ptr==NULL || crt_storage.ptr==NULL || context_storage.ptr==NULL)
        {
            ok=false;
            continue;
        }
        hrsa_public_key_t *public_key=hrsa_public_key_init(public_storage.ptr,public_size,bits);
        hrsa_private_key_t *private_key=hrsa_private_key_init(private_storage.ptr,private_size,bits);
        hrsa_private_key_crt_t *crt_key=hrsa_private_key_crt_init(crt_storage.ptr,crt_size,bits);
        hrsa_context_t *context=hrsa_context_init(context_storage.ptr,context_size,bits);
        ok=ok && (public_key!=NULL) && (private_key!=NULL) && (crt_key!=NULL) && (context!=NULL);
        ok=ok && hrsa_dynamic_test_canary_ok(&public_storage)
             && hrsa_dynamic_test_canary_ok(&private_storage)
             && hrsa_dynamic_test_canary_ok(&crt_storage)
             && hrsa_dynamic_test_canary_ok(&context_storage);

        hrsa_dynamic_test_buffer_t small_buffer;
        ok=ok && small_buffer.init(public_size,align);
        if(small_buffer.ptr!=NULL)
        {
            std::fill(small_buffer.buffer.begin(),small_buffer.buffer.end(),0xA5);
            ok=ok && (hrsa_public_key_init(small_buffer.ptr,public_size-1,bits)==NULL);
            bool unchanged=true;
            for(size_t k=0; k<small_buffer.buffer.size(); k++)
            {
                unchanged=unchanged && (small_buffer.buffer[k]==0xA5);
            }
            ok=ok && unchanged;
            if(align>1)
            {
                ok=ok && (hrsa_public_key_init(small_buffer.ptr+1,public_size,bits)==NULL);
                unchanged=true;
                for(size_t k=0; k<small_buffer.buffer.size(); k++)
                {
                    unchanged=unchanged && (small_buffer.buffer[k]==0xA5);
                }
                ok=ok && unchanged;
            }
        }
        hrsa_dynamic_test_buffer_t small_private;
        ok=ok && small_private.init(private_size,align);
        if(small_private.ptr!=NULL)
        {
            ok=ok && (hrsa_private_key_init(small_private.ptr,private_size-1,bits)==NULL);
            if(align>1)
            {
                ok=ok && (hrsa_private_key_init(small_private.ptr+1,private_size,bits)==NULL);
            }
        }
        hrsa_dynamic_test_buffer_t small_crt;
        ok=ok && small_crt.init(crt_size,align);
        if(small_crt.ptr!=NULL)
        {
            ok=ok && (hrsa_private_key_crt_init(small_crt.ptr,crt_size-1,bits)==NULL);
            if(align>1)
            {
                ok=ok && (hrsa_private_key_crt_init(small_crt.ptr+1,crt_size,bits)==NULL);
            }
        }
        hrsa_dynamic_test_buffer_t small_context;
        ok=ok && small_context.init(context_size,align);
        if(small_context.ptr!=NULL)
        {
            ok=ok && (hrsa_context_init(small_context.ptr,context_size-1,bits)==NULL);
            if(align>1)
            {
                ok=ok && (hrsa_context_init(small_context.ptr+1,context_size,bits)==NULL);
            }
        }
    }

    static const size_t invalid_bits[]= {0,SIZE_MAX,SIZE_MAX-16};
    for(size_t i=0; i<sizeof(invalid_bits)/sizeof(invalid_bits[0]); i++)
    {
        size_t bits=invalid_bits[i];
        ok=ok && (hrsa_public_key_size(bits)==0)
             && (hrsa_private_key_size(bits)==0)
             && (hrsa_private_key_crt_size(bits)==0)
             && (hrsa_context_size(bits)==0);
    }
    uint8_t small[64];
    memset(small,0,sizeof(small));
    ok=ok && (hrsa_public_key_size(0)==0);
    ok=ok && (hrsa_public_key_init(NULL,0,1024)==NULL);
    ok=ok && (hrsa_private_key_init(NULL,0,1024)==NULL);
    ok=ok && (hrsa_private_key_crt_init(NULL,0,1024)==NULL);
    ok=ok && (hrsa_context_init(NULL,0,1024)==NULL);
    ok=ok && (hrsa_public_key_init(small,sizeof(small),0)==NULL);
    ok=ok && (hrsa_private_key_init(small,sizeof(small),SIZE_MAX)==NULL);
    ok=ok && (hrsa_private_key_crt_init(small,sizeof(small),SIZE_MAX-16)==NULL);
    ok=ok && (hrsa_context_init(small,sizeof(small),0)==NULL);
    printf("hcrypto rsa dynamic sizes test: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hrsa_dynamic_test_is_ok(void)
{
    bool ok=true;
    size_t bits=1024;
    size_t key_bytes=hrsa_key_bytes(bits);
    size_t align=alignof(std::max_align_t);

    ok=ok && !hrsa_public_key_is_ok(NULL)
         && !hrsa_private_key_is_ok(NULL)
         && !hrsa_private_key_crt_is_ok(NULL);

    hrsa_dynamic_test_buffer_t public_storage;
    hrsa_dynamic_test_buffer_t private_storage;
    hrsa_dynamic_test_buffer_t crt_storage;
    ok=ok && public_storage.init(hrsa_public_key_size(bits),align)
         && private_storage.init(hrsa_private_key_size(bits),align)
         && crt_storage.init(hrsa_private_key_crt_size(bits),align);
    hrsa_public_key_t *public_key=hrsa_public_key_init(public_storage.ptr,public_storage.size,bits);
    hrsa_private_key_t *private_key=hrsa_private_key_init(private_storage.ptr,private_storage.size,bits);
    hrsa_private_key_crt_t *crt_key=hrsa_private_key_crt_init(crt_storage.ptr,crt_storage.size,bits);
    ok=ok && (public_key!=NULL) && (private_key!=NULL) && (crt_key!=NULL);
    ok=ok && !hrsa_public_key_is_ok(public_key)
         && !hrsa_private_key_is_ok(private_key)
         && !hrsa_private_key_crt_is_ok(crt_key);

    uint8_t n_bytes[128];
    uint8_t e_bytes[128];
    uint8_t d_bytes[128];
    memset(n_bytes,0,sizeof(n_bytes));
    memset(e_bytes,0,sizeof(e_bytes));
    memset(d_bytes,0,sizeof(d_bytes));
    n_bytes[key_bytes-2]=0x12;
    n_bytes[key_bytes-1]=0x34;
    e_bytes[key_bytes-1]=0x11;
    d_bytes[key_bytes-2]=0x56;
    d_bytes[key_bytes-1]=0x78;

    hrsa_public_key_load_n(public_key,n_bytes,key_bytes);
    ok=ok && !hrsa_public_key_is_ok(public_key);
    hrsa_public_key_load_e(public_key,e_bytes,key_bytes);
    ok=ok && hrsa_public_key_is_ok(public_key);
    public_key=hrsa_public_key_init(public_storage.ptr,public_storage.size,bits);
    ok=ok && (public_key!=NULL);
    hrsa_public_key_load_n(public_key,n_bytes,key_bytes);
    hrsa_public_key_load_e(public_key,n_bytes,key_bytes);
    ok=ok && hrsa_public_key_is_ok(public_key);

    hrsa_private_key_load_n(private_key,n_bytes,key_bytes);
    ok=ok && !hrsa_private_key_is_ok(private_key);
    hrsa_private_key_load_d(private_key,d_bytes,key_bytes);
    ok=ok && hrsa_private_key_is_ok(private_key);

    uint8_t p_bytes[128];
    uint8_t q_bytes[128];
    uint8_t n15_bytes[1]= {15};
    uint8_t p3_bytes[1]= {3};
    uint8_t q5_bytes[1]= {5};
    uint8_t one_bytes[1]= {1};
    uint8_t seven_bytes[1]= {7};
    uint8_t two_bytes[1]= {2};
    (void)p_bytes;
    (void)q_bytes;
    hrsa_private_key_crt_load_n(crt_key,n15_bytes,sizeof(n15_bytes));
    hrsa_private_key_crt_load_e(crt_key,seven_bytes,sizeof(seven_bytes));
    hrsa_private_key_crt_load_d(crt_key,one_bytes,sizeof(one_bytes));
    hrsa_private_key_crt_load_p(crt_key,p3_bytes,sizeof(p3_bytes));
    hrsa_private_key_crt_load_q(crt_key,q5_bytes,sizeof(q5_bytes));
    hrsa_private_key_crt_load_dp(crt_key,one_bytes,sizeof(one_bytes));
    hrsa_private_key_crt_load_dq(crt_key,one_bytes,sizeof(one_bytes));
    hrsa_private_key_crt_load_qinv(crt_key,two_bytes,sizeof(two_bytes));
    ok=ok && hrsa_private_key_crt_is_ok(crt_key);

    uint8_t p4_bytes[1]= {4};
    hrsa_private_key_crt_load_p(crt_key,p4_bytes,sizeof(p4_bytes));
    ok=ok && !hrsa_private_key_crt_is_ok(crt_key);
    hrsa_private_key_crt_load_p(crt_key,p3_bytes,sizeof(p3_bytes));
    ok=ok && hrsa_private_key_crt_is_ok(crt_key);
    hrsa_private_key_crt_load_q(crt_key,NULL,1);
    hrsa_private_key_crt_load_q(crt_key,q5_bytes,0);
    ok=ok && hrsa_private_key_crt_is_ok(crt_key);
    uint8_t zero_bytes[4]= {0,0,0,0};
    hrsa_private_key_crt_load_q(crt_key,zero_bytes,sizeof(zero_bytes));
    ok=ok && !hrsa_private_key_crt_is_ok(crt_key);

    std::vector<uint8_t> invalid_public(hrsa_public_key_size(bits),0);
    std::vector<uint8_t> invalid_private(hrsa_private_key_size(bits),0);
    std::vector<uint8_t> invalid_crt(hrsa_private_key_crt_size(bits),0);
    ok=ok && !hrsa_public_key_is_ok((const hrsa_public_key_t *)(const void *)invalid_public.data())
         && !hrsa_private_key_is_ok((const hrsa_private_key_t *)(const void *)invalid_private.data())
         && !hrsa_private_key_crt_is_ok((const hrsa_private_key_crt_t *)(const void *)invalid_crt.data());
    hrsa_public_key_load_n(NULL,n_bytes,key_bytes);
    hrsa_public_key_store_n(NULL,key_bytes,public_key);
    hrsa_private_key_load_d(NULL,d_bytes,key_bytes);
    hrsa_private_key_crt_load_p(NULL,p3_bytes,1);
    printf("hcrypto rsa dynamic is_ok test: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hrsa_dynamic_test_fixed_2048(const uint8_t *pem,size_t pem_length)
{
    bool ok=true;
    hrsa_dynamic_test_pem_block_t block;
    hasn1_file_pem_object_t object;
    if(!hrsa_dynamic_test_decode_pem(pem,pem_length,&block,&object))
    {
        return false;
    }
    hasn1_file_pem_slice_t priv_der;
    if(!hrsa_dynamic_test_private_der(&object,&priv_der))
    {
        return false;
    }
    size_t bits=2048;
    size_t key_bytes=hrsa_key_bytes(bits);
    hrsa2048_public_key_t fixed_public;
    hrsa2048_private_key_t fixed_private;
    hrsa2048_private_key_crt_t fixed_crt;
    memset(&fixed_public,0,sizeof(fixed_public));
    memset(&fixed_private,0,sizeof(fixed_private));
    memset(&fixed_crt,0,sizeof(fixed_crt));
    hrsa2048_public_key_load_from_asn1_private_key(&fixed_public,priv_der.data,priv_der.length);
    hrsa2048_private_key_load_from_asn1_private_key(&fixed_private,priv_der.data,priv_der.length);
    ok=ok && hrsa_dynamic_test_load_fixed_crt_2048(&object.data.rsa_private_key,&fixed_crt);
    ok=ok && hrsa2048_public_key_is_ok(&fixed_public)
         && hrsa2048_private_key_is_ok(&fixed_private)
         && hrsa2048_private_key_crt_is_ok(&fixed_crt);

    size_t align=alignof(std::max_align_t);
    hrsa_dynamic_test_buffer_t pub_storage;
    hrsa_dynamic_test_buffer_t priv_storage;
    hrsa_dynamic_test_buffer_t crt_storage;
    hrsa_dynamic_test_buffer_t ctx_storage;
    ok=ok && pub_storage.init(hrsa_public_key_size(bits),align)
         && priv_storage.init(hrsa_private_key_size(bits),align)
         && crt_storage.init(hrsa_private_key_crt_size(bits),align)
         && ctx_storage.init(hrsa_context_size(bits),align);
    hrsa_public_key_t *dyn_public=hrsa_public_key_init(pub_storage.ptr,pub_storage.size,bits);
    hrsa_private_key_t *dyn_private=hrsa_private_key_init(priv_storage.ptr,priv_storage.size,bits);
    hrsa_private_key_crt_t *dyn_crt=hrsa_private_key_crt_init(crt_storage.ptr,crt_storage.size,bits);
    hrsa_context_t *ctx=hrsa_context_init(ctx_storage.ptr,ctx_storage.size,bits);
    ok=ok && (dyn_public!=NULL) && (dyn_private!=NULL) && (dyn_crt!=NULL) && (ctx!=NULL);
    if((dyn_public==NULL) || (dyn_private==NULL) || (dyn_crt==NULL) || (ctx==NULL))
    {
        return false;
    }

    ok=ok && hrsa_public_key_load_from_asn1_private_key(dyn_public,priv_der.data,priv_der.length)
         && hrsa_private_key_load_from_asn1_private_key(dyn_private,priv_der.data,priv_der.length);
    ok=ok && hrsa_public_key_is_ok(dyn_public)
         && hrsa_private_key_is_ok(dyn_private);

    uint8_t fixed_bytes[512];
    uint8_t dynamic_bytes[512];
    memset(fixed_bytes,0,sizeof(fixed_bytes));
    memset(dynamic_bytes,0,sizeof(dynamic_bytes));

    /* 公钥与私钥：ASN.1加载结果和固定实现一致，再验证独立load/store一致 */
    memset(dynamic_bytes,0,sizeof(dynamic_bytes));
    huint2048_store_be(&fixed_public.n,fixed_bytes,sizeof(fixed_public.n));
    hrsa_public_key_store_n(dynamic_bytes,key_bytes,dyn_public);
    ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0);
    huint2048_store_be(&fixed_public.e,fixed_bytes,sizeof(fixed_public.e));
    hrsa_public_key_store_e(dynamic_bytes,key_bytes,dyn_public);
    ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0);

    hrsa_dynamic_test_buffer_t pub2_storage;
    hrsa_dynamic_test_buffer_t priv2_storage;
    ok=ok && pub2_storage.init(hrsa_public_key_size(bits),align)
         && priv2_storage.init(hrsa_private_key_size(bits),align);
    hrsa_public_key_t *dyn_public2=hrsa_public_key_init(pub2_storage.ptr,pub2_storage.size,bits);
    hrsa_private_key_t *dyn_private2=hrsa_private_key_init(priv2_storage.ptr,priv2_storage.size,bits);
    ok=ok && (dyn_public2!=NULL) && (dyn_private2!=NULL);
    if((dyn_public2==NULL) || (dyn_private2==NULL))
    {
        return false;
    }
    huint2048_store_be(&fixed_public.n,fixed_bytes,sizeof(fixed_public.n));
    hrsa_public_key_load_n(dyn_public2,fixed_bytes,key_bytes);
    hrsa_public_key_store_n(dynamic_bytes,key_bytes,dyn_public2);
    ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0);
    huint2048_store_be(&fixed_public.e,fixed_bytes,sizeof(fixed_public.e));
    hrsa_public_key_load_e(dyn_public2,fixed_bytes,key_bytes);
    hrsa_public_key_store_e(dynamic_bytes,key_bytes,dyn_public2);
    ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0);
    huint2048_store_be(&fixed_private.n,fixed_bytes,sizeof(fixed_private.n));
    hrsa_private_key_load_n(dyn_private2,fixed_bytes,key_bytes);
    hrsa_private_key_store_n(dynamic_bytes,key_bytes,dyn_private2);
    ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0);
    huint2048_store_be(&fixed_private.d,fixed_bytes,sizeof(fixed_private.d));
    hrsa_private_key_load_d(dyn_private2,fixed_bytes,key_bytes);
    hrsa_private_key_store_d(dynamic_bytes,key_bytes,dyn_private2);
    ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0);
    ok=ok && hrsa_public_key_is_ok(dyn_public2) && hrsa_private_key_is_ok(dyn_private2);

    /* CRT字段逐字节一致 */
#define HRSA_DYNAMIC_TEST_CRT_FIELD_2048(field) do { \
        huint2048_store_be(&fixed_crt.field,fixed_bytes,key_bytes); \
        hrsa_private_key_crt_load_##field(dyn_crt,fixed_bytes,key_bytes); \
        hrsa_private_key_crt_store_##field(dynamic_bytes,key_bytes,dyn_crt); \
        ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0); \
    } while(0)
    HRSA_DYNAMIC_TEST_CRT_FIELD_2048(n);
    HRSA_DYNAMIC_TEST_CRT_FIELD_2048(e);
    HRSA_DYNAMIC_TEST_CRT_FIELD_2048(d);
    HRSA_DYNAMIC_TEST_CRT_FIELD_2048(p);
    HRSA_DYNAMIC_TEST_CRT_FIELD_2048(q);
    HRSA_DYNAMIC_TEST_CRT_FIELD_2048(dp);
    HRSA_DYNAMIC_TEST_CRT_FIELD_2048(dq);
    HRSA_DYNAMIC_TEST_CRT_FIELD_2048(qinv);
#undef HRSA_DYNAMIC_TEST_CRT_FIELD_2048
    ok=ok && hrsa_private_key_crt_is_ok(dyn_crt);

    /* is_ok负样本：篡改p使p*q!=n、清除字段、NULL */
    uint8_t p_bytes[512];
    huint2048_store_be(&fixed_crt.p,p_bytes,sizeof(fixed_crt.p));
    uint8_t p_tampered[512];
    memcpy(p_tampered,p_bytes,key_bytes);
    p_tampered[key_bytes-1]^=0x01;
    hrsa_private_key_crt_load_p(dyn_crt,p_tampered,key_bytes);
    ok=ok && !hrsa_private_key_crt_is_ok(dyn_crt);
    hrsa_private_key_crt_load_p(dyn_crt,p_bytes,key_bytes);
    ok=ok && hrsa_private_key_crt_is_ok(dyn_crt);
    uint8_t zero_bytes[512];
    memset(zero_bytes,0,sizeof(zero_bytes));
    hrsa_private_key_crt_load_q(dyn_crt,zero_bytes,key_bytes);
    ok=ok && !hrsa_private_key_crt_is_ok(dyn_crt);
    uint8_t q_bytes[512];
    huint2048_store_be(&fixed_crt.q,q_bytes,sizeof(fixed_crt.q));
    hrsa_private_key_crt_load_q(dyn_crt,q_bytes,key_bytes);
    ok=ok && hrsa_private_key_crt_is_ok(dyn_crt);

    /* 普通私钥/公钥运算与固定实现逐字节一致 */
    std::vector<uint8_t> data_block(key_bytes,0);
    for(size_t i=1; i<key_bytes; i++)
    {
        data_block[i]=(uint8_t)(i*37+11);
    }
    std::vector<uint8_t> dyn_cipher(key_bytes,0);
    std::vector<uint8_t> fixed_cipher(key_bytes,0);
    std::vector<uint8_t> dyn_recovered(key_bytes,0);
    std::vector<uint8_t> fixed_recovered(key_bytes,0);
    hrsa2048_context_t fixed_ctx;
    memset(&fixed_ctx,0,sizeof(fixed_ctx));
    bool fixed_enc_ok=hrsa2048_encipher(&fixed_ctx,fixed_cipher.data(),data_block.data(),&fixed_private);
    bool dyn_enc_ok=hrsa_encipher(ctx,dyn_cipher.data(),data_block.data(),dyn_private);
    ok=ok && fixed_enc_ok && dyn_enc_ok && (dyn_cipher==fixed_cipher);
    bool fixed_dec_ok=hrsa2048_decipher(&fixed_ctx,fixed_recovered.data(),fixed_cipher.data(),&fixed_public);
    bool dyn_dec_ok=hrsa_decipher(ctx,dyn_recovered.data(),dyn_cipher.data(),dyn_public);
    ok=ok && fixed_dec_ok && dyn_dec_ok && (dyn_recovered==data_block) && (fixed_recovered==data_block)
         && (dyn_recovered==fixed_recovered);

    /* CRT与普通私钥运算及固定CRT结果一致 */
    size_t crt_align=hrsa_crt_context_alignment();
    hrsa_dynamic_test_buffer_t crt_ctx_storage;
    ok=ok && crt_ctx_storage.init(hrsa_crt_context_size_for_bits(bits),crt_align);
    hrsa_crt_context_t *crt_ctx=hrsa_crt_context_init_for_bits(crt_ctx_storage.ptr,crt_ctx_storage.size,bits);
    ok=ok && (crt_ctx!=NULL);
    if(crt_ctx!=NULL)
    {
        std::vector<uint8_t> dyn_crt_cipher(key_bytes,0);
        std::vector<uint8_t> fixed_crt_cipher(key_bytes,0);
        bool fixed_crt_ok=hrsa2048_encipher_crt(crt_ctx,fixed_crt_cipher.data(),data_block.data(),&fixed_crt);
        bool dyn_crt_ok=hrsa_encipher_crt(crt_ctx,dyn_crt_cipher.data(),data_block.data(),dyn_crt);
        ok=ok && fixed_crt_ok && dyn_crt_ok
             && (dyn_crt_cipher==dyn_cipher) && (dyn_crt_cipher==fixed_crt_cipher);

        hrsa_dynamic_test_buffer_t default_crt_storage;
        ok=ok && default_crt_storage.init(hrsa_crt_context_size(),hrsa_crt_context_alignment());
        hrsa_crt_context_t *default_crt_ctx=NULL;
        if(default_crt_storage.ptr!=NULL)
        {
            default_crt_ctx=hrsa_crt_context_init(default_crt_storage.ptr,default_crt_storage.size);
        }
        ok=ok && (default_crt_ctx!=NULL);
        if(default_crt_ctx!=NULL)
        {
            std::vector<uint8_t> default_cipher(key_bytes,0);
            ok=ok && hrsa_encipher_crt(default_crt_ctx,default_cipher.data(),data_block.data(),dyn_crt)
                 && (default_cipher==dyn_cipher);
            hrsa_crt_context_deinit(default_crt_ctx);
        }

        hrsa_dynamic_test_buffer_t small_crt_storage;
        ok=ok && small_crt_storage.init(hrsa_crt_context_size_for_bits(512),hrsa_crt_context_alignment());
        hrsa_crt_context_t *small_crt_ctx=NULL;
        if(small_crt_storage.ptr!=NULL)
        {
            small_crt_ctx=hrsa_crt_context_init_for_bits(small_crt_storage.ptr,small_crt_storage.size,512);
        }
        ok=ok && (small_crt_ctx!=NULL);
        if(small_crt_ctx!=NULL)
        {
            std::vector<uint8_t> out(key_bytes,0x5A);
            ok=ok && !hrsa_encipher_crt(small_crt_ctx,out.data(),data_block.data(),dyn_crt);
            bool unchanged=true;
            for(size_t i=0; i<out.size(); i++)
            {
                unchanged=unchanged && (out[i]==0x5A);
            }
            ok=ok && unchanged;
            hrsa_crt_context_deinit(small_crt_ctx);
        }
        hrsa_crt_context_deinit(crt_ctx);
    }

    /* cipher>=n拒绝且不破坏输出 */
    std::vector<uint8_t> n_bytes(key_bytes,0);
    huint2048_store_be(&fixed_crt.n,n_bytes.data(),key_bytes);
    std::vector<uint8_t> n_plus_one=n_bytes;
    for(size_t i=n_plus_one.size(); i>0; i--)
    {
        n_plus_one[i-1]++;
        if(n_plus_one[i-1]!=0)
        {
            break;
        }
    }
    std::vector<uint8_t> rejected_output(key_bytes,0x5A);
    ok=ok && !hrsa_decipher(ctx,rejected_output.data(),n_bytes.data(),dyn_public);
    bool reject_unchanged=true;
    for(size_t i=0; i<rejected_output.size(); i++)
    {
        reject_unchanged=reject_unchanged && (rejected_output[i]==0x5A);
    }
    ok=ok && reject_unchanged;
    ok=ok && !hrsa_decipher(ctx,rejected_output.data(),n_plus_one.data(),dyn_public);
    reject_unchanged=true;
    for(size_t i=0; i<rejected_output.size(); i++)
    {
        reject_unchanged=reject_unchanged && (rejected_output[i]==0x5A);
    }
    ok=ok && reject_unchanged;

    /* 密文篡改后结果改变 */
    std::vector<uint8_t> tampered=dyn_cipher;
    bool tampered_nonzero=false;
    for(size_t i=tampered.size(); i>0; i--)
    {
        if(tampered[i-1]!=0)
        {
            tampered[i-1]--;
            tampered_nonzero=true;
            break;
        }
        tampered[i-1]=0xFF;
    }
    if(!tampered_nonzero || (tampered==dyn_cipher))
    {
        tampered=dyn_cipher;
        tampered[key_bytes-1]^=0x01;
    }
    bool tampered_ok=hrsa_decipher(ctx,dyn_recovered.data(),tampered.data(),dyn_public);
    ok=ok && tampered_ok && (dyn_recovered!=data_block);

    /* 位数不匹配/无效上下文/空参数安全失败 */
    size_t other_bits=(bits==2048)?1024:2048;
    hrsa_dynamic_test_buffer_t other_ctx_storage;
    ok=ok && other_ctx_storage.init(hrsa_context_size(other_bits),align);
    hrsa_context_t *other_ctx=hrsa_context_init(other_ctx_storage.ptr,other_ctx_storage.size,other_bits);
    ok=ok && (other_ctx!=NULL);
    if(other_ctx!=NULL)
    {
        std::vector<uint8_t> out(key_bytes,0x5A);
        ok=ok && !hrsa_encipher(other_ctx,out.data(),data_block.data(),dyn_private);
        ok=ok && !hrsa_decipher(other_ctx,out.data(),dyn_cipher.data(),dyn_public);
    }
    std::vector<uint8_t> zero_ctx(hrsa_context_size(bits),0);
    std::vector<uint8_t> out(key_bytes,0x5A);
    ok=ok && !hrsa_encipher((hrsa_context_t *)(void *)zero_ctx.data(),out.data(),data_block.data(),dyn_private);
    ok=ok && !hrsa_decipher((hrsa_context_t *)(void *)zero_ctx.data(),out.data(),dyn_cipher.data(),dyn_public);
    ok=ok && !hrsa_encipher(NULL,out.data(),data_block.data(),dyn_private)
         && !hrsa_encipher(ctx,NULL,data_block.data(),dyn_private)
         && !hrsa_encipher(ctx,out.data(),NULL,dyn_private)
         && !hrsa_encipher(ctx,out.data(),data_block.data(),NULL);
    ok=ok && !hrsa_decipher(NULL,out.data(),dyn_cipher.data(),dyn_public)
         && !hrsa_decipher(ctx,NULL,dyn_cipher.data(),dyn_public)
         && !hrsa_decipher(ctx,out.data(),NULL,dyn_public)
         && !hrsa_decipher(ctx,out.data(),dyn_cipher.data(),NULL);
    ok=ok && !hrsa_encipher_crt(NULL,out.data(),data_block.data(),dyn_crt)
         && !hrsa_encipher_crt(NULL,out.data(),data_block.data(),dyn_crt);
    {
        hrsa_dynamic_test_buffer_t crtctx_storage;
        ok=ok && crtctx_storage.init(hrsa_crt_context_size_for_bits(bits),crt_align);
        hrsa_crt_context_t *valid_crt_ctx=NULL;
        if(crtctx_storage.ptr!=NULL)
        {
            valid_crt_ctx=hrsa_crt_context_init_for_bits(crtctx_storage.ptr,crtctx_storage.size,bits);
        }
        ok=ok && (valid_crt_ctx!=NULL);
        ok=ok && !hrsa_encipher_crt(valid_crt_ctx,NULL,data_block.data(),dyn_crt);
        ok=ok && !hrsa_encipher_crt(valid_crt_ctx,out.data(),NULL,dyn_crt);
        ok=ok && !hrsa_encipher_crt(valid_crt_ctx,out.data(),data_block.data(),NULL);
        std::vector<uint8_t> zero_crt(hrsa_private_key_crt_size(bits),0);
        ok=ok && !hrsa_encipher_crt(valid_crt_ctx,out.data(),data_block.data(),(const hrsa_private_key_crt_t *)(const void *)zero_crt.data());
        if(valid_crt_ctx!=NULL)
        {
            hrsa_crt_context_deinit(valid_crt_ctx);
        }
    }

    printf("hcrypto rsa dynamic fixed 2048 test: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hrsa_dynamic_test_fixed_1024(const uint8_t *pem,size_t pem_length)
{
    bool ok=true;
    hrsa_dynamic_test_pem_block_t block;
    hasn1_file_pem_object_t object;
    if(!hrsa_dynamic_test_decode_pem(pem,pem_length,&block,&object))
    {
        return false;
    }
    hasn1_file_pem_slice_t priv_der;
    if(!hrsa_dynamic_test_private_der(&object,&priv_der))
    {
        return false;
    }
    size_t bits=1024;
    size_t key_bytes=hrsa_key_bytes(bits);
    hrsa1024_public_key_t fixed_public;
    hrsa1024_private_key_t fixed_private;
    hrsa1024_private_key_crt_t fixed_crt;
    memset(&fixed_public,0,sizeof(fixed_public));
    memset(&fixed_private,0,sizeof(fixed_private));
    memset(&fixed_crt,0,sizeof(fixed_crt));
    hrsa1024_public_key_load_from_asn1_private_key(&fixed_public,priv_der.data,priv_der.length);
    hrsa1024_private_key_load_from_asn1_private_key(&fixed_private,priv_der.data,priv_der.length);
    ok=ok && hrsa_dynamic_test_load_fixed_crt_1024(&object.data.rsa_private_key,&fixed_crt);
    ok=ok && hrsa1024_public_key_is_ok(&fixed_public)
         && hrsa1024_private_key_is_ok(&fixed_private)
         && hrsa1024_private_key_crt_is_ok(&fixed_crt);

    size_t align=alignof(std::max_align_t);
    hrsa_dynamic_test_buffer_t pub_storage;
    hrsa_dynamic_test_buffer_t priv_storage;
    hrsa_dynamic_test_buffer_t crt_storage;
    hrsa_dynamic_test_buffer_t ctx_storage;
    ok=ok && pub_storage.init(hrsa_public_key_size(bits),align)
         && priv_storage.init(hrsa_private_key_size(bits),align)
         && crt_storage.init(hrsa_private_key_crt_size(bits),align)
         && ctx_storage.init(hrsa_context_size(bits),align);
    hrsa_public_key_t *dyn_public=hrsa_public_key_init(pub_storage.ptr,pub_storage.size,bits);
    hrsa_private_key_t *dyn_private=hrsa_private_key_init(priv_storage.ptr,priv_storage.size,bits);
    hrsa_private_key_crt_t *dyn_crt=hrsa_private_key_crt_init(crt_storage.ptr,crt_storage.size,bits);
    hrsa_context_t *ctx=hrsa_context_init(ctx_storage.ptr,ctx_storage.size,bits);
    ok=ok && (dyn_public!=NULL) && (dyn_private!=NULL) && (dyn_crt!=NULL) && (ctx!=NULL);
    if((dyn_public==NULL) || (dyn_private==NULL) || (dyn_crt==NULL) || (ctx==NULL))
    {
        return false;
    }
    ok=ok && hrsa_public_key_load_from_asn1_private_key(dyn_public,priv_der.data,priv_der.length)
         && hrsa_private_key_load_from_asn1_private_key(dyn_private,priv_der.data,priv_der.length);
    ok=ok && hrsa_public_key_is_ok(dyn_public) && hrsa_private_key_is_ok(dyn_private);

    uint8_t fixed_bytes[512];
    uint8_t dynamic_bytes[512];
    memset(fixed_bytes,0,sizeof(fixed_bytes));
    memset(dynamic_bytes,0,sizeof(dynamic_bytes));
    huint1024_store_be(&fixed_public.n,fixed_bytes,sizeof(fixed_public.n));
    hrsa_public_key_store_n(dynamic_bytes,key_bytes,dyn_public);
    ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0);
    huint1024_store_be(&fixed_public.e,fixed_bytes,sizeof(fixed_public.e));
    hrsa_public_key_store_e(dynamic_bytes,key_bytes,dyn_public);
    ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0);
    huint1024_store_be(&fixed_private.n,fixed_bytes,sizeof(fixed_private.n));
    hrsa_private_key_store_n(dynamic_bytes,key_bytes,dyn_private);
    ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0);
    huint1024_store_be(&fixed_private.d,fixed_bytes,sizeof(fixed_private.d));
    hrsa_private_key_store_d(dynamic_bytes,key_bytes,dyn_private);
    ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0);

    hrsa_dynamic_test_buffer_t pub2_storage;
    hrsa_dynamic_test_buffer_t priv2_storage;
    ok=ok && pub2_storage.init(hrsa_public_key_size(bits),align)
         && priv2_storage.init(hrsa_private_key_size(bits),align);
    hrsa_public_key_t *dyn_public2=hrsa_public_key_init(pub2_storage.ptr,pub2_storage.size,bits);
    hrsa_private_key_t *dyn_private2=hrsa_private_key_init(priv2_storage.ptr,priv2_storage.size,bits);
    ok=ok && (dyn_public2!=NULL) && (dyn_private2!=NULL);
    if((dyn_public2==NULL) || (dyn_private2==NULL))
    {
        return false;
    }
    huint1024_store_be(&fixed_public.n,fixed_bytes,sizeof(fixed_public.n));
    hrsa_public_key_load_n(dyn_public2,fixed_bytes,key_bytes);
    hrsa_public_key_store_n(dynamic_bytes,key_bytes,dyn_public2);
    ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0);
    huint1024_store_be(&fixed_public.e,fixed_bytes,sizeof(fixed_public.e));
    hrsa_public_key_load_e(dyn_public2,fixed_bytes,key_bytes);
    hrsa_public_key_store_e(dynamic_bytes,key_bytes,dyn_public2);
    ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0);
    huint1024_store_be(&fixed_private.n,fixed_bytes,sizeof(fixed_private.n));
    hrsa_private_key_load_n(dyn_private2,fixed_bytes,key_bytes);
    hrsa_private_key_store_n(dynamic_bytes,key_bytes,dyn_private2);
    ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0);
    huint1024_store_be(&fixed_private.d,fixed_bytes,sizeof(fixed_private.d));
    hrsa_private_key_load_d(dyn_private2,fixed_bytes,key_bytes);
    hrsa_private_key_store_d(dynamic_bytes,key_bytes,dyn_private2);
    ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0);
    ok=ok && hrsa_public_key_is_ok(dyn_public2) && hrsa_private_key_is_ok(dyn_private2);

#define HRSA_DYNAMIC_TEST_CRT_FIELD_1024(field) do { \
        huint1024_store_be(&fixed_crt.field,fixed_bytes,key_bytes); \
        hrsa_private_key_crt_load_##field(dyn_crt,fixed_bytes,key_bytes); \
        hrsa_private_key_crt_store_##field(dynamic_bytes,key_bytes,dyn_crt); \
        ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0); \
    } while(0)
    HRSA_DYNAMIC_TEST_CRT_FIELD_1024(n);
    HRSA_DYNAMIC_TEST_CRT_FIELD_1024(e);
    HRSA_DYNAMIC_TEST_CRT_FIELD_1024(d);
    HRSA_DYNAMIC_TEST_CRT_FIELD_1024(p);
    HRSA_DYNAMIC_TEST_CRT_FIELD_1024(q);
    HRSA_DYNAMIC_TEST_CRT_FIELD_1024(dp);
    HRSA_DYNAMIC_TEST_CRT_FIELD_1024(dq);
    HRSA_DYNAMIC_TEST_CRT_FIELD_1024(qinv);
#undef HRSA_DYNAMIC_TEST_CRT_FIELD_1024
    ok=ok && hrsa_private_key_crt_is_ok(dyn_crt);

    uint8_t p_bytes[512];
    huint1024_store_be(&fixed_crt.p,p_bytes,key_bytes);
    uint8_t p_tampered[512];
    memcpy(p_tampered,p_bytes,key_bytes);
    p_tampered[key_bytes-1]^=0x01;
    hrsa_private_key_crt_load_p(dyn_crt,p_tampered,key_bytes);
    ok=ok && !hrsa_private_key_crt_is_ok(dyn_crt);
    hrsa_private_key_crt_load_p(dyn_crt,p_bytes,key_bytes);
    ok=ok && hrsa_private_key_crt_is_ok(dyn_crt);
    uint8_t q_bytes[512];
    huint1024_store_be(&fixed_crt.q,q_bytes,key_bytes);
    uint8_t zero_bytes[512];
    memset(zero_bytes,0,sizeof(zero_bytes));
    hrsa_private_key_crt_load_q(dyn_crt,zero_bytes,key_bytes);
    ok=ok && !hrsa_private_key_crt_is_ok(dyn_crt);
    hrsa_private_key_crt_load_q(dyn_crt,q_bytes,key_bytes);
    ok=ok && hrsa_private_key_crt_is_ok(dyn_crt);

    std::vector<uint8_t> data_block(key_bytes,0);
    for(size_t i=1; i<key_bytes; i++)
    {
        data_block[i]=(uint8_t)(i*19+7);
    }
    std::vector<uint8_t> dyn_cipher(key_bytes,0);
    std::vector<uint8_t> fixed_cipher(key_bytes,0);
    std::vector<uint8_t> dyn_recovered(key_bytes,0);
    std::vector<uint8_t> fixed_recovered(key_bytes,0);
    hrsa1024_context_t fixed_ctx;
    memset(&fixed_ctx,0,sizeof(fixed_ctx));
    bool fixed_enc_ok=hrsa1024_encipher(&fixed_ctx,fixed_cipher.data(),data_block.data(),&fixed_private);
    bool dyn_enc_ok=hrsa_encipher(ctx,dyn_cipher.data(),data_block.data(),dyn_private);
    ok=ok && fixed_enc_ok && dyn_enc_ok && (dyn_cipher==fixed_cipher);
    bool fixed_dec_ok=hrsa1024_decipher(&fixed_ctx,fixed_recovered.data(),fixed_cipher.data(),&fixed_public);
    bool dyn_dec_ok=hrsa_decipher(ctx,dyn_recovered.data(),dyn_cipher.data(),dyn_public);
    ok=ok && fixed_dec_ok && dyn_dec_ok && (dyn_recovered==data_block) && (fixed_recovered==data_block)
         && (dyn_recovered==fixed_recovered);

    size_t crt_align=hrsa_crt_context_alignment();
    hrsa_dynamic_test_buffer_t crt_ctx_storage;
    ok=ok && crt_ctx_storage.init(hrsa_crt_context_size_for_bits(bits),crt_align);
    hrsa_crt_context_t *crt_ctx=hrsa_crt_context_init_for_bits(crt_ctx_storage.ptr,crt_ctx_storage.size,bits);
    ok=ok && (crt_ctx!=NULL);
    if(crt_ctx!=NULL)
    {
        std::vector<uint8_t> dyn_crt_cipher(key_bytes,0);
        std::vector<uint8_t> fixed_crt_cipher(key_bytes,0);
        bool fixed_crt_ok=hrsa1024_encipher_crt(crt_ctx,fixed_crt_cipher.data(),data_block.data(),&fixed_crt);
        bool dyn_crt_ok=hrsa_encipher_crt(crt_ctx,dyn_crt_cipher.data(),data_block.data(),dyn_crt);
        ok=ok && fixed_crt_ok && dyn_crt_ok
             && (dyn_crt_cipher==dyn_cipher) && (dyn_crt_cipher==fixed_crt_cipher);

        hrsa_dynamic_test_buffer_t small_crt_storage;
        ok=ok && small_crt_storage.init(hrsa_crt_context_size_for_bits(512),hrsa_crt_context_alignment());
        hrsa_crt_context_t *small_crt_ctx=NULL;
        if(small_crt_storage.ptr!=NULL)
        {
            small_crt_ctx=hrsa_crt_context_init_for_bits(small_crt_storage.ptr,small_crt_storage.size,512);
        }
        ok=ok && (small_crt_ctx!=NULL);
        if(small_crt_ctx!=NULL)
        {
            std::vector<uint8_t> out(key_bytes,0x5A);
            ok=ok && !hrsa_encipher_crt(small_crt_ctx,out.data(),data_block.data(),dyn_crt);
            bool unchanged=true;
            for(size_t i=0; i<out.size(); i++)
            {
                unchanged=unchanged && (out[i]==0x5A);
            }
            ok=ok && unchanged;
            hrsa_crt_context_deinit(small_crt_ctx);
        }
        hrsa_crt_context_deinit(crt_ctx);
    }

    std::vector<uint8_t> n_bytes(key_bytes,0);
    huint1024_store_be(&fixed_crt.n,n_bytes.data(),key_bytes);
    std::vector<uint8_t> n_plus_one=n_bytes;
    for(size_t i=n_plus_one.size(); i>0; i--)
    {
        n_plus_one[i-1]++;
        if(n_plus_one[i-1]!=0)
        {
            break;
        }
    }
    std::vector<uint8_t> rejected_output(key_bytes,0x5A);
    ok=ok && !hrsa_decipher(ctx,rejected_output.data(),n_bytes.data(),dyn_public);
    bool reject_unchanged=true;
    for(size_t i=0; i<rejected_output.size(); i++)
    {
        reject_unchanged=reject_unchanged && (rejected_output[i]==0x5A);
    }
    ok=ok && reject_unchanged;
    ok=ok && !hrsa_decipher(ctx,rejected_output.data(),n_plus_one.data(),dyn_public);
    reject_unchanged=true;
    for(size_t i=0; i<rejected_output.size(); i++)
    {
        reject_unchanged=reject_unchanged && (rejected_output[i]==0x5A);
    }
    ok=ok && reject_unchanged;

    std::vector<uint8_t> tampered=dyn_cipher;
    bool tampered_nonzero=false;
    for(size_t i=tampered.size(); i>0; i--)
    {
        if(tampered[i-1]!=0)
        {
            tampered[i-1]--;
            tampered_nonzero=true;
            break;
        }
        tampered[i-1]=0xFF;
    }
    if(!tampered_nonzero || (tampered==dyn_cipher))
    {
        tampered=dyn_cipher;
        tampered[key_bytes-1]^=0x01;
    }
    bool tampered_ok=hrsa_decipher(ctx,dyn_recovered.data(),tampered.data(),dyn_public);
    ok=ok && tampered_ok && (dyn_recovered!=data_block);

    size_t other_bits=(bits==1024)?2048:1024;
    hrsa_dynamic_test_buffer_t other_ctx_storage;
    ok=ok && other_ctx_storage.init(hrsa_context_size(other_bits),align);
    hrsa_context_t *other_ctx=hrsa_context_init(other_ctx_storage.ptr,other_ctx_storage.size,other_bits);
    ok=ok && (other_ctx!=NULL);
    if(other_ctx!=NULL)
    {
        std::vector<uint8_t> out(key_bytes,0x5A);
        ok=ok && !hrsa_encipher(other_ctx,out.data(),data_block.data(),dyn_private);
        ok=ok && !hrsa_decipher(other_ctx,out.data(),dyn_cipher.data(),dyn_public);
    }
    std::vector<uint8_t> out(key_bytes,0x5A);
    ok=ok && !hrsa_encipher(NULL,out.data(),data_block.data(),dyn_private)
         && !hrsa_encipher(ctx,NULL,data_block.data(),dyn_private)
         && !hrsa_encipher(ctx,out.data(),NULL,dyn_private)
         && !hrsa_encipher(ctx,out.data(),data_block.data(),NULL);
    ok=ok && !hrsa_decipher(NULL,out.data(),dyn_cipher.data(),dyn_public)
         && !hrsa_decipher(ctx,NULL,dyn_cipher.data(),dyn_public)
         && !hrsa_decipher(ctx,out.data(),NULL,dyn_public)
         && !hrsa_decipher(ctx,out.data(),dyn_cipher.data(),NULL);

    printf("hcrypto rsa dynamic fixed 1024 test: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hrsa_dynamic_test_asn1_public(void)
{
    bool ok=true;
    const uint8_t *pem=hbox_unittest_resource_get("pem/rsapublickey-pkcs1.pem");
    size_t pem_length=hbox_unittest_resource_size("pem/rsapublickey-pkcs1.pem");
    if((pem==NULL) || (pem_length==0))
    {
        printf("hcrypto rsa dynamic asn1 public test: skipped(no resource)\r\n");
        return true;
    }
    hrsa_dynamic_test_pem_block_t block;
    hasn1_file_pem_object_t object;
    if(!hrsa_dynamic_test_decode_pem(pem,pem_length,&block,&object))
    {
        return false;
    }
    hasn1_file_pem_slice_t pub_der;
    pub_der.data=object.der.data;
    pub_der.length=object.der.length;
    size_t bits=2048;
    size_t key_bytes=hrsa_key_bytes(bits);
    hrsa2048_public_key_t fixed_public;
    memset(&fixed_public,0,sizeof(fixed_public));
    bool fixed_ok=hrsa2048_public_key_load_from_asn1_public_key(&fixed_public,pub_der.data,pub_der.length);
    ok=ok && fixed_ok && hrsa2048_public_key_is_ok(&fixed_public);

    size_t align=alignof(std::max_align_t);
    hrsa_dynamic_test_buffer_t pub_storage;
    ok=ok && pub_storage.init(hrsa_public_key_size(bits),align);
    hrsa_public_key_t *dyn_public=hrsa_public_key_init(pub_storage.ptr,pub_storage.size,bits);
    ok=ok && (dyn_public!=NULL);
    if(dyn_public!=NULL)
    {
        ok=ok && hrsa_public_key_load_from_asn1_public_key(dyn_public,pub_der.data,pub_der.length);
        ok=ok && hrsa_public_key_is_ok(dyn_public);
        uint8_t fixed_bytes[512];
        uint8_t dynamic_bytes[512];
        huint2048_store_be(&fixed_public.n,fixed_bytes,sizeof(fixed_public.n));
        hrsa_public_key_store_n(dynamic_bytes,key_bytes,dyn_public);
        ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0);
        huint2048_store_be(&fixed_public.e,fixed_bytes,sizeof(fixed_public.e));
        hrsa_public_key_store_e(dynamic_bytes,key_bytes,dyn_public);
        ok=ok && (memcmp(fixed_bytes,dynamic_bytes,key_bytes)==0);
        ok=ok && !hrsa_public_key_load_from_asn1_public_key(NULL,pub_der.data,pub_der.length);
        ok=ok && !hrsa_public_key_load_from_asn1_public_key(dyn_public,NULL,0);
    }
    printf("hcrypto rsa dynamic asn1 public test: %s\r\n",ok?"ok":"failed");
    return ok;
}


static void hrsa_dynamic_test_der_append_length(std::vector<uint8_t> &out,size_t length)
{
    if(length<0x80U)
    {
        out.push_back((uint8_t)length);
    }
    else if(length<=0xFFU)
    {
        out.push_back(0x81U);
        out.push_back((uint8_t)length);
    }
    else
    {
        out.push_back(0x82U);
        out.push_back((uint8_t)((length>>8)&0xFFU));
        out.push_back((uint8_t)(length&0xFFU));
    }
}

static std::vector<uint8_t> hrsa_dynamic_test_der_integer(const std::vector<uint8_t> &value)
{
    std::vector<uint8_t> out;
    out.push_back(0x02U);
    hrsa_dynamic_test_der_append_length(out,value.size());
    out.insert(out.end(),value.begin(),value.end());
    return out;
}

static std::vector<uint8_t> hrsa_dynamic_test_der_sequence(const std::vector<std::vector<uint8_t>> &items)
{
    std::vector<uint8_t> body;
    for(size_t i=0; i<items.size(); i++)
    {
        body.insert(body.end(),items[i].begin(),items[i].end());
    }
    std::vector<uint8_t> out;
    out.push_back(0x30U);
    hrsa_dynamic_test_der_append_length(out,body.size());
    out.insert(out.end(),body.begin(),body.end());
    return out;
}

static bool hrsa_dynamic_test_field_bounds(void)
{
    bool ok=true;
    size_t bits=1024;
    size_t key_bytes=hrsa_key_bytes(bits);
    size_t align=alignof(std::max_align_t);
    hrsa_dynamic_test_buffer_t pub_storage;
    hrsa_dynamic_test_buffer_t crt_storage;
    ok=ok && pub_storage.init(hrsa_public_key_size(bits),align)
         && crt_storage.init(hrsa_private_key_crt_size(bits),align);
    if((pub_storage.ptr==NULL) || (crt_storage.ptr==NULL))
    {
        return false;
    }
    hrsa_public_key_t *pub=hrsa_public_key_init(pub_storage.ptr,pub_storage.size,bits);
    hrsa_private_key_crt_t *crt=hrsa_private_key_crt_init(crt_storage.ptr,crt_storage.size,bits);
    ok=ok && (pub!=NULL) && (crt!=NULL);
    if((pub==NULL) || (crt==NULL))
    {
        return false;
    }

    std::vector<uint8_t> valid(key_bytes,0);
    for(size_t i=0; i<key_bytes; i++)
    {
        valid[i]=(uint8_t)(i*13U+5U);
    }
    valid[0]|=0x80U;

    hrsa_public_key_load_n(pub,valid.data(),valid.size());
    hrsa_public_key_load_e(pub,valid.data(),valid.size());
    std::vector<uint8_t> stored(key_bytes+8,0xA5);
    hrsa_public_key_store_n(stored.data(),key_bytes,pub);
    ok=ok && (memcmp(stored.data(),valid.data(),key_bytes)==0);
    bool guard_ok=true;
    for(size_t i=key_bytes; i<stored.size(); i++)
    {
        guard_ok=guard_ok && (stored[i]==0xA5);
    }
    ok=ok && guard_ok;

    /* 超宽且前缀非0：load不修改，store不写入 */
    std::vector<uint8_t> oversized(key_bytes+4,0);
    oversized[0]=0x01;
    memcpy(&oversized[4],valid.data(),key_bytes);
    oversized[4+key_bytes-1]^=0x55U;
    hrsa_public_key_load_n(pub,oversized.data(),oversized.size());
    std::vector<uint8_t> after_load(key_bytes,0);
    hrsa_public_key_store_n(after_load.data(),key_bytes,pub);
    ok=ok && (memcmp(after_load.data(),valid.data(),key_bytes)==0);

    std::vector<uint8_t> rejected_store(key_bytes+8,0xA5);
    std::vector<uint8_t> rejected_snapshot=rejected_store;
    hrsa_public_key_store_n(rejected_store.data(),key_bytes+4,pub);
    ok=ok && (rejected_store==rejected_snapshot);

    /* 超出key_bytes的前缀全0(如ASN.1符号字节)：规范化为低key_bytes字节 */
    std::vector<uint8_t> padded(key_bytes+4,0);
    memcpy(&padded[4],valid.data(),key_bytes);
    hrsa_public_key_load_n(pub,padded.data(),padded.size());
    std::fill(stored.begin(),stored.end(),0xA5);
    hrsa_public_key_store_n(stored.data(),key_bytes,pub);
    ok=ok && (memcmp(stored.data(),valid.data(),key_bytes)==0);

    /* len=0不做修改 */
    hrsa_public_key_load_n(pub,valid.data(),0);
    std::fill(after_load.begin(),after_load.end(),0);
    hrsa_public_key_store_n(after_load.data(),key_bytes,pub);
    ok=ok && (after_load==valid);

    /* CRT字段同样限制在key_bytes */
    uint8_t p3[1]= {3};
    uint8_t q5[1]= {5};
    uint8_t n15[1]= {15};
    uint8_t seven[1]= {7};
    uint8_t one[1]= {1};
    uint8_t two[1]= {2};
    hrsa_private_key_crt_load_n(crt,n15,1);
    hrsa_private_key_crt_load_e(crt,seven,1);
    hrsa_private_key_crt_load_d(crt,one,1);
    hrsa_private_key_crt_load_p(crt,p3,1);
    hrsa_private_key_crt_load_q(crt,q5,1);
    hrsa_private_key_crt_load_dp(crt,one,1);
    hrsa_private_key_crt_load_dq(crt,one,1);
    hrsa_private_key_crt_load_qinv(crt,two,1);
    ok=ok && hrsa_private_key_crt_is_ok(crt);
    uint8_t p_store[8];
    memset(p_store,0x5A,sizeof(p_store));
    hrsa_private_key_crt_store_p(p_store,key_bytes+4,crt);
    bool p_store_unchanged=true;
    for(size_t i=0; i<sizeof(p_store); i++)
    {
        p_store_unchanged=p_store_unchanged && (p_store[i]==0x5A);
    }
    ok=ok && p_store_unchanged;
    std::vector<uint8_t> p_over(key_bytes+4,0);
    p_over[0]=0x01;
    p_over[key_bytes+3]=4;
    hrsa_private_key_crt_load_p(crt,p_over.data(),p_over.size());
    ok=ok && hrsa_private_key_crt_is_ok(crt);
    uint8_t p_check[1]= {0};
    hrsa_private_key_crt_store_p(p_check,1,crt);
    ok=ok && (p_check[0]==3);

    printf("hcrypto rsa dynamic field bounds test: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hrsa_dynamic_test_asn1_bounds(void)
{
    bool ok=true;
    size_t bits=2048;
    size_t key_bytes=hrsa_key_bytes(bits);
    size_t align=alignof(std::max_align_t);
    hrsa_dynamic_test_buffer_t pub_storage;
    hrsa_dynamic_test_buffer_t priv_storage;
    ok=ok && pub_storage.init(hrsa_public_key_size(bits),align)
         && priv_storage.init(hrsa_private_key_size(bits),align);
    if((pub_storage.ptr==NULL) || (priv_storage.ptr==NULL))
    {
        return false;
    }
    hrsa_public_key_t *pub=hrsa_public_key_init(pub_storage.ptr,pub_storage.size,bits);
    hrsa_private_key_t *priv=hrsa_private_key_init(priv_storage.ptr,priv_storage.size,bits);
    ok=ok && (pub!=NULL) && (priv!=NULL);
    if((pub==NULL) || (priv==NULL))
    {
        return false;
    }
    std::vector<uint8_t> modulus(key_bytes,0);
    for(size_t i=0; i<key_bytes; i++)
    {
        modulus[i]=(uint8_t)(i*7U+3U);
    }
    modulus[0]|=0x80U;
    std::vector<uint8_t> e_value= {0x01,0x00,0x01};
    std::vector<uint8_t> pub_der=hrsa_dynamic_test_der_sequence(
    {
        hrsa_dynamic_test_der_integer(modulus),
        hrsa_dynamic_test_der_integer(e_value)
    });
    ok=ok && hrsa_public_key_load_from_asn1_public_key(pub,pub_der.data(),pub_der.size());
    std::vector<uint8_t> stored(key_bytes,0);
    hrsa_public_key_store_n(stored.data(),key_bytes,pub);
    ok=ok && (stored==modulus);
    hrsa_public_key_store_e(stored.data(),key_bytes,pub);
    std::vector<uint8_t> e_expected(key_bytes,0);
    e_expected[key_bytes-3]=0x01;
    e_expected[key_bytes-2]=0x00;
    e_expected[key_bytes-1]=0x01;
    ok=ok && (stored==e_expected);

    /* ASN.1正整数符号前缀0x00(长度key_bytes+1)应接受 */
    std::vector<uint8_t> signed_modulus(key_bytes+1,0);
    memcpy(&signed_modulus[1],modulus.data(),key_bytes);
    std::vector<uint8_t> signed_der=hrsa_dynamic_test_der_sequence(
    {
        hrsa_dynamic_test_der_integer(signed_modulus),
        hrsa_dynamic_test_der_integer(e_value)
    });
    hrsa_public_key_t *pub2=hrsa_public_key_init(pub_storage.ptr,pub_storage.size,bits);
    ok=ok && (pub2!=NULL);
    ok=ok && (pub2!=NULL) && hrsa_public_key_load_from_asn1_public_key(pub2,signed_der.data(),signed_der.size());
    hrsa_public_key_store_n(stored.data(),key_bytes,pub2);
    ok=ok && (stored==modulus);

    /* 超宽ASN.1整数(非零高位)应返回false且不修改对象 */
    std::vector<uint8_t> oversized_modulus(key_bytes+1,0);
    oversized_modulus[0]=0x01;
    memcpy(&oversized_modulus[1],modulus.data(),key_bytes);
    std::vector<uint8_t> oversized_pub_der=hrsa_dynamic_test_der_sequence(
    {
        hrsa_dynamic_test_der_integer(oversized_modulus),
        hrsa_dynamic_test_der_integer(e_value)
    });
    std::vector<uint8_t> pub_snapshot(pub_storage.ptr,pub_storage.ptr+pub_storage.size);
    ok=ok && !hrsa_public_key_load_from_asn1_public_key(pub,oversized_pub_der.data(),oversized_pub_der.size());
    ok=ok && (memcmp(pub_storage.ptr,pub_snapshot.data(),pub_snapshot.size())==0);

    std::vector<uint8_t> version= {0x00};
    std::vector<uint8_t> private_der=hrsa_dynamic_test_der_sequence(
    {
        hrsa_dynamic_test_der_integer(version),
        hrsa_dynamic_test_der_integer(modulus),
        hrsa_dynamic_test_der_integer(e_value),
        hrsa_dynamic_test_der_integer(modulus)
    });
    std::vector<uint8_t> priv_snapshot(priv_storage.ptr,priv_storage.ptr+priv_storage.size);
    ok=ok && hrsa_private_key_load_from_asn1_private_key(priv,private_der.data(),private_der.size());
    std::vector<uint8_t> priv_after(priv_storage.ptr,priv_storage.ptr+priv_storage.size);
    ok=ok && (priv_after!=priv_snapshot);

    std::vector<uint8_t> oversized_private_der=hrsa_dynamic_test_der_sequence(
    {
        hrsa_dynamic_test_der_integer(version),
        hrsa_dynamic_test_der_integer(oversized_modulus),
        hrsa_dynamic_test_der_integer(e_value),
        hrsa_dynamic_test_der_integer(modulus)
    });
    priv_snapshot.assign(priv_storage.ptr,priv_storage.ptr+priv_storage.size);
    ok=ok && !hrsa_private_key_load_from_asn1_private_key(priv,oversized_private_der.data(),oversized_private_der.size());
    ok=ok && (memcmp(priv_storage.ptr,priv_snapshot.data(),priv_snapshot.size())==0);

    printf("hcrypto rsa dynamic asn1 bounds test: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hrsa_dynamic_test_crt_rules(void)
{
    bool ok=true;
    size_t bits=1024;
    size_t key_bytes=hrsa_key_bytes(bits);
    size_t align=alignof(std::max_align_t);
    hrsa_dynamic_test_buffer_t crt_storage;
    ok=ok && crt_storage.init(hrsa_private_key_crt_size(bits),align);
    if(crt_storage.ptr==NULL)
    {
        return false;
    }
    hrsa_private_key_crt_t *crt=hrsa_private_key_crt_init(crt_storage.ptr,crt_storage.size,bits);
    ok=ok && (crt!=NULL);
    if(crt==NULL)
    {
        return false;
    }
    uint8_t p3[1]= {3};
    uint8_t q5[1]= {5};
    uint8_t n15[1]= {15};
    uint8_t seven[1]= {7};
    uint8_t one[1]= {1};
    uint8_t two[1]= {2};
#define HRSA_DYNAMIC_TEST_LOAD_SMALL_CRT() do { \
        hrsa_private_key_crt_load_n(crt,n15,1); \
        hrsa_private_key_crt_load_e(crt,seven,1); \
        hrsa_private_key_crt_load_d(crt,one,1); \
        hrsa_private_key_crt_load_p(crt,p3,1); \
        hrsa_private_key_crt_load_q(crt,q5,1); \
        hrsa_private_key_crt_load_dp(crt,one,1); \
        hrsa_private_key_crt_load_dq(crt,one,1); \
        hrsa_private_key_crt_load_qinv(crt,two,1); \
    } while(0)
    HRSA_DYNAMIC_TEST_LOAD_SMALL_CRT();
    std::vector<uint8_t> snapshot(crt_storage.ptr,crt_storage.ptr+crt_storage.size);
    const hrsa_private_key_crt_t *const_crt=crt;
    ok=ok && hrsa_private_key_crt_is_ok(const_crt);
    ok=ok && hrsa_private_key_crt_is_ok(const_crt);
    ok=ok && (memcmp(crt_storage.ptr,snapshot.data(),snapshot.size())==0);

    /* p超过半长(513位)但p*q==n，仍应拒绝 */
    std::vector<uint8_t> half_over(key_bytes,0);
    half_over[key_bytes-65]=0x01;
    half_over[key_bytes-1]=0x01;
    uint8_t one_byte[1]= {1};
    hrsa_private_key_crt_load_n(crt,half_over.data(),half_over.size());
    hrsa_private_key_crt_load_e(crt,seven,1);
    hrsa_private_key_crt_load_d(crt,one,1);
    hrsa_private_key_crt_load_p(crt,half_over.data(),half_over.size());
    hrsa_private_key_crt_load_q(crt,one_byte,1);
    hrsa_private_key_crt_load_dp(crt,one,1);
    hrsa_private_key_crt_load_dq(crt,one,1);
    hrsa_private_key_crt_load_qinv(crt,one,1);
    ok=ok && !hrsa_private_key_crt_is_ok(crt);

    /* q超过半长同样拒绝 */
    hrsa_private_key_crt_load_n(crt,half_over.data(),half_over.size());
    hrsa_private_key_crt_load_p(crt,one_byte,1);
    hrsa_private_key_crt_load_q(crt,half_over.data(),half_over.size());
    ok=ok && !hrsa_private_key_crt_is_ok(crt);

    /* 位宽低于256位拒绝 */
    size_t small_bits=128;
    hrsa_dynamic_test_buffer_t small_storage;
    ok=ok && small_storage.init(hrsa_private_key_crt_size(small_bits),align);
    hrsa_private_key_crt_t *small_crt=NULL;
    if(small_storage.ptr!=NULL)
    {
        small_crt=hrsa_private_key_crt_init(small_storage.ptr,small_storage.size,small_bits);
    }
    ok=ok && (small_crt!=NULL);
    if(small_crt!=NULL)
    {
        hrsa_private_key_crt_load_n(small_crt,n15,1);
        hrsa_private_key_crt_load_e(small_crt,seven,1);
        hrsa_private_key_crt_load_d(small_crt,one,1);
        hrsa_private_key_crt_load_p(small_crt,p3,1);
        hrsa_private_key_crt_load_q(small_crt,q5,1);
        hrsa_private_key_crt_load_dp(small_crt,one,1);
        hrsa_private_key_crt_load_dq(small_crt,one,1);
        hrsa_private_key_crt_load_qinv(small_crt,two,1);
        ok=ok && !hrsa_private_key_crt_is_ok(small_crt);
        hrsa_dynamic_test_buffer_t crtctx_storage;
        ok=ok && crtctx_storage.init(hrsa_crt_context_size_for_bits(512),hrsa_crt_context_alignment());
        hrsa_crt_context_t *crtctx=NULL;
        if(crtctx_storage.ptr!=NULL)
        {
            crtctx=hrsa_crt_context_init_for_bits(crtctx_storage.ptr,crtctx_storage.size,512);
        }
        if(crtctx!=NULL)
        {
            uint8_t out[16];
            uint8_t in[16]= {0};
            in[15]=7;
            memset(out,0x5A,sizeof(out));
            ok=ok && !hrsa_encipher_crt(crtctx,out,in,small_crt);
            bool unchanged=true;
            for(size_t i=0; i<sizeof(out); i++)
            {
                unchanged=unchanged && (out[i]==0x5A);
            }
            ok=ok && unchanged;
            hrsa_crt_context_deinit(crtctx);
        }
    }
#undef HRSA_DYNAMIC_TEST_LOAD_SMALL_CRT
    printf("hcrypto rsa dynamic crt rules test: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hrsa_dynamic_test_crt_4096(void)
{
    bool ok=true;
    size_t bits=4096;
    size_t key_bytes=hrsa_key_bytes(bits);
    size_t align=alignof(std::max_align_t);
    hrsa_dynamic_test_buffer_t pub_storage;
    hrsa_dynamic_test_buffer_t priv_storage;
    hrsa_dynamic_test_buffer_t crt_storage;
    hrsa_dynamic_test_buffer_t ctx_storage;
    hrsa_dynamic_test_buffer_t crtctx_storage;
    ok=ok && pub_storage.init(hrsa_public_key_size(bits),align)
         && priv_storage.init(hrsa_private_key_size(bits),align)
         && crt_storage.init(hrsa_private_key_crt_size(bits),align)
         && ctx_storage.init(hrsa_context_size(bits),align)
         && crtctx_storage.init(hrsa_crt_context_size_for_bits(bits),hrsa_crt_context_alignment());
    if((pub_storage.ptr==NULL) || (priv_storage.ptr==NULL) || (crt_storage.ptr==NULL)
            || (ctx_storage.ptr==NULL) || (crtctx_storage.ptr==NULL))
    {
        return false;
    }
    hrsa_public_key_t *pub=hrsa_public_key_init(pub_storage.ptr,pub_storage.size,bits);
    hrsa_private_key_t *priv=hrsa_private_key_init(priv_storage.ptr,priv_storage.size,bits);
    hrsa_private_key_crt_t *crt=hrsa_private_key_crt_init(crt_storage.ptr,crt_storage.size,bits);
    hrsa_context_t *ctx=hrsa_context_init(ctx_storage.ptr,ctx_storage.size,bits);
    hrsa_crt_context_t *crtctx=hrsa_crt_context_init_for_bits(crtctx_storage.ptr,crtctx_storage.size,bits);
    ok=ok && (pub!=NULL) && (priv!=NULL) && (crt!=NULL) && (ctx!=NULL) && (crtctx!=NULL);
    if((pub==NULL) || (priv==NULL) || (crt==NULL) || (ctx==NULL) || (crtctx==NULL))
    {
        return false;
    }
    ok=ok && (hrsa_crt_context_bits(crtctx)==bits);
    /* n=15,p=3,q=5,e=3,d=3,dp=1,dq=3,qinv=2：小型模数验证4096位动态路径 */
    uint8_t n15[1]= {15};
    uint8_t p3[1]= {3};
    uint8_t q5[1]= {5};
    uint8_t e3[1]= {3};
    uint8_t d3[1]= {3};
    uint8_t one[1]= {1};
    uint8_t two[1]= {2};
    hrsa_public_key_load_n(pub,n15,1);
    hrsa_public_key_load_e(pub,e3,1);
    hrsa_private_key_load_n(priv,n15,1);
    hrsa_private_key_load_d(priv,d3,1);
    hrsa_private_key_crt_load_n(crt,n15,1);
    hrsa_private_key_crt_load_e(crt,e3,1);
    hrsa_private_key_crt_load_d(crt,d3,1);
    hrsa_private_key_crt_load_p(crt,p3,1);
    hrsa_private_key_crt_load_q(crt,q5,1);
    hrsa_private_key_crt_load_dp(crt,one,1);
    hrsa_private_key_crt_load_dq(crt,d3,1);
    hrsa_private_key_crt_load_qinv(crt,two,1);
    std::vector<uint8_t> crt_snapshot(crt_storage.ptr,crt_storage.ptr+crt_storage.size);
    ok=ok && hrsa_public_key_is_ok(pub) && hrsa_private_key_is_ok(priv) && hrsa_private_key_crt_is_ok(crt);
    std::vector<uint8_t> data_block(key_bytes,0);
    data_block[key_bytes-1]=7;
    std::vector<uint8_t> cipher(key_bytes,0);
    std::vector<uint8_t> crt_cipher(key_bytes,0);
    std::vector<uint8_t> recovered(key_bytes,0);
    ok=ok && hrsa_encipher(ctx,cipher.data(),data_block.data(),priv);
    ok=ok && hrsa_encipher_crt(crtctx,crt_cipher.data(),data_block.data(),crt);
    ok=ok && (crt_cipher==cipher);
    ok=ok && hrsa_decipher(ctx,recovered.data(),cipher.data(),pub);
    ok=ok && (recovered==data_block);
    ok=ok && (memcmp(crt_storage.ptr,crt_snapshot.data(),crt_snapshot.size())==0);
    hrsa_crt_context_deinit(crtctx);
    printf("hcrypto rsa dynamic crt 4096 test: %s\r\n",ok?"ok":"failed");
    return ok;
}

int hrsa_dynamic_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=ok && hrsa_dynamic_test_sizes();
    ok=ok && hrsa_dynamic_test_is_ok();
    ok=ok && hrsa_dynamic_test_field_bounds();
    ok=ok && hrsa_dynamic_test_asn1_bounds();
    ok=ok && hrsa_dynamic_test_crt_rules();
    ok=ok && hrsa_dynamic_test_crt_4096();
    ok=ok && hrsa_dynamic_test_asn1_public();
    const uint8_t *pem2048=hbox_unittest_resource_get("pem/alt1-key.pem");
    size_t pem2048_length=hbox_unittest_resource_size("pem/alt1-key.pem");
    if((pem2048==NULL) || (pem2048_length==0))
    {
        printf("hcrypto rsa dynamic fixed 2048 test: skipped(no resource)\r\n");
    }
    else
    {
        ok=ok && hrsa_dynamic_test_fixed_2048(pem2048,pem2048_length);
    }
    const uint8_t *pem1024=hbox_unittest_resource_get("pem/rsa1024-private.pem");
    size_t pem1024_length=hbox_unittest_resource_size("pem/rsa1024-private.pem");
    if((pem1024==NULL) || (pem1024_length==0))
    {
        printf("hcrypto rsa dynamic fixed 1024 test: skipped(no resource)\r\n");
    }
    else
    {
        ok=ok && hrsa_dynamic_test_fixed_1024(pem1024,pem1024_length);
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hrsa_dynamic_test(argc,argv);
}
