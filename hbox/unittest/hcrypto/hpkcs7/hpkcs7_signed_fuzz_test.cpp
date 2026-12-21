/*
 * hbox 单元测试
 * PKCS#7/CMS SignedData固定种子模糊负样本与分配失败注入测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "hbox.h"
#include "hpkcs7_signed_test_vectors.h"

static const hdefaults_api_table_t *hs_fuzz_saved_table=NULL;
static hdefaults_api_table_t hs_fuzz_table;
static bool hs_fuzz_fail_active=false;
static size_t hs_fuzz_fail_at=0U;
static size_t hs_fuzz_alloc_index=0U;
static bool hs_fuzz_failed=false;

static void *hs_fuzz_alloc(size_t nBytes,void *usr)
{
    size_t index=hs_fuzz_alloc_index++;
    if(hs_fuzz_fail_active && (index==hs_fuzz_fail_at))
    {
        hs_fuzz_failed=true;
        return NULL;
    }
    return hs_fuzz_saved_table->mem_alloc(nBytes,usr);
}

static void hs_fuzz_free(void *ptr,void *usr)
{
    hs_fuzz_saved_table->mem_free(ptr,usr);
}

static void hs_fuzz_install(void)
{
    hs_fuzz_saved_table=hdefaults_get_api_table();
    hs_fuzz_table=*hs_fuzz_saved_table;
    hs_fuzz_table.mem_alloc=hs_fuzz_alloc;
    hs_fuzz_table.mem_free=hs_fuzz_free;
    hdefaults_set_api_table(&hs_fuzz_table);
}

static void hs_fuzz_restore(void)
{
    hs_fuzz_fail_active=false;
    if(hs_fuzz_saved_table!=NULL)
    {
        hdefaults_set_api_table(hs_fuzz_saved_table);
        hs_fuzz_saved_table=NULL;
    }
}

static void hs_fuzz_arm(size_t fail_at)
{
    hs_fuzz_alloc_index=0U;
    hs_fuzz_fail_at=fail_at;
    hs_fuzz_failed=false;
    hs_fuzz_fail_active=true;
}

static void hs_fuzz_disarm(void)
{
    hs_fuzz_fail_active=false;
}

static bool hs_fuzz_decode_hex(const char *hex,std::vector<uint8_t> &output)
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

static std::vector<uint8_t> hs_fuzz_bytes(const char *hex)
{
    std::vector<uint8_t> output;
    if(!hs_fuzz_decode_hex(hex,output))
    {
        output.clear();
    }
    return output;
}

static bool hs_fuzz_zero(const hpkcs7_signed_data_t *data)
{
    return (data->version==0) && (data->digest_algorithms.items==NULL) && (data->digest_algorithms.count==0)
           && (data->encapsulated_content_info.content_type.data==NULL)
           && (data->encapsulated_content_info.content_type.length==0)
           && !data->encapsulated_content_info.has_content
           && (data->encapsulated_content_info.content==NULL)
           && (data->encapsulated_content_info.content_length==0)
           && !data->has_certificates && (data->certificates.items==NULL) && (data->certificates.count==0)
           && !data->has_crls && (data->crls.items==NULL) && (data->crls.count==0)
           && (data->signer_infos==NULL) && (data->signer_info_count==0);
}

static bool hs_fuzz_parse_alloc_failures(const std::vector<uint8_t> &der)
{
    bool ok=true;
    bool saw_failure=false;
    bool completed=false;
    for(size_t fail_at=0U; (fail_at<128U) && !completed; fail_at++)
    {
        hpkcs7_signed_data_t data;
        memset(&data,0xAA,sizeof(data));
        hs_fuzz_arm(fail_at);
        hpkcs7_status_t status=hpkcs7_signed_data_parse(der.data(),der.size(),NULL,&data);
        hs_fuzz_disarm();
        if(status==HPKCS7_OK)
        {
            completed=true;
            ok=ok && (data.signer_info_count==1U) && data.has_certificates;
            hpkcs7_signed_data_free(&data);
        }
        else
        {
            if(hs_fuzz_failed)
            {
                saw_failure=true;
            }
            if((status!=HPKCS7_ERROR_ALLOCATION) || !hs_fuzz_zero(&data))
            {
                printf("hpkcs7_signed_fuzz: parse allocation fail status=%d at=%zu\r\n",(int)status,fail_at);
                ok=false;
                hpkcs7_signed_data_free(&data);
                hs_fuzz_restore();
                return false;
            }
            hpkcs7_signed_data_free(&data);
        }
    }
    if(!completed || !saw_failure)
    {
        printf("hpkcs7_signed_fuzz: parse allocation loop incomplete=%d saw=%d\r\n",(int)completed,(int)saw_failure);
        ok=false;
    }
    return ok;
}

static bool hs_fuzz_encode_alloc_failures(const std::vector<uint8_t> &der,const hpkcs7_signed_data_t *data)
{
    bool ok=true;
    bool saw_failure=false;
    bool completed=false;
    size_t expected_length=0U;
    hpkcs7_status_t expected_status=hpkcs7_signed_data_encode(data,NULL,0,&expected_length,NULL);
    if(expected_status!=HPKCS7_OK)
    {
        return false;
    }
    for(size_t fail_at=0U; (fail_at<256U) && !completed; fail_at++)
    {
        std::vector<uint8_t> output(expected_length,0xA5U);
        size_t output_length=0U;
        hs_fuzz_arm(fail_at);
        hpkcs7_status_t status=hpkcs7_signed_data_encode(data,output.data(),output.size(),&output_length,NULL);
        hs_fuzz_disarm();
        if(status==HPKCS7_OK)
        {
            completed=true;
            ok=ok && (output_length==der.size()) && (memcmp(output.data(),der.data(),der.size())==0);
        }
        else
        {
            if(hs_fuzz_failed)
            {
                saw_failure=true;
            }
            bool untouched=true;
            for(size_t i=0; i<output.size(); i++)
            {
                if(output[i]!=0xA5U)
                {
                    untouched=false;
                    break;
                }
            }
            if((status!=HPKCS7_ERROR_ALLOCATION) || !untouched)
            {
                printf("hpkcs7_signed_fuzz: encode allocation fail status=%d at=%zu untouched=%d\r\n",
                       (int)status,fail_at,(int)untouched);
                ok=false;
                hs_fuzz_restore();
                return false;
            }
        }
    }
    if(!completed || !saw_failure)
    {
        printf("hpkcs7_signed_fuzz: encode allocation loop incomplete=%d saw=%d\r\n",(int)completed,(int)saw_failure);
        ok=false;
    }
    return ok;
}

static bool hs_fuzz_verify_alloc_failures(const hpkcs7_signed_data_t *data)
{
    bool ok=true;
    bool saw_failure=false;
    bool completed=false;
    hpkcs7_signed_data_verify_options_t options;
    memset(&options,0,sizeof(options));
    for(size_t fail_at=0U; (fail_at<256U) && !completed; fail_at++)
    {
        hs_fuzz_arm(fail_at);
        hpkcs7_status_t status=hpkcs7_signed_data_verify(data,&options,NULL);
        hs_fuzz_disarm();
        if(status==HPKCS7_OK)
        {
            completed=true;
        }
        else
        {
            if(hs_fuzz_failed)
            {
                saw_failure=true;
            }
            if((status!=HPKCS7_ERROR_ALLOCATION) && (status!=HPKCS7_ERROR_INVALID_SIGNATURE))
            {
                printf("hpkcs7_signed_fuzz: verify allocation fail status=%d at=%zu\r\n",(int)status,fail_at);
                ok=false;
                hs_fuzz_restore();
                return false;
            }
        }
    }
    if(!completed || !saw_failure)
    {
        printf("hpkcs7_signed_fuzz: verify allocation loop incomplete=%d saw=%d\r\n",(int)completed,(int)saw_failure);
        ok=false;
    }
    return ok;
}

static bool hs_fuzz_sign_alloc_failures(void)
{
    bool ok=true;
    std::vector<uint8_t> n,d,ncert;
    if(!hs_fuzz_decode_hex(hpkcs7_vec_rsa_n,n) || !hs_fuzz_decode_hex(hpkcs7_vec_rsa_d,d)
            || !hs_fuzz_decode_hex(hpkcs7_vec_rsa_cert,ncert))
    {
        return false;
    }
    hx509_private_key_t key;
    memset(&key,0,sizeof(key));
    key.rsa_n=n.data();
    key.rsa_n_length=n.size();
    key.rsa_d=d.data();
    key.rsa_d_length=d.size();
    static const char message[]="hello cms\n";
    static const uint8_t content_type_oid[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x01};
    hpkcs7_signer_params_t signer_params;
    memset(&signer_params,0,sizeof(signer_params));
    signer_params.certificate=ncert.data();
    signer_params.certificate_length=ncert.size();
    signer_params.private_key=&key;
    signer_params.signature_algorithm=HX509_SIGNATURE_ALGORITHM_RSA_SHA256;
    signer_params.digest_algorithm=HX509_DIGEST_ALGORITHM_SHA256;
    hpkcs7_signed_data_sign_params_t params;
    memset(&params,0,sizeof(params));
    params.content_type=content_type_oid;
    params.content_type_length=sizeof(content_type_oid);
    params.content=(const uint8_t *)message;
    params.content_length=sizeof(message)-1;
    params.signers=&signer_params;
    params.signer_count=1;
    bool saw_failure=false;
    bool completed=false;
    for(size_t fail_at=0U; (fail_at<256U) && !completed; fail_at++)
    {
        hpkcs7_signed_data_t signed_data;
        memset(&signed_data,0xAA,sizeof(signed_data));
        hs_fuzz_arm(fail_at);
        hpkcs7_status_t status=hpkcs7_signed_data_sign(&params,&signed_data,NULL);
        hs_fuzz_disarm();
        if(status==HPKCS7_OK)
        {
            completed=true;
            ok=ok && (signed_data.signer_info_count==1U);
            hpkcs7_signed_data_free(&signed_data);
        }
        else
        {
            if(hs_fuzz_failed)
            {
                saw_failure=true;
            }
            if(((status!=HPKCS7_ERROR_ALLOCATION) && (status!=HPKCS7_ERROR_SIGNING_FAILED))
                    || !hs_fuzz_zero(&signed_data))
            {
                printf("hpkcs7_signed_fuzz: sign allocation fail status=%d at=%zu\r\n",(int)status,fail_at);
                ok=false;
                hpkcs7_signed_data_free(&signed_data);
                hs_fuzz_restore();
                return false;
            }
            hpkcs7_signed_data_free(&signed_data);
        }
    }
    if(!completed || !saw_failure)
    {
        printf("hpkcs7_signed_fuzz: sign allocation loop incomplete=%d saw=%d\r\n",(int)completed,(int)saw_failure);
        ok=false;
    }
    return ok;
}

static bool hs_fuzz_mutation_negative(void)
{
    bool ok=true;
    static const char *sample_hexes[]=
    {
        hpkcs7_vec_rsa_att,
        hpkcs7_vec_rsa_pss_att,
        hpkcs7_vec_rsa_noattr_att,
        hpkcs7_vec_rsa_det,
        hpkcs7_vec_ec_att,
        hpkcs7_vec_multi_att
    };
    static const char message[]="hello cms\n";
    uint32_t state=0x13579BDFU;
    for(size_t sample=0; sample<(sizeof(sample_hexes)/sizeof(sample_hexes[0])); sample++)
    {
        std::vector<uint8_t> base=hs_fuzz_bytes(sample_hexes[sample]);
        if(base.empty())
        {
            ok=false;
            continue;
        }
        hpkcs7_signed_data_t data;
        hpkcs7_status_t status=hpkcs7_signed_data_parse(base.data(),base.size(),NULL,&data);
        if(status!=HPKCS7_OK)
        {
            printf("hpkcs7_signed_fuzz: baseline parse failed sample=%zu\r\n",sample);
            ok=false;
            continue;
        }
        hpkcs7_signed_data_verify_options_t options;
        memset(&options,0,sizeof(options));
        options.detached_content=(const uint8_t *)message;
        options.detached_content_length=sizeof(message)-1;
        if(hpkcs7_signed_data_verify(&data,&options,NULL)!=HPKCS7_OK)
        {
            printf("hpkcs7_signed_fuzz: baseline verify failed sample=%zu\r\n",sample);
            ok=false;
        }
        hpkcs7_signed_data_free(&data);
        size_t cut_limit=base.size()<768U?base.size():768U;
        for(size_t cut=0U; cut<cut_limit; cut++)
        {
            hpkcs7_signed_data_t truncated;
            memset(&truncated,0xAA,sizeof(truncated));
            hpkcs7_status_t cut_status=hpkcs7_signed_data_parse(base.data(),cut,NULL,&truncated);
            if((cut_status==HPKCS7_OK) || !hs_fuzz_zero(&truncated))
            {
                printf("hpkcs7_signed_fuzz: truncation not rejected sample=%zu cut=%zu status=%d\r\n",
                       sample,cut,(int)cut_status);
                ok=false;
                hpkcs7_signed_data_free(&truncated);
                break;
            }
            hpkcs7_signed_data_free(&truncated);
        }
        for(size_t round=0U; round<300U; round++)
        {
            state=state*1664525U+1013904223U;
            std::vector<uint8_t> mutated=base;
            unsigned int mode=(state>>16U)%4U;
            if(mode==0U)
            {
                state=state*1664525U+1013904223U;
                if(!mutated.empty())
                {
                    size_t index=(state>>8U)%mutated.size();
                    state=state*1664525U+1013904223U;
                    mutated[index]^=(uint8_t)(1U+(state&0x7FU));
                }
            }
            else if(mode==1U)
            {
                state=state*1664525U+1013904223U;
                size_t length=(state>>8U)%(mutated.size()+1U);
                mutated.resize(length);
            }
            else if(mode==2U)
            {
                state=state*1664525U+1013904223U;
                mutated.push_back((uint8_t)(state>>24U));
            }
            else
            {
                state=state*1664525U+1013904223U;
                if(!mutated.empty())
                {
                    size_t index=(state>>8U)%mutated.size();
                    state=state*1664525U+1013904223U;
                    mutated[index]=(uint8_t)(state>>16U);
                }
            }
            hpkcs7_signed_data_t parsed;
            memset(&parsed,0xAA,sizeof(parsed));
            hpkcs7_status_t parsed_status=hpkcs7_signed_data_parse(mutated.data(),mutated.size(),NULL,&parsed);
            if(parsed_status==HPKCS7_OK)
            {
                size_t encoded_length=0U;
                hpkcs7_status_t encoded_status=hpkcs7_signed_data_encode(&parsed,NULL,0,&encoded_length,NULL);
                if((encoded_status==HPKCS7_OK) && (encoded_length>0U) && (encoded_length<=(4U*1024U*1024U)))
                {
                    std::vector<uint8_t> encoded(encoded_length);
                    (void)hpkcs7_signed_data_encode(&parsed,encoded.data(),encoded.size(),&encoded_length,NULL);
                }
                (void)hpkcs7_signed_data_verify(&parsed,&options,NULL);
            }
            else if(!hs_fuzz_zero(&parsed))
            {
                printf("hpkcs7_signed_fuzz: mutation parse failure not zero sample=%zu status=%d\r\n",
                       sample,(int)parsed_status);
                ok=false;
            }
            hpkcs7_signed_data_free(&parsed);
        }
    }
    return ok;
}

int hpkcs7_signed_fuzz_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=hs_fuzz_mutation_negative() && ok;
    std::vector<uint8_t> base=hs_fuzz_bytes(hpkcs7_vec_rsa_att);
    hpkcs7_signed_data_t parsed;
    hpkcs7_status_t status=hpkcs7_signed_data_parse(base.data(),base.size(),NULL,&parsed);
    if(status!=HPKCS7_OK)
    {
        printf("hpkcs7_signed_fuzz: parse valid failed\r\n");
        return 1;
    }
    hs_fuzz_install();
    ok=hs_fuzz_parse_alloc_failures(base) && ok;
    ok=hs_fuzz_encode_alloc_failures(base,&parsed) && ok;
    ok=hs_fuzz_verify_alloc_failures(&parsed) && ok;
    ok=hs_fuzz_sign_alloc_failures() && ok;
    hs_fuzz_restore();
    hpkcs7_signed_data_free(&parsed);
    printf("hpkcs7_signed_fuzz_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpkcs7_signed_fuzz_test(argc,argv);
}
