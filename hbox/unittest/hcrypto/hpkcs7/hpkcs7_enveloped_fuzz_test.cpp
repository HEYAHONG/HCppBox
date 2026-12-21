/*
 * hbox 单元测试
 * PKCS#7/CMS EnvelopedData/AuthEnvelopedData/EncryptedData
 * 固定种子模糊负样本与分配失败注入测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "hbox.h"
#include "hpkcs7_enveloped_test_vectors.h"

static const hdefaults_api_table_t *ev_fuzz_saved_table=NULL;
static hdefaults_api_table_t ev_fuzz_table;
static bool ev_fuzz_fail_active=false;
static size_t ev_fuzz_fail_at=0U;
static size_t ev_fuzz_alloc_index=0U;
static bool ev_fuzz_failed=false;

static void *ev_fuzz_alloc(size_t nBytes,void *usr)
{
    size_t index=ev_fuzz_alloc_index++;
    if(ev_fuzz_fail_active && (index==ev_fuzz_fail_at))
    {
        ev_fuzz_failed=true;
        return NULL;
    }
    return ev_fuzz_saved_table->mem_alloc(nBytes,usr);
}

static void ev_fuzz_free(void *ptr,void *usr)
{
    ev_fuzz_saved_table->mem_free(ptr,usr);
}

static void ev_fuzz_install(void)
{
    ev_fuzz_saved_table=hdefaults_get_api_table();
    ev_fuzz_table=*ev_fuzz_saved_table;
    ev_fuzz_table.mem_alloc=ev_fuzz_alloc;
    ev_fuzz_table.mem_free=ev_fuzz_free;
    hdefaults_set_api_table(&ev_fuzz_table);
}

static void ev_fuzz_restore(void)
{
    ev_fuzz_fail_active=false;
    if(ev_fuzz_saved_table!=NULL)
    {
        hdefaults_set_api_table(ev_fuzz_saved_table);
        ev_fuzz_saved_table=NULL;
    }
}

static void ev_fuzz_arm(size_t fail_at)
{
    ev_fuzz_alloc_index=0U;
    ev_fuzz_fail_at=fail_at;
    ev_fuzz_failed=false;
    ev_fuzz_fail_active=true;
}

static void ev_fuzz_disarm(void)
{
    ev_fuzz_fail_active=false;
}

static bool ev_fuzz_decode_hex(const char *hex,std::vector<uint8_t> &output)
{
    if(hex==NULL)
    {
        return false;
    }
    size_t length=strlen(hex);
    if((length%2U)!=0U)
    {
        return false;
    }
    output.assign(length/2U,0U);
    for(size_t i=0; i<output.size(); i++)
    {
        unsigned int value=0;
        if(sscanf(&hex[i*2U],"%2x",&value)!=1)
        {
            output.clear();
            return false;
        }
        output[i]=(uint8_t)value;
    }
    return true;
}

static std::vector<uint8_t> ev_fuzz_bytes(const char *hex)
{
    std::vector<uint8_t> output;
    if(!ev_fuzz_decode_hex(hex,output))
    {
        output.clear();
    }
    return output;
}

static bool ev_fuzz_zero_enveloped(const hpkcs7_enveloped_data_t *data)
{
    return (data->version==0U) && !data->has_originator_info
           && (data->recipient_infos.items==NULL) && (data->recipient_infos.count==0U)
           && (data->encrypted_content_info.content_type.data==NULL)
           && (data->encrypted_content_info.content_encryption_algorithm.algorithm.data==NULL)
           && !data->encrypted_content_info.has_encrypted_content
           && (data->encrypted_content_info.encrypted_content==NULL)
           && !data->has_unprotected_attributes;
}

static bool ev_fuzz_zero_auth(const hpkcs7_auth_enveloped_data_t *data)
{
    return (data->version==0U) && !data->has_originator_info
           && (data->recipient_infos.items==NULL) && (data->recipient_infos.count==0U)
           && (data->encrypted_content_info.content_type.data==NULL)
           && !data->encrypted_content_info.has_encrypted_content
           && !data->has_auth_attributes && (data->mac==NULL)
           && !data->has_unprotected_attributes;
}

static bool ev_fuzz_zero_encrypted(const hpkcs7_encrypted_data_t *data)
{
    return (data->version==0U)
           && (data->encrypted_content_info.content_type.data==NULL)
           && !data->encrypted_content_info.has_encrypted_content
           && (data->encrypted_content_info.encrypted_content==NULL)
           && !data->has_unprotected_attributes;
}

static bool ev_fuzz_buffer_untouched(const std::vector<uint8_t> &buffer,uint8_t value)
{
    for(size_t i=0; i<buffer.size(); i++)
    {
        if(buffer[i]!=value)
        {
            return false;
        }
    }
    return true;
}

static bool ev_fuzz_parse_enveloped_alloc(const std::vector<uint8_t> &der)
{
    bool ok=true;
    bool saw_failure=false;
    bool completed=false;
    for(size_t fail_at=0U; (fail_at<256U) && !completed; fail_at++)
    {
        hpkcs7_enveloped_data_t data;
        memset(&data,0xAA,sizeof(data));
        ev_fuzz_arm(fail_at);
        hpkcs7_status_t status=hpkcs7_enveloped_data_parse(der.data(),der.size(),NULL,&data);
        ev_fuzz_disarm();
        if(status==HPKCS7_OK)
        {
            completed=true;
            ok=ok && (data.recipient_infos.count==1U)
                    && data.encrypted_content_info.has_encrypted_content;
            hpkcs7_enveloped_data_free(&data);
        }
        else
        {
            if(ev_fuzz_failed)
            {
                saw_failure=true;
            }
            if((status!=HPKCS7_ERROR_ALLOCATION) || !ev_fuzz_zero_enveloped(&data))
            {
                printf("hpkcs7_enveloped_fuzz: enveloped parse fail status=%d at=%zu\r\n",
                       (int)status,fail_at);
                hpkcs7_enveloped_data_free(&data);
                ev_fuzz_restore();
                return false;
            }
            hpkcs7_enveloped_data_free(&data);
        }
    }
    if(!completed || !saw_failure)
    {
        printf("hpkcs7_enveloped_fuzz: enveloped parse loop incomplete=%d saw=%d\r\n",
               (int)completed,(int)saw_failure);
        ok=false;
    }
    return ok;
}

static bool ev_fuzz_parse_auth_alloc(const std::vector<uint8_t> &der)
{
    bool ok=true;
    bool saw_failure=false;
    bool completed=false;
    for(size_t fail_at=0U; (fail_at<256U) && !completed; fail_at++)
    {
        hpkcs7_auth_enveloped_data_t data;
        memset(&data,0xAA,sizeof(data));
        ev_fuzz_arm(fail_at);
        hpkcs7_status_t status=hpkcs7_auth_enveloped_data_parse(der.data(),der.size(),NULL,&data);
        ev_fuzz_disarm();
        if(status==HPKCS7_OK)
        {
            completed=true;
            ok=ok && (data.recipient_infos.count==1U) && (data.mac_length>0U)
                    && data.encrypted_content_info.has_encrypted_content;
            hpkcs7_auth_enveloped_data_free(&data);
        }
        else
        {
            if(ev_fuzz_failed)
            {
                saw_failure=true;
            }
            if((status!=HPKCS7_ERROR_ALLOCATION) || !ev_fuzz_zero_auth(&data))
            {
                printf("hpkcs7_enveloped_fuzz: auth parse fail status=%d at=%zu\r\n",
                       (int)status,fail_at);
                hpkcs7_auth_enveloped_data_free(&data);
                ev_fuzz_restore();
                return false;
            }
            hpkcs7_auth_enveloped_data_free(&data);
        }
    }
    if(!completed || !saw_failure)
    {
        printf("hpkcs7_enveloped_fuzz: auth parse loop incomplete=%d saw=%d\r\n",
               (int)completed,(int)saw_failure);
        ok=false;
    }
    return ok;
}

static bool ev_fuzz_parse_encrypted_alloc(const std::vector<uint8_t> &der)
{
    bool ok=true;
    bool saw_failure=false;
    bool completed=false;
    for(size_t fail_at=0U; (fail_at<128U) && !completed; fail_at++)
    {
        hpkcs7_encrypted_data_t data;
        memset(&data,0xAA,sizeof(data));
        ev_fuzz_arm(fail_at);
        hpkcs7_status_t status=hpkcs7_encrypted_data_parse(der.data(),der.size(),NULL,&data);
        ev_fuzz_disarm();
        if(status==HPKCS7_OK)
        {
            completed=true;
            ok=ok && data.encrypted_content_info.has_encrypted_content
                    && (data.encrypted_content_info.encrypted_content_length>0U);
            hpkcs7_encrypted_data_free(&data);
        }
        else
        {
            if(ev_fuzz_failed)
            {
                saw_failure=true;
            }
            if((status!=HPKCS7_ERROR_ALLOCATION) || !ev_fuzz_zero_encrypted(&data))
            {
                printf("hpkcs7_enveloped_fuzz: encrypted parse fail status=%d at=%zu\r\n",
                       (int)status,fail_at);
                hpkcs7_encrypted_data_free(&data);
                ev_fuzz_restore();
                return false;
            }
            hpkcs7_encrypted_data_free(&data);
        }
    }
    if(!completed || !saw_failure)
    {
        printf("hpkcs7_enveloped_fuzz: encrypted parse loop incomplete=%d saw=%d\r\n",
               (int)completed,(int)saw_failure);
        ok=false;
    }
    return ok;
}

static bool ev_fuzz_pem_alloc(const std::vector<uint8_t> &pem)
{
    bool ok=true;
    bool saw_failure=false;
    bool completed=false;
    for(size_t fail_at=0U; (fail_at<256U) && !completed; fail_at++)
    {
        hpkcs7_enveloped_data_t data;
        memset(&data,0xAA,sizeof(data));
        ev_fuzz_arm(fail_at);
        hpkcs7_status_t status=hpkcs7_enveloped_data_parse_pem(pem.data(),pem.size(),"CMS",NULL,&data);
        ev_fuzz_disarm();
        if(status==HPKCS7_OK)
        {
            completed=true;
            ok=ok && (data.recipient_infos.count==1U);
            hpkcs7_enveloped_data_free(&data);
        }
        else
        {
            if(ev_fuzz_failed)
            {
                saw_failure=true;
            }
            if((status!=HPKCS7_ERROR_ALLOCATION) || !ev_fuzz_zero_enveloped(&data))
            {
                printf("hpkcs7_enveloped_fuzz: pem parse fail status=%d at=%zu\r\n",
                       (int)status,fail_at);
                hpkcs7_enveloped_data_free(&data);
                ev_fuzz_restore();
                return false;
            }
            hpkcs7_enveloped_data_free(&data);
        }
    }
    if(!completed || !saw_failure)
    {
        printf("hpkcs7_enveloped_fuzz: pem loop incomplete=%d saw=%d\r\n",
               (int)completed,(int)saw_failure);
        ok=false;
    }
    return ok;
}

static bool ev_fuzz_decrypt_alloc(const std::vector<uint8_t> &der,const hpkcs7_recipient_decrypt_options_t *options)
{
    static const uint8_t message[]="hello cms world";
    size_t message_length=sizeof(message)-1U;
    bool ok=true;
    bool saw_failure=false;
    bool completed=false;
    for(size_t fail_at=0U; (fail_at<512U) && !completed; fail_at++)
    {
        std::vector<uint8_t> plaintext(64U,0xA5U);
        size_t plaintext_length=0U;
        ev_fuzz_arm(fail_at);
        hpkcs7_status_t status=hpkcs7_enveloped_data_decrypt(der.data(),der.size(),options,
                                plaintext.data(),plaintext.size(),&plaintext_length,NULL);
        ev_fuzz_disarm();
        if(status==HPKCS7_OK)
        {
            completed=true;
            ok=ok && (plaintext_length==message_length)
                    && (memcmp(plaintext.data(),message,message_length)==0);
        }
        else
        {
            if(ev_fuzz_failed)
            {
                saw_failure=true;
            }
            if((status!=HPKCS7_ERROR_ALLOCATION)
                    || !ev_fuzz_buffer_untouched(plaintext,0xA5U) || (plaintext_length!=0U))
            {
                printf("hpkcs7_enveloped_fuzz: decrypt fail status=%d at=%zu\r\n",
                       (int)status,fail_at);
                ev_fuzz_restore();
                return false;
            }
        }
    }
    if(!completed || !saw_failure)
    {
        printf("hpkcs7_enveloped_fuzz: decrypt loop incomplete=%d saw=%d\r\n",
               (int)completed,(int)saw_failure);
        ok=false;
    }
    return ok;
}

static bool ev_fuzz_encrypt_alloc(const hpkcs7_enveloped_encrypt_params_t *params,
        const hpkcs7_recipient_decrypt_options_t *options)
{
    static const uint8_t message[]="hello cms world";
    size_t message_length=sizeof(message)-1U;
    size_t expected_length=0U;
    hpkcs7_status_t expected=hpkcs7_enveloped_data_encrypt(params,NULL,0U,&expected_length,NULL);
    if((expected!=HPKCS7_OK) || (expected_length==0U))
    {
        return false;
    }
    bool ok=true;
    bool saw_failure=false;
    bool completed=false;
    for(size_t fail_at=0U; (fail_at<512U) && !completed; fail_at++)
    {
        std::vector<uint8_t> output(expected_length,0xA5U);
        size_t actual=0U;
        ev_fuzz_arm(fail_at);
        hpkcs7_status_t status=hpkcs7_enveloped_data_encrypt(params,output.data(),output.size(),
                                &actual,NULL);
        ev_fuzz_disarm();
        if(status==HPKCS7_OK)
        {
            completed=true;
            ok=ok && (actual==expected_length);
            hpkcs7_recipient_decrypt_options_t local_options=*options;
            std::vector<uint8_t> plaintext(64U,0U);
            size_t plaintext_length=0U;
            hpkcs7_status_t decrypt_status=hpkcs7_enveloped_data_decrypt(output.data(),actual,
                    &local_options,plaintext.data(),plaintext.size(),&plaintext_length,NULL);
            ok=ok && (decrypt_status==HPKCS7_OK) && (plaintext_length==message_length)
                    && (memcmp(plaintext.data(),message,message_length)==0);
        }
        else
        {
            if(ev_fuzz_failed)
            {
                saw_failure=true;
            }
            if((status!=HPKCS7_ERROR_ALLOCATION) || !ev_fuzz_buffer_untouched(output,0xA5U))
            {
                printf("hpkcs7_enveloped_fuzz: encrypt fail status=%d at=%zu\r\n",
                       (int)status,fail_at);
                ev_fuzz_restore();
                return false;
            }
        }
    }
    if(!completed || !saw_failure)
    {
        printf("hpkcs7_enveloped_fuzz: encrypt loop incomplete=%d saw=%d\r\n",
               (int)completed,(int)saw_failure);
        ok=false;
    }
    return ok;
}

static uint64_t ev_fuzz_random(uint64_t *state)
{
    uint64_t value=*state;
    value^=value<<13;
    value^=value>>7;
    value^=value<<17;
    *state=value;
    return value;
}

static bool ev_fuzz_status_valid(hpkcs7_status_t status)
{
    return ((int)status<=0) && ((int)status>=-31);
}

static bool ev_fuzz_check_enveloped_encode(const hpkcs7_enveloped_data_t *data,const std::vector<uint8_t> &original)
{
    size_t length=0U;
    hpkcs7_status_t status=hpkcs7_enveloped_data_encode(data,NULL,0U,&length,NULL);
    if(status!=HPKCS7_OK)
    {
        return false;
    }
    std::vector<uint8_t> encoded(length,0U);
    size_t actual=length;
    status=hpkcs7_enveloped_data_encode(data,encoded.data(),encoded.size(),&actual,NULL);
    return (status==HPKCS7_OK) && (actual==original.size())
           && (memcmp(encoded.data(),original.data(),original.size())==0);
}

static bool ev_fuzz_check_auth_encode(const hpkcs7_auth_enveloped_data_t *data,const std::vector<uint8_t> &original)
{
    size_t length=0U;
    hpkcs7_status_t status=hpkcs7_auth_enveloped_data_encode(data,NULL,0U,&length,NULL);
    if(status!=HPKCS7_OK)
    {
        return false;
    }
    std::vector<uint8_t> encoded(length,0U);
    size_t actual=length;
    status=hpkcs7_auth_enveloped_data_encode(data,encoded.data(),encoded.size(),&actual,NULL);
    return (status==HPKCS7_OK) && (actual==original.size())
           && (memcmp(encoded.data(),original.data(),original.size())==0);
}

static bool ev_fuzz_check_encrypted_encode(const hpkcs7_encrypted_data_t *data,const std::vector<uint8_t> &original)
{
    size_t length=0U;
    hpkcs7_status_t status=hpkcs7_encrypted_data_encode(data,NULL,0U,&length,NULL);
    if(status!=HPKCS7_OK)
    {
        return false;
    }
    std::vector<uint8_t> encoded(length,0U);
    size_t actual=length;
    status=hpkcs7_encrypted_data_encode(data,encoded.data(),encoded.size(),&actual,NULL);
    return (status==HPKCS7_OK) && (actual==original.size())
           && (memcmp(encoded.data(),original.data(),original.size())==0);
}

int hpkcs7_enveloped_fuzz_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    std::vector<uint8_t> rsa_cbc=ev_fuzz_bytes(hpkcs7_env_vec_rsa_cbc);
    std::vector<uint8_t> rsa_gcm=ev_fuzz_bytes(hpkcs7_env_vec_rsa_gcm);
    std::vector<uint8_t> encrypted_der=ev_fuzz_bytes(hpkcs7_env_vec_encrypted_data);
    if(rsa_cbc.empty() || rsa_gcm.empty() || encrypted_der.empty())
    {
        printf("hpkcs7_enveloped_fuzz: vector decode failed\r\n");
        return 1;
    }
    std::vector<uint8_t> rsa_n=ev_fuzz_bytes(hpkcs7_env_vec_rsa_n);
    std::vector<uint8_t> rsa_e=ev_fuzz_bytes(hpkcs7_env_vec_rsa_e);
    std::vector<uint8_t> rsa_d=ev_fuzz_bytes(hpkcs7_env_vec_rsa_d);
    std::vector<uint8_t> rsa_cert=ev_fuzz_bytes(hpkcs7_env_vec_rsa_cert);
    if(rsa_n.empty() || rsa_e.empty() || rsa_d.empty() || rsa_cert.empty())
    {
        printf("hpkcs7_enveloped_fuzz: key decode failed\r\n");
        return 1;
    }
    hx509_private_key_t rsa_key;
    memset(&rsa_key,0,sizeof(rsa_key));
    rsa_key.rsa_n=rsa_n.data(); rsa_key.rsa_n_length=rsa_n.size();
    rsa_key.rsa_e=rsa_e.data(); rsa_key.rsa_e_length=rsa_e.size();
    rsa_key.rsa_d=rsa_d.data(); rsa_key.rsa_d_length=rsa_d.size();
    hpkcs7_recipient_decrypt_options_t decrypt_options;
    memset(&decrypt_options,0,sizeof(decrypt_options));
    decrypt_options.private_key=&rsa_key;
    std::vector<uint8_t> pem(4096U,0U);
    size_t pem_length=0U;
    hpkcs7_status_t pem_status=hpkcs7_pem_encode(rsa_cbc.data(),rsa_cbc.size(),"CMS",
                             pem.data(),pem.size(),&pem_length);
    if(pem_status!=HPKCS7_OK)
    {
        printf("hpkcs7_enveloped_fuzz: pem build failed\r\n");
        return 1;
    }
    pem.resize(pem_length);

    hpkcs7_enveloped_data_t check_enveloped;
    hpkcs7_auth_enveloped_data_t check_auth;
    hpkcs7_encrypted_data_t check_encrypted;
    ok=ok && (hpkcs7_enveloped_data_parse(rsa_cbc.data(),rsa_cbc.size(),NULL,&check_enveloped)==HPKCS7_OK);
    hpkcs7_enveloped_data_free(&check_enveloped);
    ok=ok && (hpkcs7_auth_enveloped_data_parse(rsa_gcm.data(),rsa_gcm.size(),NULL,&check_auth)==HPKCS7_OK);
    hpkcs7_auth_enveloped_data_free(&check_auth);
    ok=ok && (hpkcs7_encrypted_data_parse(encrypted_der.data(),encrypted_der.size(),NULL,&check_encrypted)==HPKCS7_OK);
    hpkcs7_encrypted_data_free(&check_encrypted);

    ev_fuzz_install();
    ok=ev_fuzz_parse_enveloped_alloc(rsa_cbc) && ok;
    ok=ev_fuzz_parse_auth_alloc(rsa_gcm) && ok;
    ok=ev_fuzz_parse_encrypted_alloc(encrypted_der) && ok;
    ok=ev_fuzz_pem_alloc(pem) && ok;
    ok=ev_fuzz_decrypt_alloc(rsa_cbc,&decrypt_options) && ok;
    ok=ev_fuzz_decrypt_alloc(rsa_gcm,&decrypt_options) && ok;
    {
        hpkcs7_recipient_encrypt_params_t recipient;
        memset(&recipient,0,sizeof(recipient));
        recipient.type=HPKCS7_RECIPIENT_INFO_KEY_TRANS;
        recipient.certificate=rsa_cert.data();
        recipient.certificate_length=rsa_cert.size();
        hpkcs7_enveloped_encrypt_params_t params;
        memset(&params,0,sizeof(params));
        params.cipher=HPKCS7_CONTENT_CIPHER_AES128_CBC;
        params.content=(const uint8_t *)"hello cms world";
        params.content_length=15U;
        params.recipients=&recipient;
        params.recipient_count=1U;
        ok=ev_fuzz_encrypt_alloc(&params,&decrypt_options) && ok;
    }
    ev_fuzz_restore();

    uint64_t state=0xD1B54A32D192ED03ULL;
    for(size_t iteration=0; iteration<2000U; iteration++)
    {
        uint8_t buffer[256];
        size_t length=(size_t)(ev_fuzz_random(&state)%sizeof(buffer));
        for(size_t i=0; i<length; i++)
        {
            buffer[i]=(uint8_t)ev_fuzz_random(&state);
        }
        hpkcs7_enveloped_data_t enveloped;
        memset(&enveloped,0xAA,sizeof(enveloped));
        hpkcs7_status_t status=hpkcs7_enveloped_data_parse(buffer,length,NULL,&enveloped);
        ok=ok && ev_fuzz_status_valid(status);
        if(status==HPKCS7_OK)
        {
            std::vector<uint8_t> input(buffer,buffer+length);
            ok=ok && ev_fuzz_check_enveloped_encode(&enveloped,input);
        }
        hpkcs7_enveloped_data_free(&enveloped);
        hpkcs7_auth_enveloped_data_t auth;
        memset(&auth,0xAA,sizeof(auth));
        status=hpkcs7_auth_enveloped_data_parse(buffer,length,NULL,&auth);
        ok=ok && ev_fuzz_status_valid(status);
        if(status==HPKCS7_OK)
        {
            std::vector<uint8_t> input(buffer,buffer+length);
            ok=ok && ev_fuzz_check_auth_encode(&auth,input);
        }
        hpkcs7_auth_enveloped_data_free(&auth);
        hpkcs7_encrypted_data_t encrypted;
        memset(&encrypted,0xAA,sizeof(encrypted));
        status=hpkcs7_encrypted_data_parse(buffer,length,NULL,&encrypted);
        ok=ok && ev_fuzz_status_valid(status);
        if(status==HPKCS7_OK)
        {
            std::vector<uint8_t> input(buffer,buffer+length);
            ok=ok && ev_fuzz_check_encrypted_encode(&encrypted,input);
        }
        hpkcs7_encrypted_data_free(&encrypted);
        hpkcs7_recipient_identifier_t identifier;
        hpkcs7_recipient_identifier_init(&identifier);
        status=hpkcs7_recipient_identifier_parse(buffer,length,NULL,&identifier);
        ok=ok && ev_fuzz_status_valid(status);
        hpkcs7_recipient_identifier_free(&identifier);
        hpkcs7_originator_identifier_t originator;
        hpkcs7_originator_identifier_init(&originator);
        status=hpkcs7_originator_identifier_parse(buffer,length,NULL,&originator);
        ok=ok && ev_fuzz_status_valid(status);
        hpkcs7_originator_identifier_free(&originator);
        hpkcs7_recipient_info_t recipient_info;
        hpkcs7_recipient_info_init(&recipient_info);
        status=hpkcs7_recipient_info_parse(buffer,length,NULL,&recipient_info);
        ok=ok && ev_fuzz_status_valid(status);
        hpkcs7_recipient_info_free(&recipient_info);
    }
    for(size_t iteration=0; iteration<600U; iteration++)
    {
        std::vector<uint8_t> mutated=rsa_cbc;
        uint64_t choice=ev_fuzz_random(&state)%4U;
        if(choice==0U && !mutated.empty())
        {
            size_t position=(size_t)(ev_fuzz_random(&state)%mutated.size());
            mutated[position]^=(uint8_t)(1U<<(ev_fuzz_random(&state)%8U));
        }
        else if(choice==1U && !mutated.empty())
        {
            mutated.resize((size_t)(ev_fuzz_random(&state)%(mutated.size()+1U)));
        }
        else if(choice==2U && mutated.size()<2048U)
        {
            size_t position=(size_t)(ev_fuzz_random(&state)%(mutated.size()+1U));
            mutated.insert(mutated.begin()+(std::ptrdiff_t)position,(uint8_t)ev_fuzz_random(&state));
        }
        else if(choice==3U && !mutated.empty())
        {
            size_t position=(size_t)(ev_fuzz_random(&state)%mutated.size());
            mutated.erase(mutated.begin()+(std::ptrdiff_t)position);
        }
        if(mutated.empty() || (mutated.size()>1024U))
        {
            continue;
        }
        hpkcs7_enveloped_data_t enveloped;
        memset(&enveloped,0xAA,sizeof(enveloped));
        hpkcs7_status_t status=hpkcs7_enveloped_data_parse(mutated.data(),mutated.size(),NULL,&enveloped);
        ok=ok && ev_fuzz_status_valid(status);
        if(status==HPKCS7_OK)
        {
            ok=ok && ev_fuzz_check_enveloped_encode(&enveloped,mutated);
        }
        hpkcs7_enveloped_data_free(&enveloped);
        if((iteration%4U)==0U)
        {
            std::vector<uint8_t> plaintext(64U,0xA5U);
            size_t plaintext_length=0U;
            status=hpkcs7_enveloped_data_decrypt(mutated.data(),mutated.size(),&decrypt_options,
                                                 plaintext.data(),plaintext.size(),&plaintext_length,NULL);
            ok=ok && ev_fuzz_status_valid(status);
            if(status!=HPKCS7_OK)
            {
                ok=ok && ev_fuzz_buffer_untouched(plaintext,0xA5U) && (plaintext_length==0U);
            }
        }
    }
    for(size_t iteration=0; iteration<400U; iteration++)
    {
        std::vector<uint8_t> mutated=rsa_gcm;
        size_t position=(size_t)(ev_fuzz_random(&state)%mutated.size());
        mutated[position]^=(uint8_t)(1U<<(ev_fuzz_random(&state)%8U));
        hpkcs7_auth_enveloped_data_t auth;
        memset(&auth,0xAA,sizeof(auth));
        hpkcs7_status_t status=hpkcs7_auth_enveloped_data_parse(mutated.data(),mutated.size(),NULL,&auth);
        ok=ok && ev_fuzz_status_valid(status);
        if(status==HPKCS7_OK)
        {
            ok=ok && ev_fuzz_check_auth_encode(&auth,mutated);
        }
        hpkcs7_auth_enveloped_data_free(&auth);
        if((iteration%4U)==0U)
        {
            std::vector<uint8_t> plaintext(64U,0xA5U);
            size_t plaintext_length=0U;
            status=hpkcs7_enveloped_data_decrypt(mutated.data(),mutated.size(),&decrypt_options,
                                                 plaintext.data(),plaintext.size(),&plaintext_length,NULL);
            ok=ok && ev_fuzz_status_valid(status);
            if(status!=HPKCS7_OK)
            {
                ok=ok && ev_fuzz_buffer_untouched(plaintext,0xA5U) && (plaintext_length==0U);
            }
        }
    }
    for(size_t iteration=0; iteration<400U; iteration++)
    {
        std::vector<uint8_t> mutated=encrypted_der;
        size_t position=(size_t)(ev_fuzz_random(&state)%mutated.size());
        mutated[position]^=(uint8_t)(1U<<(ev_fuzz_random(&state)%8U));
        hpkcs7_encrypted_data_t encrypted;
        memset(&encrypted,0xAA,sizeof(encrypted));
        hpkcs7_status_t status=hpkcs7_encrypted_data_parse(mutated.data(),mutated.size(),NULL,&encrypted);
        ok=ok && ev_fuzz_status_valid(status);
        if(status==HPKCS7_OK)
        {
            ok=ok && ev_fuzz_check_encrypted_encode(&encrypted,mutated);
        }
        hpkcs7_encrypted_data_free(&encrypted);
    }
    printf("hpkcs7_enveloped_fuzz_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpkcs7_enveloped_fuzz_test(argc,argv);
}
