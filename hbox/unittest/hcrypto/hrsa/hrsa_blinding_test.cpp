/*
 * hbox 单元测试
 * RSA私钥运算盲化测试：正确性、宏开关、随机失败注入、边界与性能计时。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cstddef>
#include <vector>
#include <chrono>
#include "hbox.h"
#ifdef HBOX_UNITTEST_WITH_RC
#include "hrc.h"
static const uint8_t *hrsa_blinding_test_resource_get(const char *name)
{
    return RCGetHandle(name);
}
static size_t hrsa_blinding_test_resource_size(const char *name)
{
    return RCGetSize(name);
}
#else
static const uint8_t *hrsa_blinding_test_resource_get(const char *name)
{
    (void)name;
    return NULL;
}
static size_t hrsa_blinding_test_resource_size(const char *name)
{
    (void)name;
    return 0;
}
#endif

#if defined(HDEFAULTS_OS_LINUX_SYSCALL32_getrandom) || defined(HDEFAULTS_OS_LINUX_SYSCALL64_getrandom) || defined(HDEFAULTS_OS_FREEBSD_SYSCALL_getrandom)
#define HRSA_BLINDING_TEST_RNG_INJECTION 1
#if defined(HDEFAULTS_OS_LINUX_SYSCALL32_getrandom)
#define HRSA_BLINDING_TEST_GETRANDOM_NUMBER HDEFAULTS_OS_LINUX_SYSCALL32_getrandom
#elif defined(HDEFAULTS_OS_LINUX_SYSCALL64_getrandom)
#define HRSA_BLINDING_TEST_GETRANDOM_NUMBER HDEFAULTS_OS_LINUX_SYSCALL64_getrandom
#else
#define HRSA_BLINDING_TEST_GETRANDOM_NUMBER HDEFAULTS_OS_FREEBSD_SYSCALL_getrandom
#endif
#else
#define HRSA_BLINDING_TEST_RNG_INJECTION 0
#endif

#if HRSA_BLINDING_TEST_RNG_INJECTION
enum
{
    HRSA_BLINDING_TEST_RNG_PASS = 0,
    HRSA_BLINDING_TEST_RNG_FAIL = 1,
    HRSA_BLINDING_TEST_RNG_ZERO = 2
};

static const hdefaults_api_table_t *g_hrsa_blinding_saved_api_table=NULL;
static int g_hrsa_blinding_rng_mode=HRSA_BLINDING_TEST_RNG_PASS;
static size_t g_hrsa_blinding_rng_calls=0;
static size_t g_hrsa_blinding_rng_bytes=0;
static uint32_t g_hrsa_blinding_rng_state=0x12345678U;

static intptr_t hrsa_blinding_test_usercall(uintptr_t number,...)
{
    va_list va;
    va_start(va,number);
    intptr_t ret_value=0;
    if(number==HRSA_BLINDING_TEST_GETRANDOM_NUMBER)
    {
        intptr_t *ret=(intptr_t *)va_arg(va,intptr_t *);
        void *buffer=va_arg(va,void *);
        size_t length=va_arg(va,size_t);
        unsigned int flags=va_arg(va,unsigned int);
        (void)flags;
        g_hrsa_blinding_rng_calls++;
        g_hrsa_blinding_rng_bytes+=length;
        if(g_hrsa_blinding_rng_mode==HRSA_BLINDING_TEST_RNG_FAIL)
        {
            if(ret!=NULL)
            {
                *ret=-1;
            }
        }
        else
        {
            uint8_t *bytes=(uint8_t *)buffer;
            if(bytes!=NULL)
            {
                for(size_t i=0; i<length; i++)
                {
                    if(g_hrsa_blinding_rng_mode==HRSA_BLINDING_TEST_RNG_ZERO)
                    {
                        bytes[i]=0;
                    }
                    else
                    {
                        g_hrsa_blinding_rng_state=g_hrsa_blinding_rng_state*1664525U+1013904223U;
                        bytes[i]=(uint8_t)((g_hrsa_blinding_rng_state>>24)&0xFFU);
                    }
                }
            }
            if(ret!=NULL)
            {
                *ret=(intptr_t)length;
            }
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_TICK)
    {
        hdefaults_tick_t *ret=(hdefaults_tick_t *)va_arg(va,hdefaults_tick_t *);
        if(ret!=NULL)
        {
            *ret=g_hrsa_blinding_saved_api_table->tick_get();
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_MALLOC)
    {
        void **ret=(void **)va_arg(va,void **);
        size_t nBytes=va_arg(va,size_t);
        void *usr=va_arg(va,void *);
        if(ret!=NULL)
        {
            *ret=g_hrsa_blinding_saved_api_table->mem_alloc(nBytes,usr);
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_FREE)
    {
        int *ret=(int *)va_arg(va,int *);
        void *ptr=va_arg(va,void *);
        void *usr=va_arg(va,void *);
        g_hrsa_blinding_saved_api_table->mem_free(ptr,usr);
        if(ret!=NULL)
        {
            *ret=0;
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_GLOCK)
    {
        int *ret=(int *)va_arg(va,int *);
        void *usr=va_arg(va,void *);
        g_hrsa_blinding_saved_api_table->mutex_lock(usr);
        if(ret!=NULL)
        {
            *ret=0;
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_GUNLOCK)
    {
        int *ret=(int *)va_arg(va,int *);
        void *usr=va_arg(va,void *);
        g_hrsa_blinding_saved_api_table->mutex_unlock(usr);
        if(ret!=NULL)
        {
            *ret=0;
        }
    }
    else if(number==HDEFAULTS_USERCALL_NUMBER_SYMBOL_FIND)
    {
        void **ret=(void **)va_arg(va,void **);
        const char *symbol_name=va_arg(va,const char *);
        if(ret!=NULL)
        {
            *ret=g_hrsa_blinding_saved_api_table->symbol_find(symbol_name);
        }
    }
    va_end(va);
    return ret_value;
}

static void hrsa_blinding_test_rng_install(int mode)
{
    static hdefaults_api_table_t table;
    g_hrsa_blinding_saved_api_table=hdefaults_get_api_table();
    table=*g_hrsa_blinding_saved_api_table;
    table.usercall=hrsa_blinding_test_usercall;
    hdefaults_set_api_table(&table);
    g_hrsa_blinding_rng_mode=mode;
    g_hrsa_blinding_rng_calls=0;
    g_hrsa_blinding_rng_bytes=0;
    g_hrsa_blinding_rng_state=0x12345678U;
}

static void hrsa_blinding_test_rng_restore(void)
{
    if(g_hrsa_blinding_saved_api_table!=NULL)
    {
        hdefaults_set_api_table(g_hrsa_blinding_saved_api_table);
        g_hrsa_blinding_saved_api_table=NULL;
    }
}
#endif

static bool hrsa_blinding_test_zero(const void *buffer,size_t length)
{
    const uint8_t *bytes=(const uint8_t *)buffer;
    for(size_t i=0; i<length; i++)
    {
        if(bytes[i]!=0)
        {
            return false;
        }
    }
    return true;
}

typedef struct
{
    uint8_t der[8192];
    size_t length;
    char label[HASN1_FILE_PEM_LABEL_MAX_LENGTH+1];
} hrsa_blinding_test_pem_block_t;

static bool hrsa_blinding_test_pem_callback(void *usr,hasn1_file_pem_event_t event,const char *label,const uint8_t *data,size_t length)
{
    hrsa_blinding_test_pem_block_t *current=(hrsa_blinding_test_pem_block_t *)usr;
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

typedef struct
{
    hrsa1024_public_key_t public_key;
    hrsa1024_private_key_t private_key;
    hrsa1024_private_key_crt_t private_key_crt;
} hrsa_blinding_test_key1024_t;

static bool hrsa_blinding_test_load_key1024(const uint8_t *pem,size_t pem_length,hrsa_blinding_test_key1024_t *out)
{
    if((pem==NULL) || (pem_length==0) || (out==NULL))
    {
        return false;
    }
    hasn1_file_pem_decode_context_t decoder;
    hrsa_blinding_test_pem_block_t block;
    memset(&block,0,sizeof(block));
    hasn1_file_pem_decode_init(&decoder,HASN1_FILE_PEM_MODE_PEM,hrsa_blinding_test_pem_callback,&block);
    if(!hasn1_file_pem_decode_update(&decoder,pem,pem_length) || !hasn1_file_pem_decode_finish(&decoder))
    {
        return false;
    }
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(block.der,block.length,block.label,&object,NULL,NULL))
    {
        return false;
    }
    if(object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY || object.data.pkey.algorithm_type!=HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
    {
        return false;
    }
    const hasn1_file_pem_rsa_private_key_t *key=&object.data.rsa_private_key;
    memset(out,0,sizeof(*out));
    hasn1_file_pem_slice_t value;
#define HRSA_BLINDING_TEST_LOAD_1024(dst,field) do { \
        if(!hasn1_file_pem_slice_value(&key->field,&value) || (value.length==0)) \
        { \
            return false; \
        } \
        huint1024_load_be(&(dst),value.data,value.length); \
    } while(0)
    HRSA_BLINDING_TEST_LOAD_1024(out->private_key_crt.n,modulus);
    HRSA_BLINDING_TEST_LOAD_1024(out->private_key_crt.e,public_exponent);
    HRSA_BLINDING_TEST_LOAD_1024(out->private_key_crt.d,private_exponent);
    HRSA_BLINDING_TEST_LOAD_1024(out->private_key_crt.p,prime1);
    HRSA_BLINDING_TEST_LOAD_1024(out->private_key_crt.q,prime2);
    HRSA_BLINDING_TEST_LOAD_1024(out->private_key_crt.dp,exponent1);
    HRSA_BLINDING_TEST_LOAD_1024(out->private_key_crt.dq,exponent2);
    HRSA_BLINDING_TEST_LOAD_1024(out->private_key_crt.qinv,coefficient);
#undef HRSA_BLINDING_TEST_LOAD_1024
    out->public_key.n=out->private_key_crt.n;
    out->public_key.e=out->private_key_crt.e;
    out->private_key.n=out->private_key_crt.n;
    out->private_key.d=out->private_key_crt.d;
    return hrsa1024_public_key_is_ok(&out->public_key)
           && hrsa1024_private_key_is_ok(&out->private_key)
           && hrsa1024_private_key_crt_is_ok(&out->private_key_crt);
}

struct hrsa_blinding_test_aligned_t
{
    std::vector<uint8_t> buffer;
    uint8_t *ptr;
    size_t size;
    hrsa_blinding_test_aligned_t():ptr(NULL),size(0)
    {
    }
    bool init(size_t needed,size_t align)
    {
        if((needed==0) || (align==0))
        {
            return false;
        }
        buffer.assign(needed+align+1,0);
        uintptr_t base=(uintptr_t)buffer.data();
        size_t mis=base%align;
        size_t pad=(mis==0)?0:(align-mis);
        ptr=&buffer[pad];
        size=needed;
        return true;
    }
};

typedef struct
{
    hrsa_blinding_test_aligned_t public_storage;
    hrsa_blinding_test_aligned_t private_storage;
    hrsa_blinding_test_aligned_t crt_storage;
    hrsa_blinding_test_aligned_t ctx_storage;
    hrsa_blinding_test_aligned_t crt_ctx_storage;
    hrsa_public_key_t *public_key;
    hrsa_private_key_t *private_key;
    hrsa_private_key_crt_t *crt_key;
    hrsa_context_t *ctx;
    hrsa_crt_context_t *crt_ctx;
} hrsa_blinding_test_dynamic1024_t;

static bool hrsa_blinding_test_fixed_field_bytes(const hrsa1024_private_key_crt_t *crt,size_t field,uint8_t *out)
{
    if((crt==NULL) || (out==NULL))
    {
        return false;
    }
    switch(field)
    {
    case 0: huint1024_store_be((huint1024_t *)(void *)&crt->n,out,sizeof(crt->n)); break;
    case 1: huint1024_store_be((huint1024_t *)(void *)&crt->e,out,sizeof(crt->e)); break;
    case 2: huint1024_store_be((huint1024_t *)(void *)&crt->d,out,sizeof(crt->d)); break;
    case 3: huint1024_store_be((huint1024_t *)(void *)&crt->p,out,sizeof(crt->p)); break;
    case 4: huint1024_store_be((huint1024_t *)(void *)&crt->q,out,sizeof(crt->q)); break;
    case 5: huint1024_store_be((huint1024_t *)(void *)&crt->dp,out,sizeof(crt->dp)); break;
    case 6: huint1024_store_be((huint1024_t *)(void *)&crt->dq,out,sizeof(crt->dq)); break;
    case 7: huint1024_store_be((huint1024_t *)(void *)&crt->qinv,out,sizeof(crt->qinv)); break;
    default: return false;
    }
    return true;
}

static bool hrsa_blinding_test_dynamic1024_init(const hrsa1024_private_key_crt_t *fixed_crt,hrsa_blinding_test_dynamic1024_t *dyn)
{
    size_t bits=1024;
    size_t align=alignof(std::max_align_t);
    if(!dyn->public_storage.init(hrsa_public_key_size(bits),align)
            || !dyn->private_storage.init(hrsa_private_key_size(bits),align)
            || !dyn->crt_storage.init(hrsa_private_key_crt_size(bits),align)
            || !dyn->ctx_storage.init(hrsa_context_size(bits),align)
            || !dyn->crt_ctx_storage.init(hrsa_crt_context_size_for_bits(bits),hrsa_crt_context_alignment()))
    {
        return false;
    }
    dyn->public_key=hrsa_public_key_init(dyn->public_storage.ptr,dyn->public_storage.size,bits);
    dyn->private_key=hrsa_private_key_init(dyn->private_storage.ptr,dyn->private_storage.size,bits);
    dyn->crt_key=hrsa_private_key_crt_init(dyn->crt_storage.ptr,dyn->crt_storage.size,bits);
    dyn->ctx=hrsa_context_init(dyn->ctx_storage.ptr,dyn->ctx_storage.size,bits);
    dyn->crt_ctx=hrsa_crt_context_init_for_bits(dyn->crt_ctx_storage.ptr,dyn->crt_ctx_storage.size,bits);
    if((dyn->public_key==NULL) || (dyn->private_key==NULL) || (dyn->crt_key==NULL)
            || (dyn->ctx==NULL) || (dyn->crt_ctx==NULL))
    {
        return false;
    }
    uint8_t bytes[128];
    if(!hrsa_blinding_test_fixed_field_bytes(fixed_crt,0,bytes))
    {
        return false;
    }
    hrsa_public_key_load_n(dyn->public_key,bytes,sizeof(bytes));
    hrsa_private_key_load_n(dyn->private_key,bytes,sizeof(bytes));
    hrsa_private_key_crt_load_n(dyn->crt_key,bytes,sizeof(bytes));
    if(!hrsa_blinding_test_fixed_field_bytes(fixed_crt,1,bytes))
    {
        return false;
    }
    hrsa_public_key_load_e(dyn->public_key,bytes,sizeof(bytes));
    hrsa_private_key_crt_load_e(dyn->crt_key,bytes,sizeof(bytes));
    if(!hrsa_blinding_test_fixed_field_bytes(fixed_crt,2,bytes))
    {
        return false;
    }
    hrsa_private_key_load_d(dyn->private_key,bytes,sizeof(bytes));
    hrsa_private_key_crt_load_d(dyn->crt_key,bytes,sizeof(bytes));
    for(size_t field=3; field<=7; field++)
    {
        if(!hrsa_blinding_test_fixed_field_bytes(fixed_crt,field,bytes))
        {
            return false;
        }
        switch(field)
        {
        case 3: hrsa_private_key_crt_load_p(dyn->crt_key,bytes,sizeof(bytes)); break;
        case 4: hrsa_private_key_crt_load_q(dyn->crt_key,bytes,sizeof(bytes)); break;
        case 5: hrsa_private_key_crt_load_dp(dyn->crt_key,bytes,sizeof(bytes)); break;
        case 6: hrsa_private_key_crt_load_dq(dyn->crt_key,bytes,sizeof(bytes)); break;
        case 7: hrsa_private_key_crt_load_qinv(dyn->crt_key,bytes,sizeof(bytes)); break;
        default: break;
        }
    }
    return hrsa_public_key_is_ok(dyn->public_key) && hrsa_private_key_is_ok(dyn->private_key)
           && hrsa_private_key_crt_is_ok(dyn->crt_key);
}

static bool hrsa_blinding_test_crt_ctx_init(size_t bits,hrsa_blinding_test_aligned_t *storage,hrsa_crt_context_t **ctx)
{
    size_t size=hrsa_crt_context_size_for_bits(bits);
    size_t align=hrsa_crt_context_alignment();
    if(!storage->init(size,align))
    {
        return false;
    }
    *ctx=hrsa_crt_context_init_for_bits(storage->ptr,storage->size,bits);
    return *ctx!=NULL;
}

static bool hrsa_blinding_test_fixed_ctx_cleared(const hrsa1024_context_t *ctx)
{
    return hrsa_blinding_test_zero(&ctx->state,sizeof(ctx->state));
}

static bool hrsa_blinding_test_operations(const hrsa_blinding_test_key1024_t *key)
{
    bool ok=true;
    hrsa_blinding_test_dynamic1024_t dyn;
    if(!hrsa_blinding_test_dynamic1024_init(&key->private_key_crt,&dyn))
    {
        printf("hrsa blinding: dynamic init failed!\r\n");
        return false;
    }
    hrsa_blinding_test_aligned_t crt_storage;
    hrsa_crt_context_t *fixed_crt_ctx=NULL;
    if(!hrsa_blinding_test_crt_ctx_init(1024,&crt_storage,&fixed_crt_ctx))
    {
        printf("hrsa blinding: fixed crt ctx init failed!\r\n");
        return false;
    }
    hrsa1024_data_block_t block={0};
    static const uint8_t message[]="RSA blinding deterministic block";
    if(!hpkcs1_padding(block,sizeof(block),message,sizeof(message)-1,HPKCS1_BT_TYPE_1))
    {
        printf("hrsa blinding: pkcs1 padding failed!\r\n");
        return false;
    }
    hrsa1024_context_t fixed_ctx;
    memset(&fixed_ctx,0xA5,sizeof(fixed_ctx));
    hrsa1024_cipher_message_t out_fixed={0},out_dyn={0},out_fixed_crt={0},out_dyn_crt={0};
    hrsa1024_cipher_message_t out_legacy={0},out_scratch={0};
    bool op_ok=true;
    op_ok=op_ok && hrsa1024_encipher(&fixed_ctx,out_fixed,block,&key->private_key);
    op_ok=op_ok && hrsa_encipher(dyn.ctx,out_dyn,block,dyn.private_key);
    op_ok=op_ok && hrsa1024_encipher_crt(fixed_crt_ctx,out_fixed_crt,block,&key->private_key_crt);
    op_ok=op_ok && hrsa_encipher_crt(dyn.crt_ctx,out_dyn_crt,block,dyn.crt_key);
    op_ok=op_ok && hrsa1024_encipher_crt_legacy(&fixed_ctx,out_legacy,block,&key->private_key_crt);
    hrsa_blinding_test_aligned_t scratch_storage;
    size_t scratch_size=hrsa_crt_context_size_for_bits(1024);
    size_t scratch_align=hrsa_crt_context_alignment();
    op_ok=op_ok && scratch_storage.init(scratch_size,scratch_align);
    if(op_ok)
    {
        op_ok=hrsa1024_encipher_crt_legacy_with_scratch(scratch_storage.ptr,scratch_storage.size,out_scratch,block,&key->private_key_crt);
    }
    ok=ok && op_ok;
    if(!op_ok)
    {
        printf("hrsa blinding: private operation failed!\r\n");
        return false;
    }
    ok=ok && (memcmp(out_fixed,out_dyn,sizeof(out_fixed))==0)
         && (memcmp(out_fixed,out_fixed_crt,sizeof(out_fixed))==0)
         && (memcmp(out_fixed,out_dyn_crt,sizeof(out_fixed))==0)
         && (memcmp(out_fixed,out_legacy,sizeof(out_fixed))==0)
         && (memcmp(out_fixed,out_scratch,sizeof(out_fixed))==0);
    ok=ok && hrsa_blinding_test_zero(scratch_storage.ptr,scratch_storage.size);

    /* 重复确定性签名结果应一致。 */
    for(int i=0; i<2; i++)
    {
        hrsa1024_cipher_message_t repeat={0};
        ok=ok && hrsa1024_encipher(&fixed_ctx,repeat,block,&key->private_key)
             && (memcmp(repeat,out_fixed,sizeof(repeat))==0);
        memset(repeat,0,sizeof(repeat));
        ok=ok && hrsa_encipher(dyn.ctx,repeat,block,dyn.private_key)
             && (memcmp(repeat,out_fixed,sizeof(repeat))==0);
        memset(repeat,0,sizeof(repeat));
        ok=ok && hrsa1024_encipher_crt(fixed_crt_ctx,repeat,block,&key->private_key_crt)
             && (memcmp(repeat,out_fixed,sizeof(repeat))==0);
    }

    /* 公钥恢复与结果校验。 */
    hrsa1024_data_block_t recovered_fixed={0},recovered_dyn={0};
    ok=ok && hrsa1024_decipher(&fixed_ctx,recovered_fixed,out_fixed,&key->public_key)
         && (memcmp(recovered_fixed,block,sizeof(block))==0);
    hrsa1024_cipher_message_t out_fixed_copy={0};
    memcpy(out_fixed_copy,out_fixed,sizeof(out_fixed));
    ok=ok && hrsa_decipher(dyn.ctx,recovered_dyn,out_fixed_copy,dyn.public_key)
         && (memcmp(recovered_dyn,block,sizeof(block))==0);

    /* 参数非法与CRT篡改失败不写输出、错误不泄露。 */
    {
        hrsa1024_cipher_message_t sentinel={0};
        memset(sentinel,0x5A,sizeof(sentinel));
        hrsa1024_cipher_message_t unchanged={0};
        memset(unchanged,0x5A,sizeof(unchanged));
        ok=ok && !hrsa1024_encipher(NULL,sentinel,block,&key->private_key)
             && (memcmp(sentinel,unchanged,sizeof(sentinel))==0);
        ok=ok && !hrsa1024_encipher(&fixed_ctx,sentinel,block,NULL)
             && (memcmp(sentinel,unchanged,sizeof(sentinel))==0);
        ok=ok && !hrsa_encipher(dyn.ctx,sentinel,block,NULL)
             && (memcmp(sentinel,unchanged,sizeof(sentinel))==0);
        uint8_t p_bytes[128];
        ok=ok && hrsa_blinding_test_fixed_field_bytes(&key->private_key_crt,3,p_bytes);
        p_bytes[sizeof(p_bytes)-1]^=1;
        hrsa_private_key_crt_load_p(dyn.crt_key,p_bytes,sizeof(p_bytes));
        ok=ok && !hrsa_private_key_crt_is_ok(dyn.crt_key);
        ok=ok && !hrsa_encipher_crt(dyn.crt_ctx,sentinel,block,dyn.crt_key)
             && (memcmp(sentinel,unchanged,sizeof(sentinel))==0);
        ok=ok && hrsa_blinding_test_fixed_field_bytes(&key->private_key_crt,3,p_bytes);
        hrsa_private_key_crt_load_p(dyn.crt_key,p_bytes,sizeof(p_bytes));
        ok=ok && hrsa_private_key_crt_is_ok(dyn.crt_key);
    }

#if HRSA_BLINDING_TEST_RNG_INJECTION
    bool injected_ok=true;
    size_t calls=0;
    /* 启用宏时应请求随机数；禁用宏时不得调用随机源。 */
    memset(out_fixed,0,sizeof(out_fixed));
    hrsa_blinding_test_rng_install(HRSA_BLINDING_TEST_RNG_PASS);
    bool rng_fixed_ok=hrsa1024_encipher(&fixed_ctx,out_fixed,block,&key->private_key);
    calls=g_hrsa_blinding_rng_calls;
    hrsa_blinding_test_rng_restore();
    injected_ok=injected_ok && rng_fixed_ok && ((calls>0)==(HRSA_BLINDING!=0));

    memset(out_dyn,0,sizeof(out_dyn));
    hrsa_blinding_test_rng_install(HRSA_BLINDING_TEST_RNG_PASS);
    bool rng_dyn_ok=hrsa_encipher(dyn.ctx,out_dyn,block,dyn.private_key);
    calls=g_hrsa_blinding_rng_calls;
    hrsa_blinding_test_rng_restore();
    injected_ok=injected_ok && rng_dyn_ok && (memcmp(out_dyn,out_fixed,sizeof(out_fixed))==0)
                && ((calls>0)==(HRSA_BLINDING!=0));

    memset(out_fixed_crt,0,sizeof(out_fixed_crt));
    hrsa_blinding_test_rng_install(HRSA_BLINDING_TEST_RNG_PASS);
    bool rng_crt_ok=hrsa1024_encipher_crt(fixed_crt_ctx,out_fixed_crt,block,&key->private_key_crt);
    calls=g_hrsa_blinding_rng_calls;
    hrsa_blinding_test_rng_restore();
    injected_ok=injected_ok && rng_crt_ok && (memcmp(out_fixed_crt,out_fixed,sizeof(out_fixed))==0)
                && ((calls>0)==(HRSA_BLINDING!=0));

    memset(out_dyn_crt,0,sizeof(out_dyn_crt));
    hrsa_blinding_test_rng_install(HRSA_BLINDING_TEST_RNG_PASS);
    bool rng_dyn_crt_ok=hrsa_encipher_crt(dyn.crt_ctx,out_dyn_crt,block,dyn.crt_key);
    calls=g_hrsa_blinding_rng_calls;
    hrsa_blinding_test_rng_restore();
    injected_ok=injected_ok && rng_dyn_crt_ok && (memcmp(out_dyn_crt,out_fixed,sizeof(out_fixed))==0)
                && ((calls>0)==(HRSA_BLINDING!=0));

    /* 随机源失败：启用宏时必须失败且不修改输出/清零上下文；禁用宏时未盲化路径应成功。 */
    hrsa1024_cipher_message_t sentinel={0};
    memset(sentinel,0x5A,sizeof(sentinel));
    hrsa1024_cipher_message_t unchanged={0};
    memset(unchanged,0x5A,sizeof(unchanged));
    memset(&fixed_ctx,0xA5,sizeof(fixed_ctx));
    hrsa_blinding_test_rng_install(HRSA_BLINDING_TEST_RNG_FAIL);
    bool fail_fixed=hrsa1024_encipher(&fixed_ctx,sentinel,block,&key->private_key);
    hrsa_blinding_test_rng_restore();
    if(HRSA_BLINDING)
    {
        injected_ok=injected_ok && !fail_fixed && (memcmp(sentinel,unchanged,sizeof(sentinel))==0)
                    && hrsa_blinding_test_fixed_ctx_cleared(&fixed_ctx);
    }
    else
    {
        injected_ok=injected_ok && fail_fixed && (memcmp(sentinel,out_fixed,sizeof(out_fixed))==0);
    }

    memset(sentinel,0x5A,sizeof(sentinel));
    hrsa_blinding_test_rng_install(HRSA_BLINDING_TEST_RNG_FAIL);
    bool fail_dyn=hrsa_encipher(dyn.ctx,sentinel,block,dyn.private_key);
    hrsa_blinding_test_rng_restore();
    if(HRSA_BLINDING)
    {
        injected_ok=injected_ok && !fail_dyn && (memcmp(sentinel,unchanged,sizeof(sentinel))==0);
    }
    else
    {
        injected_ok=injected_ok && fail_dyn && (memcmp(sentinel,out_fixed,sizeof(out_fixed))==0);
    }

    memset(sentinel,0x5A,sizeof(sentinel));
    hrsa_blinding_test_rng_install(HRSA_BLINDING_TEST_RNG_FAIL);
    bool fail_fixed_crt=hrsa1024_encipher_crt(fixed_crt_ctx,sentinel,block,&key->private_key_crt);
    hrsa_blinding_test_rng_restore();
    if(HRSA_BLINDING)
    {
        injected_ok=injected_ok && !fail_fixed_crt && (memcmp(sentinel,unchanged,sizeof(sentinel))==0);
    }
    else
    {
        injected_ok=injected_ok && fail_fixed_crt && (memcmp(sentinel,out_fixed,sizeof(out_fixed))==0);
    }

    memset(sentinel,0x5A,sizeof(sentinel));
    hrsa_blinding_test_rng_install(HRSA_BLINDING_TEST_RNG_FAIL);
    bool fail_dyn_crt=hrsa_encipher_crt(dyn.crt_ctx,sentinel,block,dyn.crt_key);
    hrsa_blinding_test_rng_restore();
    if(HRSA_BLINDING)
    {
        injected_ok=injected_ok && !fail_dyn_crt && (memcmp(sentinel,unchanged,sizeof(sentinel))==0);
    }
    else
    {
        injected_ok=injected_ok && fail_dyn_crt && (memcmp(sentinel,out_fixed,sizeof(out_fixed))==0);
    }

    /* 随机源始终返回0：启用宏时无法取得合法盲化因子必须失败。 */
    memset(sentinel,0x5A,sizeof(sentinel));
    hrsa_blinding_test_rng_install(HRSA_BLINDING_TEST_RNG_ZERO);
    bool zero_fixed=hrsa1024_encipher(&fixed_ctx,sentinel,block,&key->private_key);
    hrsa_blinding_test_rng_restore();
    if(HRSA_BLINDING)
    {
        injected_ok=injected_ok && !zero_fixed && (memcmp(sentinel,unchanged,sizeof(sentinel))==0);
    }
    else
    {
        injected_ok=injected_ok && zero_fixed && (memcmp(sentinel,out_fixed,sizeof(out_fixed))==0);
    }
    memset(sentinel,0x5A,sizeof(sentinel));
    hrsa_blinding_test_rng_install(HRSA_BLINDING_TEST_RNG_ZERO);
    bool zero_fixed_crt=hrsa1024_encipher_crt(fixed_crt_ctx,sentinel,block,&key->private_key_crt);
    hrsa_blinding_test_rng_restore();
    if(HRSA_BLINDING)
    {
        injected_ok=injected_ok && !zero_fixed_crt && (memcmp(sentinel,unchanged,sizeof(sentinel))==0);
    }
    else
    {
        injected_ok=injected_ok && zero_fixed_crt && (memcmp(sentinel,out_fixed,sizeof(out_fixed))==0);
    }
    memset(sentinel,0x5A,sizeof(sentinel));
    hrsa_blinding_test_rng_install(HRSA_BLINDING_TEST_RNG_ZERO);
    bool zero_dyn_crt=hrsa_encipher_crt(dyn.crt_ctx,sentinel,block,dyn.crt_key);
    hrsa_blinding_test_rng_restore();
    if(HRSA_BLINDING)
    {
        injected_ok=injected_ok && !zero_dyn_crt && (memcmp(sentinel,unchanged,sizeof(sentinel))==0);
    }
    else
    {
        injected_ok=injected_ok && zero_dyn_crt && (memcmp(sentinel,out_fixed,sizeof(out_fixed))==0);
    }

    /* 恢复后再次运算应得到正确结果。 */
    hrsa1024_cipher_message_t recovered_output={0};
    injected_ok=injected_ok && hrsa1024_encipher(&fixed_ctx,recovered_output,block,&key->private_key)
                && (memcmp(recovered_output,out_fixed,sizeof(out_fixed))==0);
    ok=ok && injected_ok;
    if(!injected_ok)
    {
        printf("hrsa blinding: rng injection test failed!\r\n");
    }
#endif

    hrsa_crt_context_deinit(fixed_crt_ctx);
    hrsa_crt_context_deinit(dyn.crt_ctx);
    printf("hrsa blinding: operations %s (HRSA_BLINDING=%d)\r\n",ok?"ok":"failed",HRSA_BLINDING);
    return ok;
}

static bool hrsa_blinding_test_high_level(const hrsa_blinding_test_key1024_t *key)
{
    bool ok=true;
    hrsa_key_t raw_key;
    memset(&raw_key,0,sizeof(raw_key));
    uint8_t buf[128];
    if(!hrsa_blinding_test_fixed_field_bytes(&key->private_key_crt,0,buf))
    {
        return false;
    }
    memcpy(raw_key.n,buf,sizeof(buf));
    raw_key.n_length=sizeof(buf);
    if(!hrsa_blinding_test_fixed_field_bytes(&key->private_key_crt,1,buf))
    {
        return false;
    }
    size_t e_offset=0;
    while((e_offset<sizeof(buf)) && (buf[e_offset]==0))
    {
        e_offset++;
    }
    size_t e_length=sizeof(buf)-e_offset;
    memcpy(raw_key.e,&buf[e_offset],e_length);
    raw_key.e_length=e_length;
    if(!hrsa_blinding_test_fixed_field_bytes(&key->private_key_crt,2,buf))
    {
        return false;
    }
    memcpy(raw_key.d,buf,sizeof(buf));
    raw_key.d_length=sizeof(buf);
    for(size_t field=3; field<=7; field++)
    {
        if(!hrsa_blinding_test_fixed_field_bytes(&key->private_key_crt,field,buf))
        {
            return false;
        }
        switch(field)
        {
        case 3: memcpy(raw_key.p,buf,sizeof(buf)); raw_key.p_length=sizeof(buf); break;
        case 4: memcpy(raw_key.q,buf,sizeof(buf)); raw_key.q_length=sizeof(buf); break;
        case 5: memcpy(raw_key.dp,buf,sizeof(buf)); raw_key.dp_length=sizeof(buf); break;
        case 6: memcpy(raw_key.dq,buf,sizeof(buf)); raw_key.dq_length=sizeof(buf); break;
        case 7: memcpy(raw_key.qinv,buf,sizeof(buf)); raw_key.qinv_length=sizeof(buf); break;
        default: break;
        }
    }
    if(!hrsa_key_private_is_ok(&raw_key))
    {
        printf("hrsa blinding: raw key build failed!\r\n");
        return false;
    }

    /* PSS：指定盐签名可确定性重复，随机盐签名可验证。 */
    static hpss_context_t pss_ctx;
    uint8_t salt[32];
    for(size_t i=0; i<sizeof(salt); i++)
    {
        salt[i]=(uint8_t)(i*7+1);
    }
    static const uint8_t pss_message[]="RSA blinding PSS message";
    uint8_t signature[128];
    size_t signature_length=sizeof(signature);
    memset(signature,0x5A,sizeof(signature));
    bool pss_ok=hpss_sign_with_salt(&pss_ctx,HPSS_HASH_SHA256,pss_message,sizeof(pss_message)-1,&raw_key,salt,sizeof(salt),signature,&signature_length)
                && (signature_length==sizeof(signature))
                && hpss_verify(&pss_ctx,HPSS_HASH_SHA256,pss_message,sizeof(pss_message)-1,&raw_key,signature,signature_length);
    uint8_t signature2[128];
    size_t signature2_length=sizeof(signature2);
    pss_ok=pss_ok && hpss_sign_with_salt(&pss_ctx,HPSS_HASH_SHA256,pss_message,sizeof(pss_message)-1,&raw_key,salt,sizeof(salt),signature2,&signature2_length)
           && (memcmp(signature,signature2,sizeof(signature))==0);
    uint8_t random_sig1[128],random_sig2[128];
    size_t random_len1=sizeof(random_sig1),random_len2=sizeof(random_sig2);
    pss_ok=pss_ok && hpss_sign(&pss_ctx,HPSS_HASH_SHA256,pss_message,sizeof(pss_message)-1,&raw_key,random_sig1,&random_len1)
           && hpss_verify(&pss_ctx,HPSS_HASH_SHA256,pss_message,sizeof(pss_message)-1,&raw_key,random_sig1,random_len1)
           && hpss_sign(&pss_ctx,HPSS_HASH_SHA256,pss_message,sizeof(pss_message)-1,&raw_key,random_sig2,&random_len2)
           && hpss_verify(&pss_ctx,HPSS_HASH_SHA256,pss_message,sizeof(pss_message)-1,&raw_key,random_sig2,random_len2);
    ok=ok && pss_ok;
    if(!pss_ok)
    {
        printf("hrsa blinding: PSS sign/verify failed!\r\n");
    }

    /* OAEP：用固定种子生成密文并解密。 */
    static hrsa_oaep_context_t oaep_ctx;
    uint8_t seed[32];
    for(size_t i=0; i<sizeof(seed); i++)
    {
        seed[i]=(uint8_t)(i*11+3);
    }
    static const uint8_t oaep_message[]="RSA blinding OAEP message";
    uint8_t cipher[128],plain[128];
    size_t cipher_length=sizeof(cipher),plain_length=sizeof(plain);
    bool oaep_ok=hrsa_oaep_encrypt_with_seed(&oaep_ctx,HRSA_OAEP_HASH_SHA256,NULL,0,oaep_message,sizeof(oaep_message)-1,&raw_key,seed,sizeof(seed),cipher,&cipher_length)
                 && (cipher_length==sizeof(cipher))
                 && hrsa_oaep_decrypt(&oaep_ctx,HRSA_OAEP_HASH_SHA256,NULL,0,cipher,cipher_length,&raw_key,plain,&plain_length)
                 && (plain_length==sizeof(oaep_message)-1)
                 && (memcmp(plain,oaep_message,plain_length)==0);
    ok=ok && oaep_ok;
    if(!oaep_ok)
    {
        printf("hrsa blinding: OAEP decrypt failed!\r\n");
    }

    /* RSASVE：封装并解封装。 */
    static hrsa_kem_context_t kem_ctx;
    uint8_t kem_cipher[128],kem_secret[128],kem_plain[128];
    size_t kem_cipher_length=sizeof(kem_cipher),kem_secret_length=sizeof(kem_secret),kem_plain_length=sizeof(kem_plain);
    bool kem_ok=hrsa_kem_encapsulate(&kem_ctx,&raw_key,kem_cipher,&kem_cipher_length,kem_secret,&kem_secret_length)
                && (kem_cipher_length==sizeof(kem_cipher))
                && (kem_secret_length==sizeof(kem_secret))
                && hrsa_kem_decapsulate(&kem_ctx,&raw_key,kem_cipher,kem_cipher_length,kem_plain,&kem_plain_length)
                && (kem_plain_length==sizeof(kem_plain))
                && (memcmp(kem_secret,kem_plain,sizeof(kem_secret))==0);
    ok=ok && kem_ok;
    if(!kem_ok)
    {
        printf("hrsa blinding: RSASVE decapsulate failed!\r\n");
    }

#if HRSA_BLINDING_TEST_RNG_INJECTION
    if(HRSA_BLINDING)
    {
        /* 随机源失败时，需要私钥运算的路径必须失败并清零输出。 */
        memset(plain,0x5A,sizeof(plain));
        plain_length=sizeof(plain);
        hrsa_blinding_test_rng_install(HRSA_BLINDING_TEST_RNG_FAIL);
        bool oaep_fail=hrsa_oaep_decrypt(&oaep_ctx,HRSA_OAEP_HASH_SHA256,NULL,0,cipher,cipher_length,&raw_key,plain,&plain_length);
        hrsa_blinding_test_rng_restore();
        if(oaep_fail || plain_length!=0 || !hrsa_blinding_test_zero(plain,sizeof(plain)))
        {
            printf("hrsa blinding: OAEP rng failure not cleared!\r\n");
            ok=false;
        }
        memset(signature,0x5A,sizeof(signature));
        signature_length=sizeof(signature);
        hrsa_blinding_test_rng_install(HRSA_BLINDING_TEST_RNG_FAIL);
        bool pss_fail=hpss_sign_with_salt(&pss_ctx,HPSS_HASH_SHA256,pss_message,sizeof(pss_message)-1,&raw_key,salt,sizeof(salt),signature,&signature_length);
        hrsa_blinding_test_rng_restore();
        if(pss_fail || signature_length!=0 || !hrsa_blinding_test_zero(signature,sizeof(signature)))
        {
            printf("hrsa blinding: PSS rng failure not cleared!\r\n");
            ok=false;
        }
        memset(kem_plain,0x5A,sizeof(kem_plain));
        kem_plain_length=sizeof(kem_plain);
        hrsa_blinding_test_rng_install(HRSA_BLINDING_TEST_RNG_FAIL);
        bool kem_fail=hrsa_kem_decapsulate(&kem_ctx,&raw_key,kem_cipher,kem_cipher_length,kem_plain,&kem_plain_length);
        hrsa_blinding_test_rng_restore();
        if(kem_fail || kem_plain_length!=0 || !hrsa_blinding_test_zero(kem_plain,sizeof(kem_plain)))
        {
            printf("hrsa blinding: RSASVE rng failure not cleared!\r\n");
            ok=false;
        }
    }
    else
    {
        /* 禁用盲化时，上述私钥路径不依赖随机源（PSS指定盐/OAEP解密/RSASVE解封装）。 */
        hrsa_blinding_test_rng_install(HRSA_BLINDING_TEST_RNG_FAIL);
        plain_length=sizeof(plain);
        bool oaep_disabled=hrsa_oaep_decrypt(&oaep_ctx,HRSA_OAEP_HASH_SHA256,NULL,0,cipher,cipher_length,&raw_key,plain,&plain_length)
                           && (plain_length==sizeof(oaep_message)-1)
                           && (memcmp(plain,oaep_message,plain_length)==0);
        signature_length=sizeof(signature);
        bool pss_disabled=hpss_sign_with_salt(&pss_ctx,HPSS_HASH_SHA256,pss_message,sizeof(pss_message)-1,&raw_key,salt,sizeof(salt),signature,&signature_length)
                          && (signature_length==sizeof(signature));
        kem_plain_length=sizeof(kem_plain);
        bool kem_disabled=hrsa_kem_decapsulate(&kem_ctx,&raw_key,kem_cipher,kem_cipher_length,kem_plain,&kem_plain_length)
                          && (kem_plain_length==sizeof(kem_plain))
                          && (memcmp(kem_secret,kem_plain,sizeof(kem_secret))==0);
        hrsa_blinding_test_rng_restore();
        if(!oaep_disabled || !pss_disabled || !kem_disabled)
        {
            printf("hrsa blinding: disabled path unexpectedly used rng!\r\n");
            ok=false;
        }
    }
#endif
    printf("hrsa blinding: high level %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hrsa_blinding_test_small_and_boundary(void)
{
    bool ok=true;
    size_t bits=1024;
    size_t align=alignof(std::max_align_t);
    hrsa_blinding_test_aligned_t priv_storage,ctx_storage,pub_storage,crt_storage,crt_ctx_storage;
    ok=ok && priv_storage.init(hrsa_private_key_size(bits),align)
         && ctx_storage.init(hrsa_context_size(bits),align)
         && pub_storage.init(hrsa_public_key_size(bits),align)
         && crt_storage.init(hrsa_private_key_crt_size(bits),align)
         && crt_ctx_storage.init(hrsa_crt_context_size_for_bits(bits),hrsa_crt_context_alignment());
    if(!ok)
    {
        return false;
    }
    hrsa_private_key_t *priv=hrsa_private_key_init(priv_storage.ptr,priv_storage.size,bits);
    hrsa_context_t *ctx=hrsa_context_init(ctx_storage.ptr,ctx_storage.size,bits);
    hrsa_public_key_t *pub=hrsa_public_key_init(pub_storage.ptr,pub_storage.size,bits);
    hrsa_private_key_crt_t *crt=hrsa_private_key_crt_init(crt_storage.ptr,crt_storage.size,bits);
    hrsa_crt_context_t *crt_ctx=hrsa_crt_context_init_for_bits(crt_ctx_storage.ptr,crt_ctx_storage.size,bits);
    ok=ok && (priv!=NULL) && (ctx!=NULL) && (pub!=NULL) && (crt!=NULL) && (crt_ctx!=NULL);
    if(!ok)
    {
        return false;
    }

    /* 小模数（含奇数/偶数模数）边界：n=15、10、6；覆盖d=3/5与输入0、1、>=n。 */
    struct small_case
    {
        uint8_t n,p,q,e,d,dp,dq,qinv;
        const uint8_t *input;
        size_t input_length;
        uint8_t expected;
        bool test_crt;
    };
    static const uint8_t in7[]={7};
    static const uint8_t in0[]={0};
    static const uint8_t in14[]={14};
    static const uint8_t in20[]={20};
    static const uint8_t in5[]={5};
    static const small_case cases[]=
    {
        {15,3,5,7,3,1,3,2,in7,sizeof(in7),13,true},
        {15,3,5,7,3,1,3,2,in0,sizeof(in0),0,true},
        {15,3,5,7,3,1,3,2,in14,sizeof(in14),14,true},
        {15,3,5,7,3,1,3,2,in20,sizeof(in20),5,true},
        {10,2,5,3,3,0,0,0,in7,sizeof(in7),3,false},
        {6,2,3,5,5,0,0,0,in5,sizeof(in5),5,false}
    };
    for(size_t i=0; i<sizeof(cases)/sizeof(cases[0]); i++)
    {
        const small_case *c=&cases[i];
        uint8_t one_byte[1];
        one_byte[0]=c->n; hrsa_private_key_load_n(priv,one_byte,1);
        one_byte[0]=c->d; hrsa_private_key_load_d(priv,one_byte,1);
        one_byte[0]=c->n; hrsa_public_key_load_n(pub,one_byte,1);
        one_byte[0]=c->e; hrsa_public_key_load_e(pub,one_byte,1);
        if(c->test_crt)
        {
            one_byte[0]=c->n; hrsa_private_key_crt_load_n(crt,one_byte,1);
            one_byte[0]=c->e; hrsa_private_key_crt_load_e(crt,one_byte,1);
            one_byte[0]=c->d; hrsa_private_key_crt_load_d(crt,one_byte,1);
            one_byte[0]=c->p; hrsa_private_key_crt_load_p(crt,one_byte,1);
            one_byte[0]=c->q; hrsa_private_key_crt_load_q(crt,one_byte,1);
            one_byte[0]=c->dp; hrsa_private_key_crt_load_dp(crt,one_byte,1);
            one_byte[0]=c->dq; hrsa_private_key_crt_load_dq(crt,one_byte,1);
            one_byte[0]=c->qinv; hrsa_private_key_crt_load_qinv(crt,one_byte,1);
        }
        uint8_t input[128],out[128];
        memset(input,0,sizeof(input));
        memcpy(&input[sizeof(input)-c->input_length],c->input,c->input_length);
        memset(out,0,sizeof(out));
        bool enc_ok=hrsa_encipher(ctx,out,input,priv) && (out[127]==c->expected);
        bool crt_ok=!c->test_crt;
        if(c->test_crt)
        {
            memset(out,0,sizeof(out));
            crt_ok=hrsa_encipher_crt(crt_ctx,out,input,crt) && (out[127]==c->expected);
        }
        if(!enc_ok || !crt_ok)
        {
            printf("hrsa blinding: small modulus case %zu failed (enc=%d crt=%d)\n",i,enc_ok?1:0,crt_ok?1:0);
            ok=false;
        }
        if(c->test_crt)
        {
            one_byte[0]=(uint8_t)(c->p^1);
            hrsa_private_key_crt_load_p(crt,one_byte,1);
            memset(out,0x5A,sizeof(out));
            bool bad_ok=!hrsa_private_key_crt_is_ok(crt)
                        && !hrsa_encipher_crt(crt_ctx,out,input,crt);
            bool unchanged=true;
            for(size_t k=0; k<sizeof(out); k++)
            {
                unchanged=unchanged && (out[k]==0x5A);
            }
            one_byte[0]=c->p;
            hrsa_private_key_crt_load_p(crt,one_byte,1);
            if(!bad_ok || !unchanged)
            {
                printf("hrsa blinding: bad crt case %zu not rejected cleanly!\n",i);
                ok=false;
            }
        }
        /* 消息边界：输入与n相等/小于n时签名恢复应一致（小模数下公钥验证）。 */
        if(c->n==15 && c->input_length==1 && c->input[0]==7)
        {
            uint8_t recovered[128];
            memset(recovered,0,sizeof(recovered));
            uint8_t cipher[128];
            memset(cipher,0,sizeof(cipher));
            if(!hrsa_encipher(ctx,cipher,input,priv)
                    || !hrsa_decipher(ctx,recovered,cipher,pub)
                    || (recovered[127]!=c->input[0]))
            {
                printf("hrsa blinding: small modulus roundtrip failed!\n");
                ok=false;
            }
        }
    }

    /* 固定1024路径偶数模数：走扩展欧几里得逆元回退路径。 */
    {
        hrsa1024_private_key_t fpriv;
        hrsa1024_public_key_t fpub;
        hrsa1024_context_t fctx;
        hrsa1024_private_key_crt_t fcrt;
        memset(&fpriv,0,sizeof(fpriv));
        memset(&fpub,0,sizeof(fpub));
        memset(&fctx,0xA5,sizeof(fctx));
        memset(&fcrt,0,sizeof(fcrt));
        fpriv.n.val[0]=10;
        fpriv.d.val[0]=3;
        fpub.n.val[0]=10;
        fpub.e.val[0]=3;
        fcrt.n.val[0]=15;
        fcrt.e.val[0]=7;
        fcrt.d.val[0]=3;
        fcrt.p.val[0]=3;
        fcrt.q.val[0]=5;
        fcrt.dp.val[0]=1;
        fcrt.dq.val[0]=3;
        fcrt.qinv.val[0]=2;
        hrsa1024_data_block_t in1024={0};
        in1024[sizeof(in1024)-1]=7;
        hrsa1024_cipher_message_t out1024={0},out1024_crt={0};
        hrsa_blinding_test_aligned_t crt1024_storage;
        hrsa_crt_context_t *crt1024=NULL;
        bool c_ok=hrsa_blinding_test_crt_ctx_init(1024,&crt1024_storage,&crt1024);
        bool f_ok=c_ok && hrsa1024_encipher(&fctx,out1024,in1024,&fpriv)
                  && (out1024[sizeof(out1024)-1]==3)
                  && hrsa1024_encipher_crt(crt1024,out1024_crt,in1024,&fcrt)
                  && (out1024_crt[sizeof(out1024_crt)-1]==13);
        if(c_ok)
        {
            hrsa_crt_context_deinit(crt1024);
        }
        if(!f_ok)
        {
            printf("hrsa blinding: fixed 1024 small/even path failed!\n");
            ok=false;
        }
    }

    /* 固定4096路径代表测试：使用小模数避免生成大密钥。 */
    {
        hrsa4096_private_key_t fpriv;
        hrsa4096_public_key_t fpub;
        hrsa4096_private_key_crt_t fcrt;
        hrsa4096_context_t fctx;
        memset(&fpriv,0,sizeof(fpriv));
        memset(&fpub,0,sizeof(fpub));
        memset(&fcrt,0,sizeof(fcrt));
        memset(&fctx,0xA5,sizeof(fctx));
        fpriv.n.val[0]=15;
        fpriv.d.val[0]=3;
        fpub.n.val[0]=15;
        fpub.e.val[0]=3;
        fcrt.n.val[0]=15;
        fcrt.e.val[0]=3;
        fcrt.d.val[0]=3;
        fcrt.p.val[0]=3;
        fcrt.q.val[0]=5;
        fcrt.dp.val[0]=1;
        fcrt.dq.val[0]=3;
        fcrt.qinv.val[0]=2;
        hrsa4096_data_block_t in4096={0};
        in4096[sizeof(in4096)-1]=7;
        hrsa4096_cipher_message_t out4096={0},out4096_crt={0};
        hrsa_blinding_test_aligned_t crt4096_storage;
        hrsa_crt_context_t *crt4096=NULL;
        bool c4096_ok=hrsa_blinding_test_crt_ctx_init(4096,&crt4096_storage,&crt4096);
        bool f_ok=c4096_ok && hrsa4096_encipher(&fctx,out4096,in4096,&fpriv)
                  && (out4096[sizeof(out4096)-1]==13)
                  && hrsa4096_encipher_crt(crt4096,out4096_crt,in4096,&fcrt)
                  && (out4096_crt[sizeof(out4096_crt)-1]==13);
        if(c4096_ok)
        {
            hrsa_crt_context_deinit(crt4096);
        }
        if(!f_ok)
        {
            printf("hrsa blinding: fixed 4096 small path failed!\n");
            ok=false;
        }
    }

    /* 计时基准（仅输出，不作为通过/失败断言）。 */
    {
        const uint8_t *pem=hrsa_blinding_test_resource_get("pem/rsa1024-private.pem");
        size_t pem_length=hrsa_blinding_test_resource_size("pem/rsa1024-private.pem");
        if((pem!=NULL) && (pem_length>0))
        {
            hrsa_blinding_test_key1024_t key;
            memset(&key,0,sizeof(key));
            if(hrsa_blinding_test_load_key1024(pem,pem_length,&key))
            {
                hrsa1024_data_block_t block={0};
                static const uint8_t msg[]="benchmark";
                hpkcs1_padding(block,sizeof(block),msg,sizeof(msg)-1,HPKCS1_BT_TYPE_1);
                hrsa1024_context_t bctx;
                memset(&bctx,0,sizeof(bctx));
                hrsa1024_cipher_message_t out={0};
                hrsa_blinding_test_aligned_t crt_store;
                hrsa_crt_context_t *b_crt=NULL;
                if(hrsa_blinding_test_crt_ctx_init(1024,&crt_store,&b_crt))
                {
                    bool bench_ok=true;
                    const int iterations=8;
                    auto t0=std::chrono::steady_clock::now();
                    for(int i=0;i<iterations;i++)
                    {
                        if(!hrsa1024_encipher(&bctx,out,block,&key.private_key))
                        {
                            bench_ok=false;
                            break;
                        }
                    }
                    auto t1=std::chrono::steady_clock::now();
                    for(int i=0;i<iterations;i++)
                    {
                        if(!hrsa1024_encipher_crt(b_crt,out,block,&key.private_key_crt))
                        {
                            bench_ok=false;
                            break;
                        }
                    }
                    auto t2=std::chrono::steady_clock::now();
                    double non_crt_us=std::chrono::duration_cast<std::chrono::duration<double,std::micro>>(t1-t0).count()/iterations;
                    double crt_us=std::chrono::duration_cast<std::chrono::duration<double,std::micro>>(t2-t1).count()/iterations;
                    printf("hrsa blinding: rsa1024 non-crt %.1fus crt %.1fus (HRSA_BLINDING=%d)\r\n",non_crt_us,crt_us,HRSA_BLINDING);
                    hrsa_crt_context_deinit(b_crt);
                    ok=ok && bench_ok;
                }
            }
        }
    }
    printf("hrsa blinding: small/boundary %s\r\n",ok?"ok":"failed");
    return ok;
}

int hrsa_blinding_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    printf("hrsa blinding: compile-time HRSA_BLINDING=%d\r\n",HRSA_BLINDING);
    ok=(hrsa_blinding_test_small_and_boundary() && ok);
    const uint8_t *pem=hrsa_blinding_test_resource_get("pem/rsa1024-private.pem");
    size_t pem_length=hrsa_blinding_test_resource_size("pem/rsa1024-private.pem");
    if((pem==NULL) || (pem_length==0))
    {
        printf("hrsa blinding: rsa1024 resource missing; skip full key tests!\r\n");
    }
    else
    {
        hrsa_blinding_test_key1024_t key;
        memset(&key,0,sizeof(key));
        if(!hrsa_blinding_test_load_key1024(pem,pem_length,&key))
        {
            printf("hrsa blinding: rsa1024 key load failed!\r\n");
            ok=false;
        }
        else
        {
            ok=(hrsa_blinding_test_operations(&key) && ok);
            ok=(hrsa_blinding_test_high_level(&key) && ok);
        }
    }
    printf("hrsa blinding: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hrsa_blinding_test(argc,argv);
}
