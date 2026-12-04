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
    char label[HASN1_FILE_PEM_LABEL_MAX_LENGTH+1];
    uint8_t *data;
    size_t length;
    size_t capacity;
} htls_pem_block_t;

typedef struct
{
    htls_pem_block_t *blocks;
    size_t block_count;
    size_t block_capacity;
    htls_pem_block_t current;
} htls_pem_state_t;

struct htls_credentials
{
    uint8_t **certificate_ders;
    size_t *certificate_lengths;
    htls_certificate_t *chain;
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
};

static void htls_pem_block_free(htls_pem_block_t *block)
{
    if(block->data!=NULL)
    {
        htls_secure_zero(block->data,block->length);
        hfree(block->data);
        block->data=NULL;
    }
    block->length=0;
    block->capacity=0;
    block->label[0]='\0';
}

static void htls_pem_state_free(htls_pem_state_t *state)
{
    for(size_t i=0; i<state->block_count; i++)
    {
        htls_pem_block_free(&state->blocks[i]);
    }
    if(state->blocks!=NULL)
    {
        hfree(state->blocks);
    }
    htls_pem_block_free(&state->current);
    memset(state,0,sizeof(*state));
}

static bool htls_pem_callback(void *usr,hasn1_file_pem_event_t event,const char *label,const uint8_t *data,size_t length)
{
    htls_pem_state_t *state=(htls_pem_state_t *)usr;
    if(event==HASN1_FILE_PEM_EVENT_BEGIN)
    {
        htls_pem_block_free(&state->current);
        if(label!=NULL)
        {
            snprintf(state->current.label,sizeof(state->current.label),"%s",label);
        }
    }
    else if(event==HASN1_FILE_PEM_EVENT_DATA)
    {
        if((data!=NULL) && (length>0))
        {
            if((state->current.length+length)>state->current.capacity)
            {
                size_t new_capacity=state->current.capacity+length+64;
                uint8_t *new_data=(uint8_t *)hmalloc(new_capacity);
                if(new_data==NULL)
                {
                    return false;
                }
                if(state->current.data!=NULL)
                {
                    memcpy(new_data,state->current.data,state->current.length);
                    hfree(state->current.data);
                }
                state->current.data=new_data;
                state->current.capacity=new_capacity;
            }
            memcpy(state->current.data+state->current.length,data,length);
            state->current.length+=length;
        }
    }
    else if(event==HASN1_FILE_PEM_EVENT_END)
    {
        if(state->current.length>0)
        {
            if(state->block_count>=state->block_capacity)
            {
                size_t new_capacity=state->block_capacity+4;
                htls_pem_block_t *new_blocks=(htls_pem_block_t *)hmalloc(new_capacity*sizeof(htls_pem_block_t));
                if(new_blocks==NULL)
                {
                    return false;
                }
                if(state->blocks!=NULL)
                {
                    memcpy(new_blocks,state->blocks,state->block_count*sizeof(htls_pem_block_t));
                    hfree(state->blocks);
                }
                state->blocks=new_blocks;
                state->block_capacity=new_capacity;
            }
            state->blocks[state->block_count]=state->current;
            memset(&state->current,0,sizeof(state->current));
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

void htls_credentials_free(htls_credentials_t *credentials)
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
    if(credentials->chain!=NULL) hfree(credentials->chain);
    if(credentials->rsa_n!=NULL) { htls_secure_zero(credentials->rsa_n,credentials->rsa_n_length); hfree(credentials->rsa_n); }
    if(credentials->rsa_e!=NULL) { htls_secure_zero(credentials->rsa_e,credentials->rsa_e_length); hfree(credentials->rsa_e); }
    if(credentials->rsa_d!=NULL) { htls_secure_zero(credentials->rsa_d,credentials->rsa_d_length); hfree(credentials->rsa_d); }
    if(credentials->rsa_p!=NULL) { htls_secure_zero(credentials->rsa_p,credentials->rsa_p_length); hfree(credentials->rsa_p); }
    if(credentials->rsa_q!=NULL) { htls_secure_zero(credentials->rsa_q,credentials->rsa_q_length); hfree(credentials->rsa_q); }
    if(credentials->rsa_dp!=NULL) { htls_secure_zero(credentials->rsa_dp,credentials->rsa_dp_length); hfree(credentials->rsa_dp); }
    if(credentials->rsa_dq!=NULL) { htls_secure_zero(credentials->rsa_dq,credentials->rsa_dq_length); hfree(credentials->rsa_dq); }
    if(credentials->rsa_qinv!=NULL) { htls_secure_zero(credentials->rsa_qinv,credentials->rsa_qinv_length); hfree(credentials->rsa_qinv); }
    if(credentials->ec_private_key!=NULL) { htls_secure_zero(credentials->ec_private_key,credentials->ec_private_key_length); hfree(credentials->ec_private_key); }
    if(credentials->eddsa_private_key!=NULL) { htls_secure_zero(credentials->eddsa_private_key,credentials->eddsa_private_key_length); hfree(credentials->eddsa_private_key); }
    htls_secure_zero(credentials,sizeof(*credentials));
    hfree(credentials);
}

bool htls_credentials_load_certificate_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length)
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
        const char *label=state.blocks[i].label;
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
        const char *label=state.blocks[i].label;
        if((label[0]=='\0')
                || (strcmp(label,"CERTIFICATE")==0)
                || (strcmp(label,"TRUSTED CERTIFICATE")==0))
        {
            ders[index]=state.blocks[i].data;
            lengths[index]=state.blocks[i].length;
            chain[index].der=state.blocks[i].data;
            chain[index].length=state.blocks[i].length;
            state.blocks[i].data=NULL;
            state.blocks[i].length=0;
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
    if(credentials->chain!=NULL) hfree(credentials->chain);
    credentials->certificate_ders=ders;
    credentials->certificate_lengths=lengths;
    credentials->chain=chain;
    credentials->certificate_count=count;
    return true;
}

bool htls_credentials_load_rsa_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length)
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
        const char *label=state.blocks[i].label;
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
        if(!hasn1_file_pem_parse_object(state.blocks[i].data,state.blocks[i].length,parse_label,&object,NULL,NULL))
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
        if(basic_ok)
        {
            if(credentials->rsa_n!=NULL) { htls_secure_zero(credentials->rsa_n,credentials->rsa_n_length); hfree(credentials->rsa_n); }
            if(credentials->rsa_e!=NULL) { htls_secure_zero(credentials->rsa_e,credentials->rsa_e_length); hfree(credentials->rsa_e); }
            if(credentials->rsa_d!=NULL) { htls_secure_zero(credentials->rsa_d,credentials->rsa_d_length); hfree(credentials->rsa_d); }
            if(credentials->rsa_p!=NULL) { htls_secure_zero(credentials->rsa_p,credentials->rsa_p_length); hfree(credentials->rsa_p); }
            if(credentials->rsa_q!=NULL) { htls_secure_zero(credentials->rsa_q,credentials->rsa_q_length); hfree(credentials->rsa_q); }
            if(credentials->rsa_dp!=NULL) { htls_secure_zero(credentials->rsa_dp,credentials->rsa_dp_length); hfree(credentials->rsa_dp); }
            if(credentials->rsa_dq!=NULL) { htls_secure_zero(credentials->rsa_dq,credentials->rsa_dq_length); hfree(credentials->rsa_dq); }
            if(credentials->rsa_qinv!=NULL) { htls_secure_zero(credentials->rsa_qinv,credentials->rsa_qinv_length); hfree(credentials->rsa_qinv); }
            credentials->rsa_n=n;
            credentials->rsa_n_length=n_length;
            credentials->rsa_e=e;
            credentials->rsa_e_length=e_length;
            credentials->rsa_d=d;
            credentials->rsa_d_length=d_length;
            credentials->rsa_p=NULL;
            credentials->rsa_p_length=0;
            credentials->rsa_q=NULL;
            credentials->rsa_q_length=0;
            credentials->rsa_dp=NULL;
            credentials->rsa_dp_length=0;
            credentials->rsa_dq=NULL;
            credentials->rsa_dq_length=0;
            credentials->rsa_qinv=NULL;
            credentials->rsa_qinv_length=0;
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
            }
            else
            {
                if(p!=NULL) hfree(p);
                if(q!=NULL) hfree(q);
                if(dp!=NULL) hfree(dp);
                if(dq!=NULL) hfree(dq);
                if(qinv!=NULL) hfree(qinv);
            }
            ok=true;
        }
        else
        {
            if(n!=NULL) hfree(n);
            if(e!=NULL) hfree(e);
            if(d!=NULL) hfree(d);
            if(p!=NULL) hfree(p);
            if(q!=NULL) hfree(q);
            if(dp!=NULL) hfree(dp);
            if(dq!=NULL) hfree(dq);
            if(qinv!=NULL) hfree(qinv);
        }
    }
    htls_pem_state_free(&state);
    return ok;
}

bool htls_credentials_load_ec_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length)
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

bool htls_credentials_load_eddsa_private_key_pem(htls_credentials_t *credentials,const uint8_t *pem,size_t pem_length)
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
        const char *label=state.blocks[i].label;
        if((label[0]!='\0') && (strcmp(label,"PRIVATE KEY")!=0))
        {
            continue;
        }
        hasn1_file_pem_object_t object;
        if(!hasn1_file_pem_parse_object(state.blocks[i].data,state.blocks[i].length,"PRIVATE KEY",&object,NULL,NULL))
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

bool htls_config_set_credentials(htls_config_t *config,const htls_credentials_t *credentials)
{
    if((config==NULL) || (credentials==NULL))
    {
        return false;
    }
    if(credentials->certificate_count>0)
    {
        config->certificate=credentials->chain[0].der;
        config->certificate_length=credentials->chain[0].length;
        config->certificate_chain=credentials->chain;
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
    return true;
}
