/*
 * hbox 单元测试
 * PKCS#12 secretBag/Java keytool对称密钥与选择性解析测试。
 */
#include <initializer_list>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "hbox.h"
#include "hpkcs12_secret_vectors.h"

static const uint8_t hp_secret_oid_pkcs8_shrouded[]={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x0A,0x01,0x02};
static const uint8_t hp_secret_oid_aes[]={0x60,0x86,0x48,0x01,0x65,0x03,0x04,0x01};
static const std::vector<uint8_t> hp_secret_oid_pkcs8_shrouded_v={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x0A,0x01,0x02};

static void hp_secret_push_length(std::vector<uint8_t> &out,size_t length)
{
    if(length<128)
    {
        out.push_back((uint8_t)length);
        return;
    }
    size_t bytes=0;
    size_t value=length;
    while(value>0)
    {
        value>>=8;
        bytes++;
    }
    out.push_back((uint8_t)(0x80|bytes));
    for(size_t i=0; i<bytes; i++)
    {
        out.push_back((uint8_t)(length>>(8*(bytes-1-i))));
    }
}

static std::vector<uint8_t> hp_secret_tlv(uint8_t tag,const std::vector<uint8_t> &content)
{
    std::vector<uint8_t> out;
    out.push_back(tag);
    hp_secret_push_length(out,content.size());
    out.insert(out.end(),content.begin(),content.end());
    return out;
}

static std::vector<uint8_t> hp_secret_concat(const std::vector<uint8_t> &left,const std::vector<uint8_t> &right)
{
    std::vector<uint8_t> out=left;
    out.insert(out.end(),right.begin(),right.end());
    return out;
}

static std::vector<uint8_t> hp_secret_oid(const std::vector<uint8_t> &content)
{
    return hp_secret_tlv(0x06,content);
}

static std::vector<uint8_t> hp_secret_integer(uint32_t value)
{
    std::vector<uint8_t> out;
    bool started=false;
    for(int shift=24; shift>=0; shift-=8)
    {
        uint8_t byte=(uint8_t)(value>>shift);
        if(!started && (byte==0) && (shift!=0))
        {
            continue;
        }
        started=true;
        out.push_back(byte);
    }
    if(((out.size()>0) && ((out[0]&0x80)!=0)) || out.empty())
    {
        out.insert(out.begin(),0);
    }
    return hp_secret_tlv(0x02,out);
}

static std::vector<uint8_t> hp_secret_bags(const std::vector<uint8_t> &type_oid,const std::vector<uint8_t> &value_octets)
{
    return hp_secret_tlv(0x30,hp_secret_concat(hp_secret_oid(type_oid),hp_secret_tlv(0xA0,hp_secret_tlv(0x04,value_octets))));
}

static std::vector<uint8_t> hp_secret_safe_bag(const std::vector<uint8_t> &bag_id,const std::vector<uint8_t> &bag_value,const std::vector<uint8_t> &attributes={})
{
    std::vector<uint8_t> content=hp_secret_concat(hp_secret_oid(bag_id),hp_secret_tlv(0xA0,bag_value));
    if(!attributes.empty())
    {
        content=hp_secret_concat(content,hp_secret_tlv(0x31,attributes));
    }
    return hp_secret_tlv(0x30,content);
}

static std::vector<uint8_t> hp_secret_secret_bag(const std::vector<uint8_t> &type_oid,const std::vector<uint8_t> &value_octets)
{
    static const std::vector<uint8_t> oid_secret_bag={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x0A,0x01,0x05};
    return hp_secret_safe_bag(oid_secret_bag,hp_secret_bags(type_oid,value_octets));
}

static std::vector<uint8_t> hp_secret_secret_bag_raw(const std::vector<uint8_t> &bags_der)
{
    static const std::vector<uint8_t> oid_secret_bag={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x0A,0x01,0x05};
    return hp_secret_safe_bag(oid_secret_bag,bags_der);
}

static std::vector<uint8_t> hp_secret_cert_bag()
{
    static const std::vector<uint8_t> oid_cert_bag={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x0A,0x01,0x03};
    static const std::vector<uint8_t> oid_x509={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x16,0x01};
    static const std::vector<uint8_t> cert_der={0x30,0x03,0x02,0x01,0x00};
    std::vector<uint8_t> cert_bag=hp_secret_tlv(0x30,hp_secret_concat(hp_secret_oid(oid_x509),hp_secret_tlv(0xA0,hp_secret_tlv(0x04,cert_der))));
    return hp_secret_safe_bag(oid_cert_bag,cert_bag);
}

static std::vector<uint8_t> hp_secret_pfx(const std::vector<uint8_t> &safe_bags)
{
    static const std::vector<uint8_t> oid_data={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x01};
    std::vector<uint8_t> safe_contents=hp_secret_tlv(0x30,safe_bags);
    std::vector<uint8_t> content_info=hp_secret_tlv(0x30,hp_secret_concat(hp_secret_oid(oid_data),hp_secret_tlv(0xA0,hp_secret_tlv(0x04,safe_contents))));
    std::vector<uint8_t> authenticated_safe=hp_secret_tlv(0x30,content_info);
    std::vector<uint8_t> pfx_content=hp_secret_concat(hp_secret_integer(3),
            hp_secret_tlv(0x30,hp_secret_concat(hp_secret_oid(oid_data),hp_secret_tlv(0xA0,hp_secret_tlv(0x04,authenticated_safe)))));
    return hp_secret_tlv(0x30,pfx_content);
}

static bool hp_secret_test_vectors(void)
{
    static const uint8_t password[]="password";
    static const uint8_t wrong_password[]="wrongpass";
    bool ok=true;
    {
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
        memset(&result,0,sizeof(result));
        bool parsed=hpkcs12_parse_ex(hpkcs12_secret_java_p12,hpkcs12_secret_java_p12_length,password,sizeof(password)-1,&result,&status);
        bool valid=parsed && (status==HPKCS12_PARSE_STATUS_OK)
                   && (result.key_der==NULL) && (result.key_length==0)
                   && (result.certificate_count==0)
                   && (result.secret_bag_count==1)
                   && (result.secret_bags[0].type_oid!=NULL)
                   && (result.secret_bags[0].type_oid_length==sizeof(hp_secret_oid_pkcs8_shrouded))
                   && (memcmp(result.secret_bags[0].type_oid,hp_secret_oid_pkcs8_shrouded,sizeof(hp_secret_oid_pkcs8_shrouded))==0)
                   && (result.secret_bags[0].secret_value!=NULL)
                   && (result.secret_bags[0].secret_value_length>0)
                   && (result.secret_bags[0].secret_value[0]==0x30)
                   && (result.secret_bags[0].key_der!=NULL)
                   && (result.secret_bags[0].key_der[0]==0x30)
                   && (result.secret_bags[0].key_algorithm_oid!=NULL)
                   && (result.secret_bags[0].key_algorithm_oid_length==sizeof(hp_secret_oid_aes))
                   && (memcmp(result.secret_bags[0].key_algorithm_oid,hp_secret_oid_aes,sizeof(hp_secret_oid_aes))==0)
                   && (result.secret_bags[0].key_value!=NULL)
                   && (result.secret_bags[0].key_value_length==32);
        if(valid)
        {
            for(size_t i=0; i<result.secret_bags[0].key_value_length; i++)
            {
                if(result.secret_bags[0].key_value[i]!=0x41)
                {
                    valid=false;
                    break;
                }
            }
        }
        printf("hcrypto pkcs12 secret: java-skey parse=%d\r\n",(int)valid);
        hpkcs12_result_free(&result);
        bool cleared=(result.secret_bag_count==0) && (result.key_der==NULL) && (result.certificate_count==0);
        ok=valid && cleared && ok;
    }
    {
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
        memset(&result,0,sizeof(result));
        bool parsed=hpkcs12_parse_ex(hpkcs12_secret_multi_p12,hpkcs12_secret_multi_p12_length,password,sizeof(password)-1,&result,&status);
        bool valid=parsed && (status==HPKCS12_PARSE_STATUS_OK)
                   && (result.secret_bag_count==2)
                   && (result.secret_bags[0].key_value_length==32)
                   && (result.secret_bags[1].key_value_length==16);
        if(valid)
        {
            for(size_t i=0; i<32; i++)
            {
                if(result.secret_bags[0].key_value[i]!=0x01)
                {
                    valid=false;
                }
            }
            for(size_t i=0; i<16; i++)
            {
                if(result.secret_bags[1].key_value[i]!=0x02)
                {
                    valid=false;
                }
            }
        }
        printf("hcrypto pkcs12 secret: multi-skey parse=%d\r\n",(int)valid);
        hpkcs12_result_free(&result);
        ok=valid && ok;
    }
    {
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
        memset(&result,0,sizeof(result));
        bool parsed=hpkcs12_parse_ex(hpkcs12_secret_java_p12,hpkcs12_secret_java_p12_length,wrong_password,sizeof(wrong_password)-1,&result,&status);
        bool rejected=(!parsed) && (status==HPKCS12_PARSE_STATUS_ERROR)
                      && (result.secret_bag_count==0) && (result.key_der==NULL);
        printf("hcrypto pkcs12 secret: java-skey wrong password=%d status=%d\r\n",(int)rejected,(int)status);
        hpkcs12_result_free(&result);
        ok=rejected && ok;
    }
    /* 选择性解析只取部分项目。 */
    {
        static const uint32_t masks[]={HPKCS12_PARSE_ITEM_KEY,HPKCS12_PARSE_ITEM_CERTIFICATES,HPKCS12_PARSE_ITEM_KEY|HPKCS12_PARSE_ITEM_CERTIFICATES,0};
        bool selective_ok=true;
        for(size_t i=0; i<sizeof(masks)/sizeof(masks[0]); i++)
        {
            hpkcs12_result_t result;
            hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
            memset(&result,0,sizeof(result));
            bool parsed=hpkcs12_parse_selective(hpkcs12_secret_java_p12,hpkcs12_secret_java_p12_length,password,sizeof(password)-1,masks[i],&result,&status);
            if(!parsed || (status!=HPKCS12_PARSE_STATUS_OK) || (result.secret_bag_count!=0)
                    || (result.key_der!=NULL) || (result.certificate_count!=0))
            {
                selective_ok=false;
            }
            hpkcs12_result_free(&result);
        }
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
        memset(&result,0,sizeof(result));
        bool secret_only=hpkcs12_parse_selective(hpkcs12_secret_java_p12,hpkcs12_secret_java_p12_length,password,sizeof(password)-1,HPKCS12_PARSE_ITEM_SECRET_BAGS,&result,&status)
                         && (result.secret_bag_count==1) && (result.secret_bags[0].key_value_length==32);
        hpkcs12_result_free(&result);
        status=HPKCS12_PARSE_STATUS_OK;
        memset(&result,0,sizeof(result));
        bool bad_mask=(!hpkcs12_parse_selective(hpkcs12_secret_java_p12,hpkcs12_secret_java_p12_length,password,sizeof(password)-1,0x8000u,&result,&status))
                      && (status==HPKCS12_PARSE_STATUS_ERROR);
        hpkcs12_result_free(&result);
        printf("hcrypto pkcs12 secret: selective=%d secret-only=%d bad-mask=%d\r\n",(int)selective_ok,(int)secret_only,(int)bad_mask);
        ok=selective_ok && secret_only && bad_mask && ok;
    }
    return ok;
}

static bool hp_secret_test_synthetic(void)
{
    static const uint8_t password[]="password";
    static const uint8_t wrong_password[]="wrongpass";
    static const std::vector<uint8_t> unknown_oid={0x2A,0x03,0x04};
    static const std::vector<uint8_t> malformed_encrypted={0x30,0x05,0x02,0x01,0x00,0x00,0x00};
    bool ok=true;

    /* 无MAC合成PFX：排除secretBag时不解密，选定secretBag时解密失败。 */
    {
        std::vector<uint8_t> bag_from_java(hpkcs12_secret_java_bag,hpkcs12_secret_java_bag+hpkcs12_secret_java_bag_length);
        std::vector<uint8_t> pfx=hp_secret_pfx(hp_secret_concat(hp_secret_cert_bag(),bag_from_java));
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
        memset(&result,0,sizeof(result));
        bool cert_only=hpkcs12_parse_selective(pfx.data(),pfx.size(),wrong_password,sizeof(wrong_password)-1,HPKCS12_PARSE_ITEM_CERTIFICATES,&result,&status)
                       && (status==HPKCS12_PARSE_STATUS_OK) && (result.certificate_count==1) && (result.secret_bag_count==0);
        hpkcs12_result_free(&result);
        status=HPKCS12_PARSE_STATUS_OK;
        memset(&result,0,sizeof(result));
        bool secret_parsed=hpkcs12_parse_selective(pfx.data(),pfx.size(),wrong_password,sizeof(wrong_password)-1,HPKCS12_PARSE_ITEM_SECRET_BAGS,&result,&status);
        bool secret_selected=(!secret_parsed) && (status==HPKCS12_PARSE_STATUS_ERROR) && (result.secret_bag_count==0);
        hpkcs12_result_free(&result);
        status=HPKCS12_PARSE_STATUS_OK;
        memset(&result,0,sizeof(result));
        bool correct=hpkcs12_parse_selective(pfx.data(),pfx.size(),password,sizeof(password)-1,HPKCS12_PARSE_ITEM_SECRET_BAGS,&result,&status)
                     && (status==HPKCS12_PARSE_STATUS_OK) && (result.secret_bag_count==1)
                     && (result.secret_bags[0].key_value_length==32) && (result.secret_bags[0].key_value[0]==0x41);
        hpkcs12_result_free(&result);
        printf("hcrypto pkcs12 secret: synthetic no-mac skip=%d selected=%d correct=%d\r\n",(int)cert_only,(int)secret_selected,(int)correct);
        ok=cert_only && secret_selected && correct && ok;
    }
    /* 未知secretType、错误secretValue类型与结构畸形均失败关闭。 */
    {
        std::vector<uint8_t> pfx=hp_secret_pfx(hp_secret_secret_bag(unknown_oid,malformed_encrypted));
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_OK;
        memset(&result,0,sizeof(result));
        bool rejected=(!hpkcs12_parse_selective(pfx.data(),pfx.size(),password,sizeof(password)-1,HPKCS12_PARSE_ITEM_ALL,&result,&status))
                      && (status==HPKCS12_PARSE_STATUS_UNSUPPORTED_SECRET_BAG)
                      && (result.secret_bag_count==0);
        hpkcs12_result_free(&result);
        printf("hcrypto pkcs12 secret: unknown secretType=%d status=%d\r\n",(int)rejected,(int)status);
        ok=rejected && ok;
    }
    {
        std::vector<uint8_t> bag=hp_secret_secret_bag_raw(hp_secret_tlv(0x30,hp_secret_concat(hp_secret_oid(hp_secret_oid_pkcs8_shrouded_v),hp_secret_tlv(0xA0,hp_secret_integer(7)))));
        std::vector<uint8_t> pfx=hp_secret_pfx(bag);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_OK;
        memset(&result,0,sizeof(result));
        bool rejected=(!hpkcs12_parse_ex(pfx.data(),pfx.size(),password,sizeof(password)-1,&result,&status))
                      && (status==HPKCS12_PARSE_STATUS_UNSUPPORTED_SECRET_BAG);
        hpkcs12_result_free(&result);
        printf("hcrypto pkcs12 secret: non-octet secretValue=%d status=%d\r\n",(int)rejected,(int)status);
        ok=rejected && ok;
    }
    {
        std::vector<uint8_t> valid_bags_content=hp_secret_concat(
            hp_secret_oid(hp_secret_oid_pkcs8_shrouded_v),
            hp_secret_tlv(0xA0,hp_secret_tlv(0x04,malformed_encrypted)));
        std::vector<uint8_t> malformed_bags=hp_secret_concat(valid_bags_content,hp_secret_tlv(0x05,{}));
        std::vector<uint8_t> pfx=hp_secret_pfx(hp_secret_secret_bag_raw(hp_secret_tlv(0x30,malformed_bags)));
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_OK;
        memset(&result,0,sizeof(result));
        bool rejected=(!hpkcs12_parse_ex(pfx.data(),pfx.size(),password,sizeof(password)-1,&result,&status))
                      && (status==HPKCS12_PARSE_STATUS_ERROR);
        hpkcs12_result_free(&result);
        printf("hcrypto pkcs12 secret: secretBag trailing=%d status=%d\r\n",(int)rejected,(int)status);
        ok=rejected && ok;
    }
    {
        std::vector<uint8_t> valid_bags_content=hp_secret_concat(
            hp_secret_oid(hp_secret_oid_pkcs8_shrouded_v),
            hp_secret_tlv(0xA0,hp_secret_tlv(0x04,malformed_encrypted)));
        std::vector<uint8_t> duplicated=hp_secret_concat(valid_bags_content,hp_secret_oid(hp_secret_oid_pkcs8_shrouded_v));
        std::vector<uint8_t> pfx=hp_secret_pfx(hp_secret_secret_bag_raw(hp_secret_tlv(0x30,duplicated)));
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_OK;
        memset(&result,0,sizeof(result));
        bool rejected=(!hpkcs12_parse_ex(pfx.data(),pfx.size(),password,sizeof(password)-1,&result,&status))
                      && (status==HPKCS12_PARSE_STATUS_ERROR);
        hpkcs12_result_free(&result);
        printf("hcrypto pkcs12 secret: secretBag duplicate field=%d\r\n",(int)rejected);
        ok=rejected && ok;
    }
    {
        std::vector<uint8_t> pfx=hp_secret_pfx(hp_secret_secret_bag(hp_secret_oid_pkcs8_shrouded_v,malformed_encrypted));
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_OK;
        memset(&result,0,sizeof(result));
        bool rejected=(!hpkcs12_parse_ex(pfx.data(),pfx.size(),password,sizeof(password)-1,&result,&status))
                      && (status==HPKCS12_PARSE_STATUS_ERROR) && (result.secret_bag_count==0);
        hpkcs12_result_free(&result);
        printf("hcrypto pkcs12 secret: encrypted decrypt failure=%d status=%d\r\n",(int)rejected,(int)status);
        ok=rejected && ok;
    }
    /* safeBag属性严格校验。 */
    {
        static const std::vector<uint8_t> oid_friendly={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x14};
        static const std::vector<uint8_t> oid_local_key={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x15};
        static const std::vector<uint8_t> oid_secret_bag={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x0A,0x01,0x05};
        std::vector<uint8_t> bags=hp_secret_bags(hp_secret_oid_pkcs8_shrouded_v,malformed_encrypted);
        std::vector<uint8_t> bad_friendly=hp_secret_tlv(0x30,hp_secret_concat(hp_secret_oid(oid_friendly),hp_secret_tlv(0x31,hp_secret_tlv(0x01,{0xFF}))));
        std::vector<uint8_t> bad_local=hp_secret_tlv(0x30,hp_secret_concat(hp_secret_oid(oid_local_key),hp_secret_tlv(0x31,hp_secret_tlv(0x01,{0xFF}))));
        std::vector<uint8_t> pfx1=hp_secret_pfx(hp_secret_safe_bag(oid_secret_bag,bags,hp_secret_tlv(0x30,bad_friendly)));
        std::vector<uint8_t> pfx2=hp_secret_pfx(hp_secret_safe_bag(oid_secret_bag,bags,hp_secret_tlv(0x30,bad_local)));
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_OK;
        memset(&result,0,sizeof(result));
        bool reject1=(!hpkcs12_parse_selective(pfx1.data(),pfx1.size(),password,sizeof(password)-1,HPKCS12_PARSE_ITEM_CERTIFICATES,&result,&status))
                     && (status==HPKCS12_PARSE_STATUS_ERROR);
        hpkcs12_result_free(&result);
        status=HPKCS12_PARSE_STATUS_OK;
        memset(&result,0,sizeof(result));
        bool reject2=(!hpkcs12_parse_selective(pfx2.data(),pfx2.size(),password,sizeof(password)-1,HPKCS12_PARSE_ITEM_CERTIFICATES,&result,&status))
                     && (status==HPKCS12_PARSE_STATUS_ERROR);
        hpkcs12_result_free(&result);
        printf("hcrypto pkcs12 secret: attribute type check=%d,%d\r\n",(int)reject1,(int)reject2);
        ok=reject1 && reject2 && ok;
    }
    /* secretBag数量上限与失败清理。 */
    {
        std::vector<uint8_t> bags;
        for(size_t i=0; i<HPKCS12_MAX_SECRET_BAGS; i++)
        {
            bags=hp_secret_concat(bags,hp_secret_secret_bag(hp_secret_oid_pkcs8_shrouded_v,malformed_encrypted));
        }
        std::vector<uint8_t> pfx_ok=hp_secret_pfx(bags);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
        memset(&result,0,sizeof(result));
        bool max_ok=hpkcs12_parse_selective(pfx_ok.data(),pfx_ok.size(),password,sizeof(password)-1,0,&result,&status)
                    && (status==HPKCS12_PARSE_STATUS_OK) && (result.secret_bag_count==0);
        hpkcs12_result_free(&result);

        std::vector<uint8_t> overflow_bags=hp_secret_concat(hp_secret_cert_bag(),bags);
        overflow_bags=hp_secret_concat(overflow_bags,hp_secret_secret_bag(hp_secret_oid_pkcs8_shrouded_v,malformed_encrypted));
        std::vector<uint8_t> pfx_bad=hp_secret_pfx(overflow_bags);
        status=HPKCS12_PARSE_STATUS_OK;
        memset(&result,0,sizeof(result));
        bool max_reject=(!hpkcs12_parse_selective(pfx_bad.data(),pfx_bad.size(),password,sizeof(password)-1,0,&result,&status))
                        && (status==HPKCS12_PARSE_STATUS_TOO_MANY_SECRET_BAGS)
                        && (result.secret_bag_count==0) && (result.certificate_count==0);
        hpkcs12_result_free(&result);
        printf("hcrypto pkcs12 secret: max=%d overflow-reject=%d status=%d\r\n",(int)max_ok,(int)max_reject,(int)status);
        ok=max_ok && max_reject && ok;
    }
    /* 嵌套safeContentsBag与深度上限。 */
    {
        static const std::vector<uint8_t> oid_safe_contents={0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x0A,0x01,0x06};
        std::vector<uint8_t> bag=hp_secret_cert_bag();
        for(size_t i=0; i<2; i++)
        {
            bag=hp_secret_safe_bag(oid_safe_contents,hp_secret_tlv(0x30,bag));
        }
        std::vector<uint8_t> pfx=hp_secret_pfx(bag);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
        memset(&result,0,sizeof(result));
        bool nested_ok=hpkcs12_parse_ex(pfx.data(),pfx.size(),NULL,0,&result,&status)
                       && (status==HPKCS12_PARSE_STATUS_OK) && (result.certificate_count==1);
        hpkcs12_result_free(&result);

        bag=hp_secret_cert_bag();
        for(size_t i=0; i<10; i++)
        {
            bag=hp_secret_safe_bag(oid_safe_contents,hp_secret_tlv(0x30,bag));
        }
        pfx=hp_secret_pfx(bag);
        status=HPKCS12_PARSE_STATUS_OK;
        memset(&result,0,sizeof(result));
        bool depth_reject=(!hpkcs12_parse_ex(pfx.data(),pfx.size(),NULL,0,&result,&status))
                          && (status==HPKCS12_PARSE_STATUS_ERROR);
        hpkcs12_result_free(&result);
        printf("hcrypto pkcs12 secret: nested=%d depth-reject=%d\r\n",(int)nested_ok,(int)depth_reject);
        ok=nested_ok && depth_reject && ok;
    }
    return ok;
}

typedef struct
{
    void *ptr;
    size_t length;
    bool seen;
} hp_secret_watch_t;

static const hdefaults_api_table_t *hp_secret_saved_api=NULL;
static hp_secret_watch_t hp_secret_watches[5];

static void hp_secret_watched_free(void *ptr,void *usr)
{
    if(ptr!=NULL)
    {
        for(size_t i=0; i<(sizeof(hp_secret_watches)/sizeof(hp_secret_watches[0])); i++)
        {
            if((hp_secret_watches[i].ptr==ptr) && (hp_secret_watches[i].length>0))
            {
                bool zero=true;
                const uint8_t *bytes=(const uint8_t *)ptr;
                for(size_t j=0; j<hp_secret_watches[i].length; j++)
                {
                    if(bytes[j]!=0)
                    {
                        zero=false;
                        break;
                    }
                }
                hp_secret_watches[i].seen=zero;
            }
        }
    }
    hp_secret_saved_api->mem_free(ptr,usr);
}

static bool hp_secret_test_cleanup(void)
{
    static const uint8_t password[]="password";
    hpkcs12_result_t result;
    hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
    memset(&result,0,sizeof(result));
    bool parsed=hpkcs12_parse_ex(hpkcs12_secret_java_p12,hpkcs12_secret_java_p12_length,password,sizeof(password)-1,&result,&status);
    bool ok=parsed && (result.secret_bag_count==1);
    if(ok)
    {
        memset(hp_secret_watches,0,sizeof(hp_secret_watches));
        hp_secret_watches[0].ptr=result.secret_bags[0].secret_value;
        hp_secret_watches[0].length=result.secret_bags[0].secret_value_length;
        hp_secret_watches[1].ptr=result.secret_bags[0].key_der;
        hp_secret_watches[1].length=result.secret_bags[0].key_length;
        hp_secret_watches[2].ptr=result.secret_bags[0].key_value;
        hp_secret_watches[2].length=result.secret_bags[0].key_value_length;
        hp_secret_saved_api=hdefaults_get_api_table();
        hdefaults_api_table_t table=*hp_secret_saved_api;
        table.mem_free=hp_secret_watched_free;
        hdefaults_set_api_table(&table);
        hpkcs12_result_free(&result);
        hdefaults_set_api_table(hp_secret_saved_api);
        hp_secret_saved_api=NULL;
        ok=hp_secret_watches[0].seen && hp_secret_watches[1].seen && hp_secret_watches[2].seen
           && (result.secret_bag_count==0) && (result.key_der==NULL);
    }
    printf("hcrypto pkcs12 secret: free clears secret data=%d\r\n",(int)ok);
    return ok;
}

int hpkcs12_secret_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=hp_secret_test_vectors() && ok;
    ok=hp_secret_test_synthetic() && ok;
    ok=hp_secret_test_cleanup() && ok;
    printf("hcrypto pkcs12 secret: %s\r\n",ok?"ok":"failed");
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpkcs12_secret_test(argc,argv);
}
