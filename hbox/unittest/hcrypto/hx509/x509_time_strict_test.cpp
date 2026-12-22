/*
 * hbox 单元测试
 * X.509 UTCTime/GeneralizedTime严格解析与证书有效期调用链测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "hbox.h"
#include "x509_strict_pki_vectors.h"

static bool time_test_decode(const char *hex,size_t binary_length,std::vector<uint8_t> &out)
{
    if(hex==NULL)
    {
        return false;
    }
    size_t hex_length=strlen(hex);
    if(hex_length!=(binary_length*2U))
    {
        return false;
    }
    out.assign(binary_length,0U);
    for(size_t i=0; i<out.size(); i++)
    {
        unsigned int value=0;
        if(sscanf(&hex[i*2U],"%2x",&value)!=1)
        {
            return false;
        }
        out[i]=(uint8_t)value;
    }
    return true;
}

static std::vector<uint8_t> time_test_tlv(uint8_t tag,const char *text,size_t text_length)
{
    std::vector<uint8_t> out;
    out.push_back(tag);
    out.push_back((uint8_t)text_length);
    out.insert(out.end(),(const uint8_t *)text,(const uint8_t *)text+text_length);
    return out;
}

static bool time_test_parse(uint8_t tag,const char *text,hasn1_x509_time_t *time)
{
    std::vector<uint8_t> tlv=time_test_tlv(tag,text,strlen(text));
    return hasn1_x509_time_parse(tlv.data(),tlv.size(),time);
}

static bool time_test_find_and_replace(std::vector<uint8_t> &der,const char *from,const char *to)
{
    size_t from_length=strlen(from);
    size_t to_length=strlen(to);
    if(from_length!=to_length)
    {
        return false;
    }
    for(size_t i=0; (i+from_length)<=der.size(); i++)
    {
        if(memcmp(&der[i],from,from_length)==0)
        {
            memcpy(&der[i],to,from_length);
            return true;
        }
    }
    return false;
}

static bool time_test_direct(void)
{
    bool ok=true;
    hasn1_x509_time_t time;
    memset(&time,0,sizeof(time));

    ok=ok&&time_test_parse(0x17,"261222135057Z",&time)
        &&(time.year==2026)&&(time.month==12)&&(time.day==22)
        &&(time.hour==13)&&(time.minute==50)&&(time.second==57);
    ok=ok&&time_test_parse(0x17,"491231235959Z",&time)&&(time.year==2049);
    ok=ok&&time_test_parse(0x17,"500101000000Z",&time)&&(time.year==1950);
    ok=ok&&time_test_parse(0x18,"20240229123456Z",&time)
        &&(time.year==2024)&&(time.month==2)&&(time.day==29);
    ok=ok&&time_test_parse(0x18,"20000229000000Z",&time)&&(time.year==2000);
    ok=ok&&time_test_parse(0x18,"99991231235959Z",&time)&&(time.year==9999);
    printf("hcrypto x509 time strict: valid=%d\r\n",(int)ok);

    static const struct
    {
        uint8_t tag;
        const char *text;
    } invalid[]=
    {
        {0x17,"2612221350Z"},
        {0x17,"20261222135057Z"},
        {0x17,"261222135057"},
        {0x17,"261222135057X"},
        {0x17,"261222135057+0500"},
        {0x17,"261322135057Z"},
        {0x17,"261200135057Z"},
        {0x17,"260230135057Z"},
        {0x17,"230229135057Z"},
        {0x17,"260431135057Z"},
        {0x17,"261222245057Z"},
        {0x17,"261222136057Z"},
        {0x17,"261222135060Z"},
        {0x18,"261222135057Z"},
        {0x18,"20261222135057+0500"},
        {0x18,"20261222135057.5Z"},
        {0x18,"20261222135057X"},
        {0x18,"20261322135057Z"},
        {0x18,"20260230135057Z"},
        {0x18,"19000229000000Z"},
        {0x18,"21000229000000Z"},
        {0x18,"20240229240000Z"},
        {0x18,"20240229136000Z"},
        {0x18,"20240229135960Z"}
    };
    bool reject_all=true;
    for(size_t i=0; i<(sizeof(invalid)/sizeof(invalid[0])); i++)
    {
        if(time_test_parse(invalid[i].tag,invalid[i].text,&time))
        {
            printf("hcrypto x509 time strict: accepted invalid %u %s\r\n",
                   (unsigned int)invalid[i].tag,invalid[i].text);
            reject_all=false;
        }
    }
    /* 尾随TLV字节必须拒绝 */
    {
        std::vector<uint8_t> trailing=time_test_tlv(0x17,"261222135057Z",13);
        trailing.push_back(0);
        if(hasn1_x509_time_parse(trailing.data(),trailing.size(),&time))
        {
            reject_all=false;
        }
        std::vector<uint8_t> constructed=time_test_tlv(0x37,"261222135057Z",13);
        if(hasn1_x509_time_parse(constructed.data(),constructed.size(),&time))
        {
            reject_all=false;
        }
    }
    printf("hcrypto x509 time strict: invalid reject=%d\r\n",(int)reject_all);
    return ok&&reject_all;
}

static bool time_test_certificate_chain(void)
{
    std::vector<uint8_t> leaf;
    std::vector<uint8_t> future;
    if(!time_test_decode(x509_vec_leaf,x509_vec_leaf_length,leaf)
            || !time_test_decode(x509_vec_leaf_future,x509_vec_leaf_future_length,future))
    {
        return false;
    }
    hx509_time_t before,after;
    bool valid_ok=hx509_certificate_validity_get(leaf.data(),leaf.size(),&before,&after)
                  &&(before.year>=2026)&&(after.year>=2026);
    bool future_ok=hx509_certificate_validity_get(future.data(),future.size(),&before,&after)
                   &&(before.year>=2026)&&(after.year>=2059);
    bool at_ok=hx509_certificate_is_valid_at(leaf.data(),leaf.size(),(int64_t)1798761600);

    std::vector<uint8_t> bad_utc=leaf;
    bool mutated_utc=time_test_find_and_replace(bad_utc,"261222","260230");
    bool bad_utc_reject=mutated_utc
                        &&!hx509_certificate_validity_get(bad_utc.data(),bad_utc.size(),&before,&after);
    std::vector<uint8_t> bad_z=leaf;
    bool mutated_z=time_test_find_and_replace(bad_z,"Z","X");
    bool bad_z_reject=mutated_z
                      &&!hx509_certificate_validity_get(bad_z.data(),bad_z.size(),&before,&after);
    std::vector<uint8_t> bad_future=future;
    bool mutated_future=time_test_find_and_replace(bad_future,"20591030","20590230");
    bool bad_future_reject=mutated_future
                           &&!hx509_certificate_validity_get(bad_future.data(),bad_future.size(),&before,&after);

    bool result=valid_ok&&future_ok&&at_ok&&bad_utc_reject&&bad_z_reject&&bad_future_reject;
    printf("hcrypto x509 time strict: cert valid=%d future=%d at=%d bad-utc=%d bad-z=%d bad-gen=%d\r\n",
           (int)valid_ok,(int)future_ok,(int)at_ok,(int)bad_utc_reject,(int)bad_z_reject,(int)bad_future_reject);
    return result;
}

int x509_time_strict_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=time_test_direct()&&ok;
    ok=time_test_certificate_chain()&&ok;
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return x509_time_strict_test(argc,argv);
}
