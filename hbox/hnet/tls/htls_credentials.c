/***************************************************************
 * Name:      htls_credentials.c
 * Purpose:   实现htls PEM凭据加载
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-04
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
/* 本文件由htls.c包含,不单独编译。 */
#include "htls_internal.h"
#include "stdio.h"

typedef struct
{
    char htls_tls_label[HASN1_FILE_PEM_LABEL_MAX_LENGTH+1];
    uint8_t *htls_tls_data;
    size_t htls_tls_length;
    size_t htls_tls_capacity;
} htls_pem_block_t;

typedef struct
{
    htls_pem_block_t *htls_tls_blocks;
    size_t block_count;
    size_t block_capacity;
    htls_pem_block_t htls_tls_current;
} htls_pem_state_t;

struct htls_credentials
{
    uint8_t **certificate_ders;
    size_t *certificate_lengths;
    htls_certificate_t *htls_tls_chain;
    size_t certificate_count;

    uint8_t *rsa_n;
    size_t rsa_n_length;
    uint8_t *rsa_e;
    size_t rsa_e_length;
    uint8_t *rsa_d;
    size_t rsa_d_length;
    uint8_t *rsa_p;
    size_t rsa_p_length;
    uint8_t *rsa_q;
    size_t rsa_q_length;
    uint8_t *rsa_dp;
    size_t rsa_dp_length;
    uint8_t *rsa_dq;
    size_t rsa_dq_length;
    uint8_t *rsa_qinv;
    size_t rsa_qinv_length;

    htls_ec_curve_t ec_curve;
    uint8_t *ec_private_key;
    size_t ec_private_key_length;

    htls_eddsa_algorithm_t eddsa_algorithm;
    uint8_t *eddsa_private_key;
    size_t eddsa_private_key_length;

    htls_pq_signature_algorithm_t pq_signature_algorithm;
    uint8_t *pq_private_key;
    size_t pq_private_key_length;

    const hx509_hsm_key_binding_t *hsm_key;
    htls_hsm_stateful_algorithm_t hsm_stateful_algorithm;

    htls_lock_callback_t lock_callback;
    htls_unlock_callback_t unlock_callback;
    void *lock_usr;
};

static int h_htls_credentials_lock(const htls_credentials_t *credentials)
{
    if(credentials==NULL)
    {
        return 0;
    }
    return htls_lock_acquire(credentials->lock_callback,credentials->unlock_callback,credentials->lock_usr);
}

static void h_htls_credentials_unlock(int lock_token,const htls_credentials_t *credentials)
{
    if((lock_token==0) || (credentials==NULL))
    {
        return;
    }
    htls_lock_release(lock_token,credentials->unlock_callback,credentials->lock_usr);
}

static void htls_pem_block_free(htls_pem_block_t *block)
{
    if(block->htls_tls_data!=NULL)
    {
        htls_secure_zero(block->htls_tls_data,block->htls_tls_length);
        hfree(block->htls_tls_data);
        block->htls_tls_data=NULL;
    }
    block->htls_tls_length=0;
    block->htls_tls_capacity=0;
    block->htls_tls_label[0]='\0';
}

static void htls_pem_state_free(htls_pem_state_t *state)
{
    for(size_t i=0; i<state->block_count; i++)
    {
        htls_pem_block_free(&state->htls_tls_blocks[i]);
    }
    if(state->htls_tls_blocks!=NULL)
    {
        hfree(state->htls_tls_blocks);
    }
    htls_pem_block_free(&state->htls_tls_current);
    memset(state,0,sizeof(*state));
}

#if HTLS_ENABLE_INTERNAL_TEST_API
static void (*htls_credentials_test_free_hook)(const uint8_t *data,size_t length)=NULL;

void htls_internal_test_set_credentials_free_hook(void (*hook)(const uint8_t *data,size_t length))
{
    htls_credentials_test_free_hook=hook;
}
#endif

static void htls_credentials_rsa_field_free(uint8_t **field,size_t *length)
{
    if((field!=NULL) && (*field!=NULL))
    {
        size_t field_length=(length!=NULL)?*length:0;
        if(field_length>0)
        {
            htls_secure_zero(*field,field_length);
        }
#if HTLS_ENABLE_INTERNAL_TEST_API
        if((htls_credentials_test_free_hook!=NULL) && (field_length>0))
        {
            htls_credentials_test_free_hook(*field,field_length);
        }
#endif
        hfree(*field);
        *field=NULL;
    }
    if(length!=NULL)
    {
        *length=0;
    }
}

static bool htls_pem_callback(void *usr,hasn1_file_pem_event_t event,const char *label,const uint8_t *data,size_t length)
{
    htls_pem_state_t *state=(htls_pem_state_t *)usr;
    if(event==HASN1_FILE_PEM_EVENT_BEGIN)
    {
        htls_pem_block_free(&state->htls_tls_current);
        if(label!=NULL)
        {
            int written=snprintf(state->htls_tls_current.htls_tls_label,
                                 sizeof(state->htls_tls_current.htls_tls_label),"%s",label);
            if((written<0) || ((size_t)written>=sizeof(state->htls_tls_current.htls_tls_label)))
            {
                return false;
            }
        }
    }
    else if(event==HASN1_FILE_PEM_EVENT_DATA)
    {
        if((data!=NULL) && (length>0))
        {
            if((state->htls_tls_current.htls_tls_length+length)>state->htls_tls_current.htls_tls_capacity)
            {
                size_t new_capacity=state->htls_tls_current.htls_tls_capacity+length+64;
                uint8_t *new_data=(uint8_t *)hmalloc(new_capacity);
                if(new_data==NULL)
                {
                    return false;
                }
                if(state->htls_tls_current.htls_tls_data!=NULL)
                {
                    memcpy(new_data,state->htls_tls_current.htls_tls_data,state->htls_tls_current.htls_tls_length);
                    hfree(state->htls_tls_current.htls_tls_data);
                }
                state->htls_tls_current.htls_tls_data=new_data;
                state->htls_tls_current.htls_tls_capacity=new_capacity;
            }
            memcpy(state->htls_tls_current.htls_tls_data+state->htls_tls_current.htls_tls_length,data,length);
            state->htls_tls_current.htls_tls_length+=length;
        }
    }
    else if(event==HASN1_FILE_PEM_EVENT_END)
    {
        if(state->htls_tls_current.htls_tls_length>0)
        {
            if(state->block_count>=state->block_capacity)
            {
                size_t new_capacity=state->block_capacity+4;
                htls_pem_block_t *new_blocks=(htls_pem_block_t *)hmalloc(new_capacity*sizeof(htls_pem_block_t));
                if(new_blocks==NULL)
                {
                    return false;
                }
                if(state->htls_tls_blocks!=NULL)
                {
                    memcpy(new_blocks,state->htls_tls_blocks,state->block_count*sizeof(htls_pem_block_t));
                    hfree(state->htls_tls_blocks);
                }
                state->htls_tls_blocks=new_blocks;
                state->block_capacity=new_capacity;
            }
            state->htls_tls_blocks[state->block_count]=state->htls_tls_current;
            memset(&state->htls_tls_current,0,sizeof(state->htls_tls_current));
            state->block_count++;
        }
    }
    return true;
}

static bool htls_pem_decode_all(const uint8_t *pem,size_t pem_length,htls_pem_state_t *state)
{
    memset(state,0,sizeof(*state));
    hasn1_file_pem_decode_context_t decoder;
    hasn1_file_pem_decode_init(&decoder,HASN1_FILE_PEM_MODE_AUTO,htls_pem_callback,state);
    bool ok=hasn1_file_pem_decode_update(&decoder,pem,pem_length)
            && hasn1_file_pem_decode_finish(&decoder);
    if(!ok)
    {
        htls_pem_state_free(state);
    }
    return ok;
}

static bool htls_credentials_integer(const hasn1_file_pem_slice_t *slice,uint8_t **output,size_t *output_length)
{
    hasn1_file_pem_slice_t value;
    if(!hasn1_file_pem_slice_value(slice,&value))
    {
        return false;
    }
    size_t offset=0;
    while((offset<value.length) && (value.data[offset]==0))
    {
        offset++;
    }
    size_t length=value.length-offset;
    if(length==0)
    {
        return false;
    }
    uint8_t *data=(uint8_t *)hmalloc(length);
    if(data==NULL)
    {
        return false;
    }
    memcpy(data,value.data+offset,length);
    *output=data;
    *output_length=length;
    return true;
}

typedef struct
{
    uint8_t *htls_tls_data;
    size_t htls_tls_length;
    size_t htls_tls_capacity;
}   htls_dynbuf_t;

static void htls_dynbuf_free(htls_dynbuf_t *buffer)
{
    if(buffer->htls_tls_data!=NULL)
    {
        htls_secure_zero(buffer->htls_tls_data,buffer->htls_tls_length);
        hfree(buffer->htls_tls_data);
    }
    memset(buffer,0,sizeof(*buffer));
}

static bool htls_dynbuf_append(htls_dynbuf_t *buffer,const uint8_t *data,size_t length)
{
    if((data==NULL) || (length==0))
    {
        return true;
    }
    if((buffer->htls_tls_length+length)>buffer->htls_tls_capacity)
    {
        size_t new_capacity=buffer->htls_tls_capacity+length+256;
        uint8_t *new_data=(uint8_t *)hmalloc(new_capacity);
        if(new_data==NULL)
        {
            return false;
        }
        if(buffer->htls_tls_data!=NULL)
        {
            memcpy(new_data,buffer->htls_tls_data,buffer->htls_tls_length);
            hfree(buffer->htls_tls_data);
        }
        buffer->htls_tls_data=new_data;
        buffer->htls_tls_capacity=new_capacity;
    }
    memcpy(buffer->htls_tls_data+buffer->htls_tls_length,data,length);
    buffer->htls_tls_length+=length;
    return true;
}

static bool htls_dynbuf_pem_callback(void *usr,hasn1_file_pem_event_t event,const char *label,const uint8_t *data,size_t length)
{
    (void)event;
    (void)label;
    return htls_dynbuf_append((htls_dynbuf_t *)usr,data,length);
}

static bool htls_der_to_pem(const uint8_t *der,size_t der_length,const char *label,uint8_t **pem,size_t *pem_length)
{
    if((der==NULL) || (der_length==0) || (label==NULL) || (pem==NULL) || (pem_length==NULL))
    {
        return false;
    }
    htls_dynbuf_t buffer;
    memset(&buffer,0,sizeof(buffer));
    hasn1_file_pem_encode_context_t encoder;
    hasn1_file_pem_encode_init(&encoder,label,NULL,htls_dynbuf_pem_callback,&buffer);
    bool ok=hasn1_file_pem_encode_update(&encoder,der,der_length)
            && hasn1_file_pem_encode_finish(&encoder);
    if(!ok)
    {
        htls_dynbuf_free(&buffer);
        return false;
    }
    *pem=buffer.htls_tls_data;
    *pem_length=buffer.htls_tls_length;
    return true;
}

static bool h_htls_credentials_load_rsa_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length);
static bool h_htls_credentials_load_ec_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length);
static bool h_htls_credentials_load_eddsa_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length);
static bool h_htls_credentials_load_pq_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length);

static bool htls_credentials_load_private_key_der(htls_credentials_t *credentials,const uint8_t *der,size_t der_length)
{
    uint8_t *pem=NULL;
    size_t pem_length=0;
    if(!htls_der_to_pem(der,der_length,"PRIVATE KEY",&pem,&pem_length))
    {
        return false;
    }
    bool ok=h_htls_credentials_load_rsa_private_key_pem(credentials,pem,pem_length)
            || h_htls_credentials_load_ec_private_key_pem(credentials,pem,pem_length)
            || h_htls_credentials_load_eddsa_private_key_pem(credentials,pem,pem_length)
            || h_htls_credentials_load_pq_private_key_pem(credentials,pem,pem_length);
    htls_secure_zero(pem,pem_length);
    hfree(pem);
    return ok;
}

htls_credentials_t *htls_credentials_create(void)
{
    htls_credentials_t *credentials=(htls_credentials_t *)hmalloc(sizeof(htls_credentials_t));
    if(credentials==NULL)
    {
        return NULL;
    }
    memset(credentials,0,sizeof(*credentials));
    return credentials;
}

void h_htls_credentials_free(htls_credentials_t *credentials)
{
    if(credentials==NULL)
    {
        return;
    }
    for(size_t i=0; i<credentials->certificate_count; i++)
    {
        if(credentials->certificate_ders[i]!=NULL)
        {
            htls_secure_zero(credentials->certificate_ders[i],credentials->certificate_lengths[i]);
            hfree(credentials->certificate_ders[i]);
        }
    }
    if(credentials->certificate_ders!=NULL) hfree(credentials->certificate_ders);
    if(credentials->certificate_lengths!=NULL) hfree(credentials->certificate_lengths);
    if(credentials->htls_tls_chain!=NULL) hfree(credentials->htls_tls_chain);
    htls_credentials_rsa_field_free(&credentials->rsa_n,&credentials->rsa_n_length);
    htls_credentials_rsa_field_free(&credentials->rsa_e,&credentials->rsa_e_length);
    htls_credentials_rsa_field_free(&credentials->rsa_d,&credentials->rsa_d_length);
    htls_credentials_rsa_field_free(&credentials->rsa_p,&credentials->rsa_p_length);
    htls_credentials_rsa_field_free(&credentials->rsa_q,&credentials->rsa_q_length);
    htls_credentials_rsa_field_free(&credentials->rsa_dp,&credentials->rsa_dp_length);
    htls_credentials_rsa_field_free(&credentials->rsa_dq,&credentials->rsa_dq_length);
    htls_credentials_rsa_field_free(&credentials->rsa_qinv,&credentials->rsa_qinv_length);
    if(credentials->ec_private_key!=NULL) { htls_secure_zero(credentials->ec_private_key,credentials->ec_private_key_length); hfree(credentials->ec_private_key); }
    if(credentials->eddsa_private_key!=NULL) { htls_secure_zero(credentials->eddsa_private_key,credentials->eddsa_private_key_length); hfree(credentials->eddsa_private_key); }
    if(credentials->pq_private_key!=NULL) { htls_secure_zero(credentials->pq_private_key,credentials->pq_private_key_length); hfree(credentials->pq_private_key); }
    htls_secure_zero(credentials,sizeof(*credentials));
    hfree(credentials);
}

bool h_htls_credentials_load_certificate_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length)
{
    if((credentials==NULL) || (pem==NULL) || (pem_length==0))
    {
        return false;
    }
    htls_pem_state_t state;
    if(!htls_pem_decode_all(pem,pem_length,&state))
    {
        return false;
    }
    size_t count=0;
    for(size_t i=0; i<state.block_count; i++)
    {
        const char *label=state.htls_tls_blocks[i].htls_tls_label;
        if((label[0]=='\0')
                || (strcmp(label,"CERTIFICATE")==0)
                || (strcmp(label,"TRUSTED CERTIFICATE")==0))
        {
            count++;
        }
    }
    if(count==0)
    {
        htls_pem_state_free(&state);
        return false;
    }
    uint8_t **ders=(uint8_t **)hmalloc(count*sizeof(uint8_t *));
    size_t *lengths=(size_t *)hmalloc(count*sizeof(size_t));
    htls_certificate_t *chain=(htls_certificate_t *)hmalloc(count*sizeof(htls_certificate_t));
    if((ders==NULL) || (lengths==NULL) || (chain==NULL))
    {
        if(ders!=NULL) hfree(ders);
        if(lengths!=NULL) hfree(lengths);
        if(chain!=NULL) hfree(chain);
        htls_pem_state_free(&state);
        return false;
    }
    memset(chain,0,count*sizeof(htls_certificate_t));
    size_t index=0;
    for(size_t i=0; i<state.block_count; i++)
    {
        const char *label=state.htls_tls_blocks[i].htls_tls_label;
        if((label[0]=='\0')
                || (strcmp(label,"CERTIFICATE")==0)
                || (strcmp(label,"TRUSTED CERTIFICATE")==0))
        {
            ders[index]=state.htls_tls_blocks[i].htls_tls_data;
            lengths[index]=state.htls_tls_blocks[i].htls_tls_length;
            chain[index].der=state.htls_tls_blocks[i].htls_tls_data;
            chain[index].length=state.htls_tls_blocks[i].htls_tls_length;
            state.htls_tls_blocks[i].htls_tls_data=NULL;
            state.htls_tls_blocks[i].htls_tls_length=0;
            index++;
        }
    }
    htls_pem_state_free(&state);

    for(size_t i=0; i<credentials->certificate_count; i++)
    {
        if(credentials->certificate_ders[i]!=NULL)
        {
            htls_secure_zero(credentials->certificate_ders[i],credentials->certificate_lengths[i]);
            hfree(credentials->certificate_ders[i]);
        }
    }
    if(credentials->certificate_ders!=NULL) hfree(credentials->certificate_ders);
    if(credentials->certificate_lengths!=NULL) hfree(credentials->certificate_lengths);
    if(credentials->htls_tls_chain!=NULL) hfree(credentials->htls_tls_chain);
    credentials->certificate_ders=ders;
    credentials->certificate_lengths=lengths;
    credentials->htls_tls_chain=chain;
    credentials->certificate_count=count;
    return true;
}

bool h_htls_credentials_load_rsa_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length)
{
    if((credentials==NULL) || (pem==NULL) || (pem_length==0))
    {
        return false;
    }
    htls_pem_state_t state;
    if(!htls_pem_decode_all(pem,pem_length,&state))
    {
        return false;
    }
    bool ok=false;
    for(size_t i=0; (i<state.block_count) && !ok; i++)
    {
        const char *label=state.htls_tls_blocks[i].htls_tls_label;
        const char *parse_label=NULL;
        if((label[0]=='\0') || (strcmp(label,"RSA PRIVATE KEY")==0))
        {
            parse_label="RSA PRIVATE KEY";
        }
        else if(strcmp(label,"PRIVATE KEY")==0)
        {
            parse_label="PRIVATE KEY";
        }
        if(parse_label==NULL)
        {
            continue;
        }
        hasn1_file_pem_object_t object;
        if(!hasn1_file_pem_parse_object(state.htls_tls_blocks[i].htls_tls_data,state.htls_tls_blocks[i].htls_tls_length,parse_label,&object,NULL,NULL))
        {
            continue;
        }
        if((object.type!=HASN1_FILE_PEM_OBJECT_TYPE_RSA_PRIVATE_KEY)
                && (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY))
        {
            continue;
        }
        if((object.type==HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY)
                && (object.data.pkey.algorithm_type!=HASN1_FILE_PEM_PKEY_ALGORITHM_RSA))
        {
            continue;
        }
        uint8_t *n=NULL,*e=NULL,*d=NULL;
        uint8_t *p=NULL,*q=NULL,*dp=NULL,*dq=NULL,*qinv=NULL;
        size_t n_length=0,e_length=0,d_length=0;
        size_t p_length=0,q_length=0,dp_length=0,dq_length=0,qinv_length=0;
        bool basic_ok=htls_credentials_integer(&object.data.rsa_private_key.modulus,&n,&n_length)
                      && htls_credentials_integer(&object.data.rsa_private_key.public_exponent,&e,&e_length)
                      && htls_credentials_integer(&object.data.rsa_private_key.private_exponent,&d,&d_length);
        bool crt_ok=htls_credentials_integer(&object.data.rsa_private_key.prime1,&p,&p_length)
                    && htls_credentials_integer(&object.data.rsa_private_key.prime2,&q,&q_length)
                    && htls_credentials_integer(&object.data.rsa_private_key.exponent1,&dp,&dp_length)
                    && htls_credentials_integer(&object.data.rsa_private_key.exponent2,&dq,&dq_length)
                    && htls_credentials_integer(&object.data.rsa_private_key.coefficient,&qinv,&qinv_length);
        bool key_ok=false;
        if(basic_ok)
        {
            htls_rsa_private_key_view_t view;
            const uint8_t *view_p=crt_ok?p:NULL;
            size_t view_p_length=crt_ok?p_length:0;
            const uint8_t *view_q=crt_ok?q:NULL;
            size_t view_q_length=crt_ok?q_length:0;
            const uint8_t *view_dp=crt_ok?dp:NULL;
            size_t view_dp_length=crt_ok?dp_length:0;
            const uint8_t *view_dq=crt_ok?dq:NULL;
            size_t view_dq_length=crt_ok?dq_length:0;
            const uint8_t *view_qinv=crt_ok?qinv:NULL;
            size_t view_qinv_length=crt_ok?qinv_length:0;
            if(htls_rsa_private_key_view_build(n,n_length,e,e_length,d,d_length,
                                               view_p,view_p_length,view_q,view_q_length,
                                               view_dp,view_dp_length,view_dq,view_dq_length,
                                               view_qinv,view_qinv_length,&view))
            {
                if(!view.has_crt || htls_rsa_private_key_crt_validate(&view))
                {
                    key_ok=true;
                }
            }
        }
        if(key_ok)
        {
            htls_credentials_rsa_field_free(&credentials->rsa_n,&credentials->rsa_n_length);
            htls_credentials_rsa_field_free(&credentials->rsa_e,&credentials->rsa_e_length);
            htls_credentials_rsa_field_free(&credentials->rsa_d,&credentials->rsa_d_length);
            htls_credentials_rsa_field_free(&credentials->rsa_p,&credentials->rsa_p_length);
            htls_credentials_rsa_field_free(&credentials->rsa_q,&credentials->rsa_q_length);
            htls_credentials_rsa_field_free(&credentials->rsa_dp,&credentials->rsa_dp_length);
            htls_credentials_rsa_field_free(&credentials->rsa_dq,&credentials->rsa_dq_length);
            htls_credentials_rsa_field_free(&credentials->rsa_qinv,&credentials->rsa_qinv_length);
            credentials->rsa_n=n;
            credentials->rsa_n_length=n_length;
            credentials->rsa_e=e;
            credentials->rsa_e_length=e_length;
            credentials->rsa_d=d;
            credentials->rsa_d_length=d_length;
            n=NULL;
            e=NULL;
            d=NULL;
            if(crt_ok)
            {
                credentials->rsa_p=p;
                credentials->rsa_p_length=p_length;
                credentials->rsa_q=q;
                credentials->rsa_q_length=q_length;
                credentials->rsa_dp=dp;
                credentials->rsa_dp_length=dp_length;
                credentials->rsa_dq=dq;
                credentials->rsa_dq_length=dq_length;
                credentials->rsa_qinv=qinv;
                credentials->rsa_qinv_length=qinv_length;
                p=NULL;
                q=NULL;
                dp=NULL;
                dq=NULL;
                qinv=NULL;
            }
            ok=true;
        }
        htls_credentials_rsa_field_free(&n,&n_length);
        htls_credentials_rsa_field_free(&e,&e_length);
        htls_credentials_rsa_field_free(&d,&d_length);
        htls_credentials_rsa_field_free(&p,&p_length);
        htls_credentials_rsa_field_free(&q,&q_length);
        htls_credentials_rsa_field_free(&dp,&dp_length);
        htls_credentials_rsa_field_free(&dq,&dq_length);
        htls_credentials_rsa_field_free(&qinv,&qinv_length);
    }
    htls_pem_state_free(&state);
    return ok;
}

bool h_htls_credentials_load_ec_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length)
{
    if((credentials==NULL) || (pem==NULL) || (pem_length==0))
    {
        return false;
    }
    uint8_t private_key[66];
    size_t private_key_length=0;
    htls_ec_curve_t curve=HTLS_EC_CURVE_P256;
    hecdsa256_private_key_t key256;
    hecdsa384_private_key_t key384;
    hecdsa521_private_key_t key521;
    if(hasn1_file_pem_hecdsa256_private_key_read(pem,pem_length,key256))
    {
        curve=HTLS_EC_CURVE_P256;
        private_key_length=sizeof(key256);
        memcpy(private_key,key256,private_key_length);
    }
    else if(hasn1_file_pem_hecdsa384_private_key_read(pem,pem_length,key384))
    {
        curve=HTLS_EC_CURVE_P384;
        private_key_length=sizeof(key384);
        memcpy(private_key,key384,private_key_length);
    }
    else if(hasn1_file_pem_hecdsa521_private_key_read(pem,pem_length,key521))
    {
        curve=HTLS_EC_CURVE_P521;
        private_key_length=sizeof(key521);
        memcpy(private_key,key521,private_key_length);
    }
    else
    {
        return false;
    }
    uint8_t *key=(uint8_t *)hmalloc(private_key_length);
    if(key==NULL)
    {
        return false;
    }
    memcpy(key,private_key,private_key_length);
    if(credentials->ec_private_key!=NULL)
    {
        htls_secure_zero(credentials->ec_private_key,credentials->ec_private_key_length);
        hfree(credentials->ec_private_key);
    }
    credentials->ec_curve=curve;
    credentials->ec_private_key=key;
    credentials->ec_private_key_length=private_key_length;
    return true;
}

bool h_htls_credentials_load_eddsa_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length)
{
    if((credentials==NULL) || (pem==NULL) || (pem_length==0))
    {
        return false;
    }
    htls_pem_state_t state;
    if(!htls_pem_decode_all(pem,pem_length,&state))
    {
        return false;
    }
    bool ok=false;
    for(size_t i=0; (i<state.block_count) && !ok; i++)
    {
        const char *label=state.htls_tls_blocks[i].htls_tls_label;
        if((label[0]!='\0') && (strcmp(label,"PRIVATE KEY")!=0))
        {
            continue;
        }
        hasn1_file_pem_object_t object;
        if(!hasn1_file_pem_parse_object(state.htls_tls_blocks[i].htls_tls_data,state.htls_tls_blocks[i].htls_tls_length,"PRIVATE KEY",&object,NULL,NULL))
        {
            continue;
        }
        if(object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY)
        {
            continue;
        }
        htls_eddsa_algorithm_t algorithm;
        size_t expected_length=0;
        if(object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519)
        {
            algorithm=HTLS_EDDSA_ED25519;
            expected_length=HED25519_EDSIGN_SECRET_KEY_SIZE;
        }
        else if(object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_ED448)
        {
            algorithm=HTLS_EDDSA_ED448;
            expected_length=HED448_SECRET_KEY_SIZE;
        }
        else
        {
            continue;
        }
        hasn1_file_pem_slice_t inner;
        if(!hasn1_file_pem_slice_value(&object.data.pkey.private_key,&inner))
        {
            continue;
        }
        /* PKCS#8中EdDSA私钥为嵌套OCTET STRING */
        size_t offset=0;
        size_t seed_length=0;
        if((inner.length<2) || (inner.data[0]!=0x04))
        {
            continue;
        }
        offset=1;
        uint8_t first_length=inner.data[offset++];
        if(first_length<0x80)
        {
            seed_length=first_length;
        }
        else
        {
            size_t length_bytes=first_length&0x7F;
            if((length_bytes==0) || (length_bytes>sizeof(size_t)) || ((offset+length_bytes)>inner.length))
            {
                continue;
            }
            seed_length=0;
            for(size_t j=0; j<length_bytes; j++)
            {
                seed_length=(seed_length<<8)|inner.data[offset++];
            }
        }
        if((seed_length!=expected_length) || ((offset+seed_length)>inner.length))
        {
            continue;
        }
        uint8_t *key=(uint8_t *)hmalloc(seed_length);
        if(key==NULL)
        {
            continue;
        }
        memcpy(key,inner.data+offset,seed_length);
        if(credentials->eddsa_private_key!=NULL)
        {
            htls_secure_zero(credentials->eddsa_private_key,credentials->eddsa_private_key_length);
            hfree(credentials->eddsa_private_key);
        }
        credentials->eddsa_algorithm=algorithm;
        credentials->eddsa_private_key=key;
        credentials->eddsa_private_key_length=seed_length;
        ok=true;
    }
    htls_pem_state_free(&state);
    return ok;
}

static bool htls_pq_der_tlv(const uint8_t *data,size_t length,size_t *offset,uint8_t expected_tag,const uint8_t **value,size_t *value_length)
{
    if((data==NULL) || (offset==NULL) || (*offset>=length) || (data[*offset]!=expected_tag))
    {
        return false;
    }
    size_t pos=*offset+1;
    if(pos>=length)
    {
        return false;
    }
    size_t content_length=data[pos++];
    if((content_length&0x80)!=0)
    {
        size_t count=content_length&0x7F;
        if((count==0) || (count>sizeof(size_t)) || ((pos+count)>length))
        {
            return false;
        }
        content_length=0;
        for(size_t i=0; i<count; i++)
        {
            content_length=(content_length<<8)|data[pos++];
        }
    }
    if(content_length>(length-pos))
    {
        return false;
    }
    *value=data+pos;
    *value_length=content_length;
    *offset=pos+content_length;
    return true;
}

static bool htls_pq_derive_private_key(htls_pq_signature_algorithm_t algorithm,const uint8_t *seed,
                                       uint8_t **private_key,size_t *private_key_length)
{
    size_t public_key_length=0;
    size_t secret_key_length=0;
    if(!htls_pq_public_key_size(algorithm,&public_key_length)
            || !htls_pq_secret_key_size(algorithm,&secret_key_length)
            || (public_key_length>HTLS_PQ_MAX_PUBLIC_KEY_BYTES))
    {
        return false;
    }
    uint8_t *secret_key=(uint8_t *)hmalloc(secret_key_length);
    if(secret_key==NULL)
    {
        return false;
    }
    uint8_t public_key[HTLS_PQ_MAX_PUBLIC_KEY_BYTES];
    memset(public_key,0,sizeof(public_key));
    bool ok=htls_pq_keypair_derand(algorithm,public_key,secret_key,seed);
    htls_secure_zero(public_key,sizeof(public_key));
    if(!ok)
    {
        htls_secure_zero(secret_key,secret_key_length);
        hfree(secret_key);
        return false;
    }
    *private_key=secret_key;
    *private_key_length=secret_key_length;
    return true;
}

static bool htls_pq_copy_private_key(const uint8_t *data,size_t length,uint8_t **private_key,size_t *private_key_length)
{
    uint8_t *key=(uint8_t *)hmalloc(length);
    if(key==NULL)
    {
        return false;
    }
    memcpy(key,data,length);
    *private_key=key;
    *private_key_length=length;
    return true;
}

static bool htls_pq_parse_private_key(htls_pq_signature_algorithm_t algorithm,const uint8_t *data,size_t length,
                                      uint8_t **private_key,size_t *private_key_length)
{
    size_t secret_key_length=0;
    size_t seed_length=htls_pq_seed_size(algorithm);
    if(!htls_pq_secret_key_size(algorithm,&secret_key_length) || (seed_length==0))
    {
        return false;
    }
    bool ml_dsa=(algorithm>=HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_44)&&(algorithm<=HTLS_PQ_SIGNATURE_ALGORITHM_ML_DSA_87);
    if(!ml_dsa)
    {
        if(length==secret_key_length)
        {
            return htls_pq_copy_private_key(data,length,private_key,private_key_length);
        }
        if(length==seed_length)
        {
            return htls_pq_derive_private_key(algorithm,data,private_key,private_key_length);
        }
        return false;
    }
    if(length==seed_length)
    {
        return htls_pq_derive_private_key(algorithm,data,private_key,private_key_length);
    }
    if(length==secret_key_length)
    {
        return htls_pq_copy_private_key(data,length,private_key,private_key_length);
    }
    if((length==0) || (data[0]!=0x30))
    {
        return false;
    }
    size_t offset=0;
    const uint8_t *sequence=NULL;
    size_t sequence_length=0;
    if(!htls_pq_der_tlv(data,length,&offset,0x30,&sequence,&sequence_length) || (offset!=length))
    {
        return false;
    }
    const uint8_t *seed=NULL;
    const uint8_t *expanded=NULL;
    size_t expanded_length=0;
    offset=0;
    while(offset<sequence_length)
    {
        uint8_t tag=sequence[offset];
        if((tag!=0x04) && (tag!=0x80) && (tag!=0x81))
        {
            return false;
        }
        const uint8_t *value=NULL;
        size_t value_length=0;
        if(!htls_pq_der_tlv(sequence,sequence_length,&offset,tag,&value,&value_length))
        {
            return false;
        }
        if((value_length==seed_length) && (seed==NULL))
        {
            seed=value;
        }
        else if((value_length==secret_key_length) && (expanded==NULL))
        {
            expanded=value;
            expanded_length=value_length;
        }
        else
        {
            return false;
        }
    }
    if((seed!=NULL) && (expanded!=NULL))
    {
        uint8_t *derived_key=NULL;
        size_t derived_key_length=0;
        bool ok=htls_pq_derive_private_key(algorithm,seed,&derived_key,&derived_key_length)
                && (derived_key_length==expanded_length)
                && (memcmp(derived_key,expanded,expanded_length)==0);
        if(derived_key!=NULL)
        {
            htls_secure_zero(derived_key,derived_key_length);
            hfree(derived_key);
        }
        if(!ok)
        {
            return false;
        }
        return htls_pq_copy_private_key(expanded,expanded_length,private_key,private_key_length);
    }
    if(seed!=NULL)
    {
        return htls_pq_derive_private_key(algorithm,seed,private_key,private_key_length);
    }
    if(expanded!=NULL)
    {
        return htls_pq_copy_private_key(expanded,expanded_length,private_key,private_key_length);
    }
    return false;
}

bool h_htls_credentials_load_pq_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length)
{
    if((credentials==NULL) || (pem==NULL) || (pem_length==0))
    {
        return false;
    }
    htls_pem_state_t state;
    if(!htls_pem_decode_all(pem,pem_length,&state))
    {
        return false;
    }
    bool ok=false;
    for(size_t i=0; (i<state.block_count) && !ok; i++)
    {
        const char *label=state.htls_tls_blocks[i].htls_tls_label;
        if((label[0]!='\0') && (strcmp(label,"PRIVATE KEY")!=0))
        {
            continue;
        }
        hasn1_file_pem_object_t object;
        if(!hasn1_file_pem_parse_object(state.htls_tls_blocks[i].htls_tls_data,state.htls_tls_blocks[i].htls_tls_length,"PRIVATE KEY",&object,NULL,NULL))
        {
            continue;
        }
        if(object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY)
        {
            continue;
        }
        htls_pq_signature_algorithm_t algorithm=htls_pq_from_asn1_pkey(object.data.pkey.algorithm_type);
        if(algorithm==HTLS_PQ_SIGNATURE_ALGORITHM_NONE)
        {
            continue;
        }
        hasn1_file_pem_slice_t inner;
        if(!hasn1_file_pem_slice_value(&object.data.pkey.private_key,&inner))
        {
            continue;
        }
        uint8_t *key=NULL;
        size_t key_length=0;
        if(!htls_pq_parse_private_key(algorithm,inner.data,inner.length,&key,&key_length))
        {
            continue;
        }
        if(credentials->pq_private_key!=NULL)
        {
            htls_secure_zero(credentials->pq_private_key,credentials->pq_private_key_length);
            hfree(credentials->pq_private_key);
        }
        credentials->pq_signature_algorithm=algorithm;
        credentials->pq_private_key=key;
        credentials->pq_private_key_length=key_length;
        ok=true;
    }
    htls_pem_state_free(&state);
    return ok;
}

typedef struct
{
    char label[HASN1_FILE_PEM_LABEL_MAX_LENGTH+1];
    uint8_t iv[8];
}   htls_legacy_pem_info_t;

static bool htls_legacy_pem_parse_iv(const char *text,size_t length,uint8_t iv[8])
{
    if((text==NULL) || (length!=16))
    {
        return false;
    }
    for(size_t i=0; i<16; i++)
    {
        uint8_t value=0;
        char c=text[i];
        if((c>='0') && (c<='9'))
        {
            value=(uint8_t)(c-'0');
        }
        else if((c>='a') && (c<='f'))
        {
            value=(uint8_t)(c-'a'+10);
        }
        else if((c>='A') && (c<='F'))
        {
            value=(uint8_t)(c-'A'+10);
        }
        else
        {
            return false;
        }
        if((i&1)==0)
        {
            iv[i/2]=(uint8_t)(value<<4);
        }
        else
        {
            iv[i/2]=(uint8_t)(iv[i/2]|value);
        }
    }
    return true;
}

static void htls_legacy_pem_copy_value(char *output,size_t output_size,const char *input)
{
    if((output==NULL) || (output_size==0))
    {
        return;
    }
    output[0]='\0';
    if(input==NULL)
    {
        return;
    }
    while((*input==' ') || (*input=='\t'))
    {
        input++;
    }
    size_t length=strlen(input);
    while((length>0) && ((input[length-1]==' ') || (input[length-1]=='\t') || (input[length-1]=='\r')))
    {
        length--;
    }
    if(length>=output_size)
    {
        length=output_size-1;
    }
    memcpy(output,input,length);
    output[length]='\0';
}

static bool htls_legacy_pem_find(const uint8_t *pem,size_t pem_length,htls_legacy_pem_info_t *info)
{
    if((pem==NULL) || (pem_length==0) || (info==NULL))
    {
        return false;
    }
    char *text=(char *)hmalloc(pem_length+1);
    if(text==NULL)
    {
        return false;
    }
    memcpy(text,pem,pem_length);
    text[pem_length]='\0';
    bool found=false;
    bool in_block=false;
    bool header_done=false;
    char label[HASN1_FILE_PEM_LABEL_MAX_LENGTH+1]={0};
    char proc_type[64]={0};
    char dek_info[80]={0};
    char *line=text;
    while(line!=NULL)
    {
        char *next=strchr(line,'\n');
        if(next!=NULL)
        {
            *next='\0';
            next++;
        }
        size_t line_length=strlen(line);
        while((line_length>0) && ((line[line_length-1]=='\r') || (line[line_length-1]==' ') || (line[line_length-1]=='\t')))
        {
            line[--line_length]='\0';
        }
        if(!in_block)
        {
            if(strncmp(line,"-----BEGIN ",11)==0)
            {
                char *label_end=strstr(line+11,"-----");
                if((label_end!=NULL) && ((size_t)(label_end-(line+11))<=HASN1_FILE_PEM_LABEL_MAX_LENGTH))
                {
                    size_t label_length=(size_t)(label_end-(line+11));
                    memcpy(label,line+11,label_length);
                    label[label_length]='\0';
                    proc_type[0]='\0';
                    dek_info[0]='\0';
                    in_block=true;
                    header_done=false;
                }
            }
        }
        else if(strncmp(line,"-----END ",9)==0)
        {
            if(!found && (strstr(proc_type,"ENCRYPTED")!=NULL))
            {
                static const char prefix[]="DES-EDE3-CBC,";
                if(strncmp(dek_info,prefix,sizeof(prefix)-1)==0)
                {
                    const char *iv_text=dek_info+(sizeof(prefix)-1);
                    if(htls_legacy_pem_parse_iv(iv_text,strlen(iv_text),info->iv))
                    {
                        int written=snprintf(info->label,sizeof(info->label),"%s",label);
                        if((written>=0) && ((size_t)written<sizeof(info->label)))
                        {
                            found=true;
                        }
                    }
                }
            }
            in_block=false;
        }
        else if(!header_done)
        {
            if(line_length==0)
            {
                header_done=true;
            }
            else if(strncmp(line,"Proc-Type:",10)==0)
            {
                htls_legacy_pem_copy_value(proc_type,sizeof(proc_type),line+10);
            }
            else if(strncmp(line,"DEK-Info:",9)==0)
            {
                htls_legacy_pem_copy_value(dek_info,sizeof(dek_info),line+9);
            }
            else if(memchr(line,':',line_length)==NULL)
            {
                header_done=true;
            }
        }
        line=next;
    }
    htls_secure_zero(text,pem_length);
    hfree(text);
    return found;
}

static bool htls_legacy_pem_derive_key(const char *password,const uint8_t salt[8],uint8_t key[24])
{
    if((password==NULL) || (salt==NULL) || (key==NULL))
    {
        return false;
    }
    size_t password_length=strlen(password);
    uint8_t previous[16]={0};
    size_t previous_length=0;
    size_t offset=0;
    while(offset<24)
    {
        hmd5_context_t md5;
        if(hmd5_starts(&md5)!=0)
        {
            return false;
        }
        if((previous_length>0) && (hmd5_update(&md5,previous,previous_length)!=0))
        {
            return false;
        }
        if((password_length>0) && (hmd5_update(&md5,(const uint8_t *)password,password_length)!=0))
        {
            return false;
        }
        if(hmd5_update(&md5,salt,8)!=0)
        {
            return false;
        }
        if(hmd5_finish(&md5,previous)!=0)
        {
            return false;
        }
        previous_length=sizeof(previous);
        size_t copy_length=(24-offset<sizeof(previous))?(24-offset):sizeof(previous);
        memcpy(key+offset,previous,copy_length);
        offset+=copy_length;
    }
    htls_secure_zero(previous,sizeof(previous));
    return true;
}

static bool htls_legacy_pem_decrypt(const uint8_t *ciphertext,size_t ciphertext_length,const char *password,const uint8_t iv[8],uint8_t **plaintext,size_t *plaintext_length)
{
    if((ciphertext==NULL) || (ciphertext_length==0) || ((ciphertext_length%8)!=0) || (plaintext==NULL) || (plaintext_length==NULL))
    {
        return false;
    }
    uint8_t key[24]={0};
    if(!htls_legacy_pem_derive_key(password,iv,key))
    {
        return false;
    }
    uint8_t *output=(uint8_t *)hmalloc(ciphertext_length);
    if(output==NULL)
    {
        htls_secure_zero(key,sizeof(key));
        return false;
    }
    hdes3_key_t des;
    memset(&des,0,sizeof(des));
    bool ok=(hdes3_set_key_ede(key,&des)==0);
    htls_secure_zero(key,sizeof(key));
    if(ok)
    {
        hdes3_cbc_encrypt(&des,iv,ciphertext,output,ciphertext_length,false);
        size_t padding=output[ciphertext_length-1];
        ok=(padding>0) && (padding<=8) && (padding<=ciphertext_length);
        for(size_t i=0; ok && (i<padding); i++)
        {
            if(output[ciphertext_length-1-i]!=(uint8_t)padding)
            {
                ok=false;
            }
        }
        if(ok)
        {
            *plaintext=output;
            *plaintext_length=ciphertext_length-padding;
        }
        else
        {
            htls_secure_zero(output,ciphertext_length);
            hfree(output);
        }
    }
    else
    {
        htls_secure_zero(output,ciphertext_length);
        hfree(output);
    }
    htls_secure_zero(&des,sizeof(des));
    return ok;
}

bool h_htls_credentials_load_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length,const char *password)
{
    if((credentials==NULL) || (pem==NULL) || (pem_length==0))
    {
        return false;
    }
    bool ok=h_htls_credentials_load_rsa_private_key_pem(credentials,pem,pem_length)
            || h_htls_credentials_load_ec_private_key_pem(credentials,pem,pem_length)
            || h_htls_credentials_load_eddsa_private_key_pem(credentials,pem,pem_length)
            || h_htls_credentials_load_pq_private_key_pem(credentials,pem,pem_length);
    htls_pem_state_t state;
    if(!htls_pem_decode_all(pem,pem_length,&state))
    {
        return ok;
    }
    for(size_t i=0; i<state.block_count; i++)
    {
        if(strcmp(state.htls_tls_blocks[i].htls_tls_label,"ENCRYPTED PRIVATE KEY")!=0)
        {
            continue;
        }
        if((password==NULL) || (state.htls_tls_blocks[i].htls_tls_data==NULL))
        {
            continue;
        }
        uint8_t *der=NULL;
        size_t der_length=0;
        if(hpkcs8_decrypt(state.htls_tls_blocks[i].htls_tls_data,state.htls_tls_blocks[i].htls_tls_length,(const uint8_t *)password,strlen(password),&der,&der_length))
        {
            ok=htls_credentials_load_private_key_der(credentials,der,der_length) || ok;
            htls_secure_zero(der,der_length);
            hfree(der);
        }
    }
    if(!ok && (password!=NULL))
    {
        htls_legacy_pem_info_t legacy;
        memset(&legacy,0,sizeof(legacy));
        if(htls_legacy_pem_find(pem,pem_length,&legacy))
        {
            for(size_t i=0; (i<state.block_count) && !ok; i++)
            {
                if(strcmp(state.htls_tls_blocks[i].htls_tls_label,legacy.label)!=0)
                {
                    continue;
                }
                uint8_t *der=NULL;
                size_t der_length=0;
                if(htls_legacy_pem_decrypt(state.htls_tls_blocks[i].htls_tls_data,state.htls_tls_blocks[i].htls_tls_length,password,legacy.iv,&der,&der_length))
                {
                    if((strcmp(legacy.label,"RSA PRIVATE KEY")==0) || (strcmp(legacy.label,"EC PRIVATE KEY")==0))
                    {
                        uint8_t *key_pem=NULL;
                        size_t key_pem_length=0;
                        if(htls_der_to_pem(der,der_length,legacy.label,&key_pem,&key_pem_length))
                        {
                            if(strcmp(legacy.label,"RSA PRIVATE KEY")==0)
                            {
                                ok=h_htls_credentials_load_rsa_private_key_pem(credentials,key_pem,key_pem_length) || ok;
                            }
                            else
                            {
                                ok=h_htls_credentials_load_ec_private_key_pem(credentials,key_pem,key_pem_length) || ok;
                            }
                            htls_secure_zero(key_pem,key_pem_length);
                            hfree(key_pem);
                        }
                    }
                    else
                    {
                        ok=htls_credentials_load_private_key_der(credentials,der,der_length) || ok;
                    }
                    htls_secure_zero(der,der_length);
                    hfree(der);
                }
            }
        }
        htls_secure_zero(&legacy,sizeof(legacy));
    }
    htls_pem_state_free(&state);
    return ok;
}

bool h_htls_credentials_load_pkcs12(htls_credentials_t *credentials,const uint8_t *pfx,size_t pfx_length,const char *password)
{
    if((credentials==NULL) || (pfx==NULL) || (pfx_length==0))
    {
        return false;
    }
    hpkcs12_result_t result;
    if(!hpkcs12_parse(pfx,pfx_length,(const uint8_t *)password,(password==NULL)?0:strlen(password),&result))
    {
        return false;
    }
    bool ok=true;
    if(result.key_der!=NULL)
    {
        ok=htls_credentials_load_private_key_der(credentials,result.key_der,result.key_length);
    }
    if(ok && (result.certificate_count>0))
    {
        htls_dynbuf_t pem_buffer;
        memset(&pem_buffer,0,sizeof(pem_buffer));
        for(size_t i=0; (i<result.certificate_count) && ok; i++)
        {
            uint8_t *pem=NULL;
            size_t pem_length=0;
            ok=htls_der_to_pem(result.certificate_ders[i],result.certificate_lengths[i],"CERTIFICATE",&pem,&pem_length)
               && htls_dynbuf_append(&pem_buffer,pem,pem_length);
            if(pem!=NULL)
            {
                hfree(pem);
            }
        }
        if(ok && (pem_buffer.htls_tls_length>0))
        {
            ok=h_htls_credentials_load_certificate_pem(credentials,pem_buffer.htls_tls_data,pem_buffer.htls_tls_length);
        }
        htls_dynbuf_free(&pem_buffer);
    }
    hpkcs12_result_free(&result);
    return ok;
}

bool htls_tls_config_set_credentials(htls_tls_config_t *config,const htls_credentials_t *credentials)
{
    if((config==NULL) || (credentials==NULL))
    {
        return false;
    }
    int lock_token=h_htls_credentials_lock(credentials);
    if(credentials->certificate_count>0)
    {
        config->certificate=credentials->htls_tls_chain[0].der;
        config->certificate_length=credentials->htls_tls_chain[0].length;
        config->certificate_chain=credentials->htls_tls_chain;
        config->certificate_chain_count=credentials->certificate_count;
    }
    if(credentials->rsa_n!=NULL)
    {
        config->rsa_n=credentials->rsa_n;
        config->rsa_n_length=credentials->rsa_n_length;
        config->rsa_e=credentials->rsa_e;
        config->rsa_e_length=credentials->rsa_e_length;
        config->rsa_d=credentials->rsa_d;
        config->rsa_d_length=credentials->rsa_d_length;
        config->rsa_p=credentials->rsa_p;
        config->rsa_p_length=credentials->rsa_p_length;
        config->rsa_q=credentials->rsa_q;
        config->rsa_q_length=credentials->rsa_q_length;
        config->rsa_dp=credentials->rsa_dp;
        config->rsa_dp_length=credentials->rsa_dp_length;
        config->rsa_dq=credentials->rsa_dq;
        config->rsa_dq_length=credentials->rsa_dq_length;
        config->rsa_qinv=credentials->rsa_qinv;
        config->rsa_qinv_length=credentials->rsa_qinv_length;
    }
    if(credentials->ec_private_key!=NULL)
    {
        config->ec_curve=credentials->ec_curve;
        config->ec_private_key=credentials->ec_private_key;
        config->ec_private_key_length=credentials->ec_private_key_length;
    }
    if(credentials->eddsa_private_key!=NULL)
    {
        config->eddsa_algorithm=credentials->eddsa_algorithm;
        config->eddsa_private_key=credentials->eddsa_private_key;
        config->eddsa_private_key_length=credentials->eddsa_private_key_length;
    }
    if(credentials->pq_private_key!=NULL)
    {
        config->pq_signature_algorithm=credentials->pq_signature_algorithm;
        config->pq_private_key=credentials->pq_private_key;
        config->pq_private_key_length=credentials->pq_private_key_length;
    }
    config->hsm_key=credentials->hsm_key;
    config->hsm_stateful_algorithm=(credentials->hsm_key!=NULL)
                                   ?credentials->hsm_stateful_algorithm
                                   :HTLS_HSM_STATEFUL_NONE;
    h_htls_credentials_unlock(lock_token,credentials);
    return true;
}

void htls_credentials_set_hsm_binding(htls_credentials_t *credentials,const hx509_hsm_key_binding_t *binding,htls_hsm_stateful_algorithm_t stateful_algorithm)
{
    if(credentials==NULL)
    {
        return;
    }
    int lock_token=h_htls_credentials_lock(credentials);
    credentials->hsm_key=binding;
    if(binding==NULL)
    {
        credentials->hsm_stateful_algorithm=HTLS_HSM_STATEFUL_NONE;
    }
    else if((stateful_algorithm==HTLS_HSM_STATEFUL_NONE) || (stateful_algorithm==HTLS_HSM_STATEFUL_LMS)
            || (stateful_algorithm==HTLS_HSM_STATEFUL_HSS) || (stateful_algorithm==HTLS_HSM_STATEFUL_XMSS))
    {
        credentials->hsm_stateful_algorithm=stateful_algorithm;
    }
    h_htls_credentials_unlock(lock_token,credentials);
}


void htls_credentials_set_lock(htls_credentials_t *credentials,htls_lock_callback_t lock_callback,htls_unlock_callback_t unlock_callback,void *usr)
{
    if(credentials==NULL)
    {
        return;
    }
    htls_unlock_callback_t old_unlock=credentials->unlock_callback;
    void *old_usr=credentials->lock_usr;
    int lock_token=htls_lock_acquire(credentials->lock_callback,credentials->unlock_callback,credentials->lock_usr);
    credentials->lock_callback=lock_callback;
    credentials->unlock_callback=unlock_callback;
    credentials->lock_usr=usr;
    htls_lock_release(lock_token,old_unlock,old_usr);
}

void htls_credentials_free(htls_credentials_t *credentials)
{
    if(credentials==NULL)
    {
        return;
    }
    htls_unlock_callback_t unlock_callback=credentials->unlock_callback;
    void *lock_usr=credentials->lock_usr;
    int lock_token=htls_lock_acquire(credentials->lock_callback,credentials->unlock_callback,credentials->lock_usr);
    h_htls_credentials_free(credentials);
    htls_lock_release(lock_token,unlock_callback,lock_usr);
}


bool htls_credentials_load_certificate_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length)
{
    int lock_token=h_htls_credentials_lock(credentials);
    bool ok=h_htls_credentials_load_certificate_pem(credentials,pem,pem_length);
    h_htls_credentials_unlock(lock_token,credentials);
    return ok;
}

bool htls_credentials_load_rsa_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length)
{
    int lock_token=h_htls_credentials_lock(credentials);
    bool ok=h_htls_credentials_load_rsa_private_key_pem(credentials,pem,pem_length);
    h_htls_credentials_unlock(lock_token,credentials);
    return ok;
}

bool htls_credentials_load_ec_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length)
{
    int lock_token=h_htls_credentials_lock(credentials);
    bool ok=h_htls_credentials_load_ec_private_key_pem(credentials,pem,pem_length);
    h_htls_credentials_unlock(lock_token,credentials);
    return ok;
}

bool htls_credentials_load_eddsa_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length)
{
    int lock_token=h_htls_credentials_lock(credentials);
    bool ok=h_htls_credentials_load_eddsa_private_key_pem(credentials,pem,pem_length);
    h_htls_credentials_unlock(lock_token,credentials);
    return ok;
}

bool htls_credentials_load_pq_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length)
{
    int lock_token=h_htls_credentials_lock(credentials);
    bool ok=h_htls_credentials_load_pq_private_key_pem(credentials,pem,pem_length);
    h_htls_credentials_unlock(lock_token,credentials);
    return ok;
}

bool htls_credentials_load_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length,const char *password)
{
    int lock_token=h_htls_credentials_lock(credentials);
    bool ok=h_htls_credentials_load_private_key_pem(credentials,pem,pem_length,password);
    h_htls_credentials_unlock(lock_token,credentials);
    return ok;
}

bool htls_credentials_load_pkcs12(htls_credentials_t *credentials,const uint8_t *pfx,size_t pfx_length,const char *password)
{
    int lock_token=h_htls_credentials_lock(credentials);
    bool ok=h_htls_credentials_load_pkcs12(credentials,pfx,pfx_length,password);
    h_htls_credentials_unlock(lock_token,credentials);
    return ok;
}
