/*
 * hbox 单元测试
 * PKCS#7/CMS固定种子模糊测试与分配失败注入测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "hbox.h"

static const hdefaults_api_table_t *hp_fuzz_saved_table=NULL;
static hdefaults_api_table_t hp_fuzz_table;
static bool hp_fuzz_fail_active=false;
static size_t hp_fuzz_fail_at=0;
static size_t hp_fuzz_alloc_index=0;
static bool hp_fuzz_failed=false;

static void *hp_fuzz_alloc(size_t nBytes,void *usr)
{
    size_t index=hp_fuzz_alloc_index++;
    if(hp_fuzz_fail_active && (index==hp_fuzz_fail_at))
    {
        hp_fuzz_failed=true;
        return NULL;
    }
    return hp_fuzz_saved_table->mem_alloc(nBytes,usr);
}

static void hp_fuzz_free(void *ptr,void *usr)
{
    hp_fuzz_saved_table->mem_free(ptr,usr);
}

static void hp_fuzz_install_failure(void)
{
    hp_fuzz_saved_table=hdefaults_get_api_table();
    hp_fuzz_table=*hp_fuzz_saved_table;
    hp_fuzz_table.mem_alloc=hp_fuzz_alloc;
    hp_fuzz_table.mem_free=hp_fuzz_free;
    hdefaults_set_api_table(&hp_fuzz_table);
}

static void hp_fuzz_restore_failure(void)
{
    hp_fuzz_fail_active=false;
    if(hp_fuzz_saved_table!=NULL)
    {
        hdefaults_set_api_table(hp_fuzz_saved_table);
        hp_fuzz_saved_table=NULL;
    }
}

static void hp_fuzz_arm(size_t fail_at)
{
    hp_fuzz_alloc_index=0;
    hp_fuzz_fail_at=fail_at;
    hp_fuzz_failed=false;
    hp_fuzz_fail_active=true;
}

static void hp_fuzz_disarm(void)
{
    hp_fuzz_fail_active=false;
}

static bool hp_fuzz_decode_hex(const char *hex,std::vector<uint8_t> &output)
{
    size_t length=strlen(hex);
    if((length%2)!=0)
    {
        return false;
    }
    output.resize(length/2);
    for(size_t i=0; i<output.size(); i++)
    {
        unsigned int value=0;
        if(sscanf(&hex[i*2],"%2x",&value)!=1)
        {
            return false;
        }
        output[i]=(uint8_t)value;
    }
    return true;
}

static bool hp_fuzz_is_zero_struct(const hpkcs7_content_info_t *info)
{
    return (info->content_type.data==NULL) && (info->content_type.length==0)
           && (info->known_type==HPKCS7_CONTENT_TYPE_UNKNOWN) && !info->has_content
           && (info->content==NULL) && (info->content_length==0)
           && (info->data==NULL) && (info->data_length==0);
}

static bool hp_fuzz_test_allocation_failures(const std::vector<uint8_t> &data_der,const std::vector<uint8_t> &attributes_der,const std::vector<uint8_t> &algorithm_der,const std::vector<uint8_t> &cert_set_der,const std::vector<uint8_t> &rev_set_der,const char *data_pem)
{
    bool ok=true;
    bool saw_failure=false;
    bool completed=false;
    for(size_t fail_at=0; fail_at<64 && !completed; fail_at++)
    {
        hpkcs7_content_info_t info;
        memset(&info,0xAA,sizeof(info));
        hp_fuzz_arm(fail_at);
        hpkcs7_status_t status=hpkcs7_content_info_parse(data_der.data(),data_der.size(),NULL,&info);
        hp_fuzz_disarm();
        if(status==HPKCS7_OK)
        {
            completed=true;
            ok=ok && (info.data_length==5) && (info.content_length>0);
            hpkcs7_content_info_free(&info);
        }
        else
        {
            if(hp_fuzz_failed)
            {
                saw_failure=true;
            }
            if((status!=HPKCS7_ERROR_ALLOCATION) || !hp_fuzz_is_zero_struct(&info))
            {
                printf("hpkcs7_fuzz: allocation failure content_info status=%d\r\n",(int)status);
                ok=false;
                hp_fuzz_restore_failure();
                return false;
            }
            hpkcs7_content_info_free(&info);
        }
    }
    ok=ok && completed && saw_failure;

    saw_failure=false;
    completed=false;
    for(size_t fail_at=0; fail_at<64 && !completed; fail_at++)
    {
        hpkcs7_content_info_t info;
        memset(&info,0, sizeof(info));
        hp_fuzz_arm(fail_at);
        hpkcs7_status_t status=hpkcs7_content_info_set_data(&info,(const uint8_t *)"hello",5,NULL);
        hp_fuzz_disarm();
        if(status==HPKCS7_OK)
        {
            completed=true;
            ok=ok && (info.data_length==5);
            hpkcs7_content_info_free(&info);
        }
        else
        {
            if(hp_fuzz_failed)
            {
                saw_failure=true;
            }
            if((status!=HPKCS7_ERROR_ALLOCATION) || !hp_fuzz_is_zero_struct(&info))
            {
                printf("hpkcs7_fuzz: allocation failure set_data status=%d\r\n",(int)status);
                ok=false;
                hpkcs7_content_info_free(&info);
                hp_fuzz_restore_failure();
                return false;
            }
            hpkcs7_content_info_free(&info);
        }
    }
    ok=ok && completed && saw_failure;

    saw_failure=false;
    completed=false;
    for(size_t fail_at=0; fail_at<128 && !completed; fail_at++)
    {
        hpkcs7_attributes_t attributes;
        memset(&attributes,0xAA,sizeof(attributes));
        hp_fuzz_arm(fail_at);
        hpkcs7_status_t status=hpkcs7_attributes_parse(attributes_der.data(),attributes_der.size(),NULL,&attributes);
        hp_fuzz_disarm();
        if(status==HPKCS7_OK)
        {
            completed=true;
            ok=ok && (attributes.count==2);
            hpkcs7_attributes_free(&attributes);
        }
        else
        {
            if(hp_fuzz_failed)
            {
                saw_failure=true;
            }
            if((status!=HPKCS7_ERROR_ALLOCATION) || (attributes.items!=NULL) || (attributes.count!=0))
            {
                printf("hpkcs7_fuzz: allocation failure attributes status=%d\r\n",(int)status);
                ok=false;
                hpkcs7_attributes_free(&attributes);
                hp_fuzz_restore_failure();
                return false;
            }
            hpkcs7_attributes_free(&attributes);
        }
    }
    ok=ok && completed && saw_failure;

    saw_failure=false;
    completed=false;
    for(size_t fail_at=0; fail_at<64 && !completed; fail_at++)
    {
        hpkcs7_algorithm_identifier_t algorithm;
        memset(&algorithm,0xAA,sizeof(algorithm));
        hp_fuzz_arm(fail_at);
        hpkcs7_status_t status=hpkcs7_algorithm_identifier_parse(algorithm_der.data(),algorithm_der.size(),&algorithm,NULL);
        hp_fuzz_disarm();
        if(status==HPKCS7_OK)
        {
            completed=true;
            ok=ok && algorithm.has_parameters;
            hpkcs7_algorithm_identifier_free(&algorithm);
        }
        else
        {
            if(hp_fuzz_failed)
            {
                saw_failure=true;
            }
            if((status!=HPKCS7_ERROR_ALLOCATION) || (algorithm.algorithm.data!=NULL) || (algorithm.algorithm.length!=0) || (algorithm.parameters!=NULL) || (algorithm.parameters_length!=0) || algorithm.has_parameters)
            {
                printf("hpkcs7_fuzz: allocation failure algorithm status=%d\r\n",(int)status);
                ok=false;
                hpkcs7_algorithm_identifier_free(&algorithm);
                hp_fuzz_restore_failure();
                return false;
            }
            hpkcs7_algorithm_identifier_free(&algorithm);
        }
    }
    ok=ok && completed && saw_failure;

    saw_failure=false;
    completed=false;
    for(size_t fail_at=0; fail_at<64 && !completed; fail_at++)
    {
        hpkcs7_certificate_set_t set;
        memset(&set,0xAA,sizeof(set));
        hp_fuzz_arm(fail_at);
        hpkcs7_status_t status=hpkcs7_certificate_set_parse(cert_set_der.data(),cert_set_der.size(),NULL,&set);
        hp_fuzz_disarm();
        if(status==HPKCS7_OK)
        {
            completed=true;
            ok=ok && (set.count==2);
            hpkcs7_certificate_set_free(&set);
        }
        else
        {
            if(hp_fuzz_failed)
            {
                saw_failure=true;
            }
            if((status!=HPKCS7_ERROR_ALLOCATION) || (set.items!=NULL) || (set.count!=0))
            {
                printf("hpkcs7_fuzz: allocation failure certificate_set status=%d\r\n",(int)status);
                ok=false;
                hpkcs7_certificate_set_free(&set);
                hp_fuzz_restore_failure();
                return false;
            }
            hpkcs7_certificate_set_free(&set);
        }
    }
    ok=ok && completed && saw_failure;

    saw_failure=false;
    completed=false;
    for(size_t fail_at=0; fail_at<64 && !completed; fail_at++)
    {
        hpkcs7_revocation_set_t set;
        memset(&set,0xAA,sizeof(set));
        hp_fuzz_arm(fail_at);
        hpkcs7_status_t status=hpkcs7_revocation_set_parse(rev_set_der.data(),rev_set_der.size(),NULL,&set);
        hp_fuzz_disarm();
        if(status==HPKCS7_OK)
        {
            completed=true;
            ok=ok && (set.count==2);
            hpkcs7_revocation_set_free(&set);
        }
        else
        {
            if(hp_fuzz_failed)
            {
                saw_failure=true;
            }
            if((status!=HPKCS7_ERROR_ALLOCATION) || (set.items!=NULL) || (set.count!=0))
            {
                printf("hpkcs7_fuzz: allocation failure revocation_set status=%d\r\n",(int)status);
                ok=false;
                hpkcs7_revocation_set_free(&set);
                hp_fuzz_restore_failure();
                return false;
            }
            hpkcs7_revocation_set_free(&set);
        }
    }
    ok=ok && completed && saw_failure;

    saw_failure=false;
    completed=false;
    for(size_t fail_at=0; fail_at<128 && !completed; fail_at++)
    {
        hpkcs7_content_info_t info;
        memset(&info,0xAA,sizeof(info));
        hp_fuzz_arm(fail_at);
        hpkcs7_status_t status=hpkcs7_content_info_parse_pem((const uint8_t *)data_pem,strlen(data_pem),"CMS",NULL,&info);
        hp_fuzz_disarm();
        if(status==HPKCS7_OK)
        {
            completed=true;
            ok=ok && (info.data_length==5);
            hpkcs7_content_info_free(&info);
        }
        else
        {
            if(hp_fuzz_failed)
            {
                saw_failure=true;
            }
            if((status!=HPKCS7_ERROR_ALLOCATION) || !hp_fuzz_is_zero_struct(&info))
            {
                printf("hpkcs7_fuzz: allocation failure pem status=%d\r\n",(int)status);
                ok=false;
                hpkcs7_content_info_free(&info);
                hp_fuzz_restore_failure();
                return false;
            }
            hpkcs7_content_info_free(&info);
        }
    }
    ok=ok && completed && saw_failure;
    return ok;
}

static uint64_t hp_fuzz_random(uint64_t *state)
{
    uint64_t value=*state;
    value^=value<<13;
    value^=value>>7;
    value^=value<<17;
    *state=value;
    return value;
}

static bool hp_fuzz_status_valid(hpkcs7_status_t status)
{
    return ((int)status<=0) && ((int)status>=(int)HPKCS7_ERROR_KEY_AGREEMENT_FAILED);
}

int hpkcs7_fuzz_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    std::vector<uint8_t> data_der;
    std::vector<uint8_t> attributes_der;
    std::vector<uint8_t> algorithm_der;
    std::vector<uint8_t> cert_set_der;
    std::vector<uint8_t> rev_set_der;
    if(!hp_fuzz_decode_hex("301406092a864886f70d010701a007040568656c6c6f",data_der)
            || !hp_fuzz_decode_hex("312d301106092a864886f70d01090431040402aabb301806092a864886f70d010903310b06092a864886f70d010701",attributes_der)
            || !hp_fuzz_decode_hex("300d06092a864886f70d0101010500",algorithm_der)
            || !hp_fuzz_decode_hex("a00a3003020101a003020101",cert_set_der)
            || !hp_fuzz_decode_hex("a10a3003020101a103020101",rev_set_der))
    {
        printf("hpkcs7_fuzz: vector decode failed\r\n");
        return 1;
    }
    const char *data_pem="-----BEGIN CMS-----\nMBQGCSqGSIb3DQEHAaAHBAVoZWxsbw==\n-----END CMS-----\n";

    hpkcs7_content_info_t check_info;
    hpkcs7_content_info_init(&check_info);
    ok=ok && (hpkcs7_content_info_parse(data_der.data(),data_der.size(),NULL,&check_info)==HPKCS7_OK);
    hpkcs7_content_info_free(&check_info);

    hp_fuzz_install_failure();
    ok=ok && hp_fuzz_test_allocation_failures(data_der,attributes_der,algorithm_der,cert_set_der,rev_set_der,data_pem);
    hp_fuzz_restore_failure();

    /* 固定种子随机字节 */
    uint64_t state=0x9E3779B97F4A7C15ULL;
    for(size_t iteration=0; iteration<3000; iteration++)
    {
        uint8_t buffer[256];
        size_t length=(size_t)(hp_fuzz_random(&state)%sizeof(buffer));
        for(size_t i=0; i<length; i++)
        {
            buffer[i]=(uint8_t)hp_fuzz_random(&state);
        }
        hpkcs7_status_t status=hpkcs7_der_validate(buffer,length,NULL);
        ok=ok && hp_fuzz_status_valid(status);
        status=hpkcs7_ber_validate(buffer,length,NULL);
        ok=ok && hp_fuzz_status_valid(status);
        hpkcs7_tlv_t tlv;
        size_t consumed=0;
        status=hpkcs7_tlv_parse(buffer,length,HPKCS7_ASN1_DER,NULL,&tlv,&consumed);
        ok=ok && hp_fuzz_status_valid(status);
        status=hpkcs7_tlv_parse(buffer,length,HPKCS7_ASN1_BER,NULL,&tlv,&consumed);
        ok=ok && hp_fuzz_status_valid(status);

        hpkcs7_content_info_t info;
        memset(&info,0xAA,sizeof(info));
        status=hpkcs7_content_info_parse(buffer,length,NULL,&info);
        ok=ok && hp_fuzz_status_valid(status);
        if(status==HPKCS7_OK)
        {
            uint8_t encoded[512];
            size_t encoded_length=0;
            status=hpkcs7_content_info_encode(&info,encoded,sizeof(encoded),&encoded_length,NULL);
            ok=ok && (status==HPKCS7_OK) && (encoded_length==length) && (memcmp(encoded,buffer,length)==0);
        }
        hpkcs7_content_info_free(&info);

        hpkcs7_attributes_t attributes;
        memset(&attributes,0xAA,sizeof(attributes));
        status=hpkcs7_attributes_parse(buffer,length,NULL,&attributes);
        ok=ok && hp_fuzz_status_valid(status);
        hpkcs7_attributes_free(&attributes);

        hpkcs7_algorithm_identifier_t algorithm;
        memset(&algorithm,0xAA,sizeof(algorithm));
        status=hpkcs7_algorithm_identifier_parse(buffer,length,&algorithm,NULL);
        ok=ok && hp_fuzz_status_valid(status);
        hpkcs7_algorithm_identifier_free(&algorithm);

        hpkcs7_certificate_set_t cert_set;
        memset(&cert_set,0xAA,sizeof(cert_set));
        status=hpkcs7_certificate_set_parse(buffer,length,NULL,&cert_set);
        ok=ok && hp_fuzz_status_valid(status);
        hpkcs7_certificate_set_free(&cert_set);

        hpkcs7_revocation_set_t rev_set;
        memset(&rev_set,0xAA,sizeof(rev_set));
        status=hpkcs7_revocation_set_parse(buffer,length,NULL,&rev_set);
        ok=ok && hp_fuzz_status_valid(status);
        hpkcs7_revocation_set_free(&rev_set);

        hpkcs7_oid_t oid;
        memset(&oid,0xAA,sizeof(oid));
        status=hpkcs7_oid_decode(buffer,length,&oid,NULL);
        ok=ok && hp_fuzz_status_valid(status);
        hpkcs7_oid_free(&oid);

        uint8_t der_buffer[512];
        size_t der_length=0;
        status=hpkcs7_pem_decode(buffer,length,NULL,der_buffer,sizeof(der_buffer),&der_length,NULL);
        ok=ok && hp_fuzz_status_valid(status);
    }

    /* 有效向量变异 */
    for(size_t iteration=0; iteration<2000; iteration++)
    {
        std::vector<uint8_t> mutated=data_der;
        size_t mutation_count=1+(size_t)(hp_fuzz_random(&state)%4);
        for(size_t i=0; i<mutation_count; i++)
        {
            uint64_t choice=hp_fuzz_random(&state)%4;
            if(choice==0 && !mutated.empty())
            {
                size_t position=(size_t)(hp_fuzz_random(&state)%mutated.size());
                mutated[position]^=(uint8_t)(1u<<(hp_fuzz_random(&state)%8));
            }
            else if(choice==1 && !mutated.empty())
            {
                mutated.resize((size_t)(hp_fuzz_random(&state)%(mutated.size()+1)));
            }
            else if(choice==2 && mutated.size()<64)
            {
                size_t position=(size_t)(hp_fuzz_random(&state)%(mutated.size()+1));
                mutated.insert(mutated.begin()+(std::ptrdiff_t)position,(uint8_t)hp_fuzz_random(&state));
            }
            else if(choice==3 && !mutated.empty())
            {
                size_t position=(size_t)(hp_fuzz_random(&state)%mutated.size());
                mutated.erase(mutated.begin()+(std::ptrdiff_t)position);
            }
        }
        if(mutated.empty() || mutated.size()>128)
        {
            continue;
        }
        hpkcs7_content_info_t info;
        memset(&info,0xAA,sizeof(info));
        hpkcs7_status_t status=hpkcs7_content_info_parse(mutated.data(),mutated.size(),NULL,&info);
        ok=ok && hp_fuzz_status_valid(status);
        if(status==HPKCS7_OK)
        {
            uint8_t encoded[256];
            size_t encoded_length=0;
            status=hpkcs7_content_info_encode(&info,encoded,sizeof(encoded),&encoded_length,NULL);
            ok=ok && (status==HPKCS7_OK) && (encoded_length==mutated.size()) && (memcmp(encoded,mutated.data(),mutated.size())==0);
        }
        hpkcs7_content_info_free(&info);
    }

    printf("hpkcs7_fuzz_test: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpkcs7_fuzz_test(argc,argv);
}
