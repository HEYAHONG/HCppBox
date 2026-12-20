#include "hbox.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

static const char x509_ku_ca_hex[]="308202fc308201e4a003020102021470ca0f416fdc6e085f106f404fd3176b415385ea300d06092a864886f70d01010b050030163114301206035504030c0b43524c2054696d65204341301e170d3230303130313030303030305a170d3430303130313030303030305a30163114301206035504030c0b43524c2054696d6520434130820122300d06092a864886f70d01010105000382010f003082010a0282010100d39018cf28fc7ea0d2b7b900205907e212828531c4e1ac60e5eba0852411a8acc0994bb7266d026eca72dfa6d5daf6245b8d3b5afbbd7af279269b523a0633b89e7ad11f393ca6d197a30fd7cfc4acc3f423bb92bea982575898fa57f6e301fbdbea90c8a6f5b071618875a1606816b9b7eb42906ffed39dcd3ea6427d5ec7da9086942c953869e2072e39cc77880482373c45317fb884021c9fcf088baee056ab5762c19c437a518dbb0c4fd17e7eea2d931d32cd221aec0a49649bbb6a36e5363765a80b9cfa445f2eb0fac6129ee254efe38ae304f61fe98ca3940bd0bf0877b22caf54ea2bb42d9aed768900b544e7bfd17d841d81760b7ef023655ea0df0203010001a3423040300f0603551d130101ff040530030101ff300e0603551d0f0101ff040403020186301d0603551d0e04160414ae1b0d840553c51fcfb74e073ee163749a4d16c7300d06092a864886f70d01010b0500038201010029f8400b71312ae66e9a13c552cca54e02567986d2f4810c681803bf19d2637cc4d5241626b8bcda2a354456d53362cb94c4b88f2a9eac57935e02d4e02614fbdbdebb978b33a65d30a9b1922bf39f03ab31cba1148737b7d56d1ff62c38a8df43734c5bac018f0bef248566833fe69ae1c7552bb82aa1384de776ed7b923b5f43fd63719994bef2d1f809a1de28e266d548afd3a0a10332072478772a1e64f297cbfb90a797770eca2865f52e19e7020e2dbebb47d3f94188b74dc6078595cb156a1fd107fb9550fc589eabb5fe75554f96d3ec573ddcd25670b9caa6be48ab00b06768459131ea6ab60f1e4b5a913815048aab40a5bfc108d6623d2db7a9c8";
static const char x509_ku_leaf_hex[]="308202fa308201e2a00302010202144fef732371cb6254bd6a364e46eb85b51252fa15300d06092a864886f70d01010b050030163114301206035504030c0b43524c2054696d65204341301e170d3230303130313030303030305a170d3430303130313030303030305a301a3118301606035504030c0f63726c2e6578616d706c652e636f6d30820122300d06092a864886f70d01010105000382010f003082010a02820101008d89e7f8c8fa1bbd1a960126404cf06a220e68a2403e6fa24b3a251aa299fadb2f3378f0c15febf0aef1d82f0c301302e79617672ea20ed3ae891848dca9f15b0da730e2774bd0f513ce9e1cb766e904bdbbaa5e1321fc3829a6ebe6d180fcc362b61e236ff0ed90b12782c1951e2768ebdeea86ac3bb4d439715590b575c478ef9187cdee3e12bafe72731b7643044523ffb8de0592bf59df1807a44d386b65275293a520b1726a28bef73035283a32984c1234dc0ee4ae612f5078fec5df6255594b4a2cc1080ce18985c8400a3f4d9f79b6251d86cbcf117543d187eba0e698ed7480bd734c56b5300fa4d5050e570829c10a4f23180720b19be2a294d2050203010001a33c303a300c0603551d130101ff04023000300e0603551d0f0101ff0404030205a0301a0603551d1104133011820f63726c2e6578616d706c652e636f6d300d06092a864886f70d01010b0500038201010034d024d1a43d3d80845e0123fad2945f80cba3793a30325c119b985d4efc69f0e78e4930b05362564b27767c10c5594cf5e5b958360ad9de05b3f01db47d287da5d615765bd2deffa2730bc19c38b09e8676694fe987e599215cf9e799bec8260b379ec2499e08e4d5e2800d1cadfbfb237a5c946823888e44574dc914fa974710b6324ce418b2e253f8d5abeadcc8eb8e6f83616a194f4ce7da5ea2a912e2a24218d63e48f0ed094cbe840feb78c20fb99beee14dc7b957b510905005f2da2e3f4508071b0d81e4ff483820ff693c98142c93778e5d127586c35c54bb8936b3609fa3a641cdd3dc8bcde810133e9dc15a024e263e4835171b70b457d0612b86";

static int g_fails=0;
static void expect(const char *name,bool cond)
{
    if(!cond)
    {
        printf("FAIL %s\n",name);
        g_fails++;
    }
}

static bool hex_decode(const char *hex,std::vector<uint8_t> &out)
{
    size_t length=strlen(hex);
    if((length%2)!=0)
    {
        return false;
    }
    out.resize(length/2);
    for(size_t i=0; i<out.size(); i++)
    {
        unsigned int byte=0;
        if(sscanf(&hex[i*2],"%02x",&byte)!=1)
        {
            return false;
        }
        out[i]=(uint8_t)byte;
    }
    return true;
}

static bool der_parse_tlv(const uint8_t *data,size_t length,size_t &offset,uint8_t &tag,std::vector<uint8_t> &raw,std::vector<uint8_t> &value)
{
    if((data==NULL) || ((offset+2)>length))
    {
        return false;
    }
    size_t start=offset;
    tag=data[offset++];
    uint8_t first=data[offset++];
    size_t value_length=0;
    if((first&0x80)!=0)
    {
        size_t count=first&0x7F;
        if((count==0) || (count>4) || ((offset+count)>length))
        {
            return false;
        }
        for(size_t i=0; i<count; i++)
        {
            value_length=(value_length<<8)|data[offset++];
        }
    }
    else
    {
        value_length=first;
    }
    if((offset+value_length)>length)
    {
        return false;
    }
    raw.assign(data+start,data+offset+value_length);
    value.assign(data+offset,data+offset+value_length);
    offset+=value_length;
    return true;
}

static std::vector<uint8_t> der_build_tlv(uint8_t tag,const std::vector<uint8_t> &value)
{
    std::vector<uint8_t> out;
    out.push_back(tag);
    if(value.size()<128)
    {
        out.push_back((uint8_t)value.size());
    }
    else if(value.size()<=0xFF)
    {
        out.push_back(0x81);
        out.push_back((uint8_t)value.size());
    }
    else if(value.size()<=0xFFFF)
    {
        out.push_back(0x82);
        out.push_back((uint8_t)(value.size()>>8));
        out.push_back((uint8_t)value.size());
    }
    else
    {
        out.push_back(0x83);
        out.push_back((uint8_t)(value.size()>>16));
        out.push_back((uint8_t)(value.size()>>8));
        out.push_back((uint8_t)value.size());
    }
    out.insert(out.end(),value.begin(),value.end());
    return out;
}

static bool der_split_children(const std::vector<uint8_t> &value,std::vector<std::vector<uint8_t> > &children)
{
    children.clear();
    size_t offset=0;
    while(offset<value.size())
    {
        uint8_t tag=0;
        std::vector<uint8_t> raw;
        std::vector<uint8_t> child;
        if(!der_parse_tlv(value.data(),value.size(),offset,tag,raw,child))
        {
            return false;
        }
        children.push_back(raw);
    }
    return true;
}

static bool der_tlv_parts(const std::vector<uint8_t> &raw,uint8_t &tag,std::vector<uint8_t> &value)
{
    if(raw.empty())
    {
        return false;
    }
    size_t offset=0;
    std::vector<uint8_t> parsed_raw;
    return der_parse_tlv(raw.data(),raw.size(),offset,tag,parsed_raw,value) && (offset==raw.size());
}

static bool cert_ext_list(const std::vector<uint8_t> &cert,std::vector<std::vector<uint8_t> > &extensions)
{
    size_t offset=0;
    uint8_t tag=0;
    std::vector<uint8_t> cert_value;
    if(!der_parse_tlv(cert.data(),cert.size(),offset,tag,cert_value,cert_value) || (tag!=0x30) || (offset!=cert.size()))
    {
        return false;
    }
    std::vector<std::vector<uint8_t> > cert_fields;
    if(!der_split_children(cert_value,cert_fields) || (cert_fields.size()<3))
    {
        return false;
    }
    uint8_t tbs_tag=0;
    std::vector<uint8_t> tbs_value;
    if(!der_tlv_parts(cert_fields[0],tbs_tag,tbs_value) || (tbs_tag!=0x30))
    {
        return false;
    }
    std::vector<std::vector<uint8_t> > tbs_fields;
    if(!der_split_children(tbs_value,tbs_fields))
    {
        return false;
    }
    bool found=false;
    for(size_t i=0; i<tbs_fields.size(); i++)
    {
        uint8_t field_tag=0;
        std::vector<uint8_t> field_value;
        if(der_tlv_parts(tbs_fields[i],field_tag,field_value) && (field_tag==0xA3))
        {
            size_t seq_offset=0;
            uint8_t seq_tag=0;
            std::vector<uint8_t> seq_value;
            if(!der_parse_tlv(field_value.data(),field_value.size(),seq_offset,seq_tag,seq_value,seq_value) || (seq_tag!=0x30) || (seq_offset!=field_value.size()))
            {
                return false;
            }
            if(!der_split_children(seq_value,extensions))
            {
                return false;
            }
            found=true;
            break;
        }
    }
    return found;
}

static bool cert_rebuild_with_extensions(const std::vector<uint8_t> &cert,const std::vector<std::vector<uint8_t> > &extensions,std::vector<uint8_t> &out)
{
    size_t offset=0;
    uint8_t tag=0;
    std::vector<uint8_t> cert_value;
    if(!der_parse_tlv(cert.data(),cert.size(),offset,tag,cert_value,cert_value) || (tag!=0x30) || (offset!=cert.size()))
    {
        return false;
    }
    std::vector<std::vector<uint8_t> > cert_fields;
    if(!der_split_children(cert_value,cert_fields) || (cert_fields.size()<3))
    {
        return false;
    }
    uint8_t tbs_tag=0;
    std::vector<uint8_t> tbs_value;
    if(!der_tlv_parts(cert_fields[0],tbs_tag,tbs_value) || (tbs_tag!=0x30))
    {
        return false;
    }
    std::vector<std::vector<uint8_t> > tbs_fields;
    if(!der_split_children(tbs_value,tbs_fields))
    {
        return false;
    }
    size_t a3_index=(size_t)-1;
    for(size_t i=0; i<tbs_fields.size(); i++)
    {
        uint8_t field_tag=0;
        std::vector<uint8_t> field_value;
        if(der_tlv_parts(tbs_fields[i],field_tag,field_value) && (field_tag==0xA3))
        {
            a3_index=i;
            break;
        }
    }
    if(a3_index==(size_t)-1)
    {
        return false;
    }
    std::vector<uint8_t> ext_content;
    for(size_t i=0; i<extensions.size(); i++)
    {
        ext_content.insert(ext_content.end(),extensions[i].begin(),extensions[i].end());
    }
    std::vector<uint8_t> ext_sequence=der_build_tlv(0x30,ext_content);
    tbs_fields[a3_index]=der_build_tlv(0xA3,ext_sequence);
    std::vector<uint8_t> new_tbs_value;
    for(size_t i=0; i<tbs_fields.size(); i++)
    {
        new_tbs_value.insert(new_tbs_value.end(),tbs_fields[i].begin(),tbs_fields[i].end());
    }
    cert_fields[0]=der_build_tlv(0x30,new_tbs_value);
    std::vector<uint8_t> new_cert_value;
    for(size_t i=0; i<cert_fields.size(); i++)
    {
        new_cert_value.insert(new_cert_value.end(),cert_fields[i].begin(),cert_fields[i].end());
    }
    out=der_build_tlv(0x30,new_cert_value);
    return true;
}

static bool extension_is_key_usage(const std::vector<uint8_t> &extension)
{
    static const uint8_t key_usage_oid[]={0x55,0x1D,0x0F};
    uint8_t tag=0;
    std::vector<uint8_t> value;
    if(!der_tlv_parts(extension,tag,value) || (tag!=0x30))
    {
        return false;
    }
    std::vector<std::vector<uint8_t> > fields;
    if(!der_split_children(value,fields) || fields.empty())
    {
        return false;
    }
    uint8_t oid_tag=0;
    std::vector<uint8_t> oid_value;
    if(!der_tlv_parts(fields[0],oid_tag,oid_value) || (oid_tag!=0x06))
    {
        return false;
    }
    return (oid_value.size()==sizeof(key_usage_oid))
           && (memcmp(oid_value.data(),key_usage_oid,sizeof(key_usage_oid))==0);
}

static std::vector<uint8_t> make_key_usage_extension(bool critical,const std::vector<uint8_t> &payload)
{
    static const uint8_t oid_tlv[]={0x06,0x03,0x55,0x1D,0x0F};
    std::vector<uint8_t> fields;
    fields.insert(fields.end(),oid_tlv,oid_tlv+sizeof(oid_tlv));
    if(critical)
    {
        static const uint8_t bool_tlv[]={0x01,0x01,0xFF};
        fields.insert(fields.end(),bool_tlv,bool_tlv+sizeof(bool_tlv));
    }
    std::vector<uint8_t> octet=der_build_tlv(0x04,payload);
    fields.insert(fields.end(),octet.begin(),octet.end());
    return der_build_tlv(0x30,fields);
}

static bool mutate_key_usage(const std::vector<uint8_t> &cert,const std::vector<uint8_t> &payload,bool critical,bool duplicate,std::vector<uint8_t> &out)
{
    std::vector<std::vector<uint8_t> > extensions;
    if(!cert_ext_list(cert,extensions))
    {
        return false;
    }
    bool found=false;
    std::vector<std::vector<uint8_t> > updated;
    for(size_t i=0; i<extensions.size(); i++)
    {
        if(extension_is_key_usage(extensions[i]))
        {
            if(found)
            {
                continue;
            }
            found=true;
            updated.push_back(make_key_usage_extension(critical,payload));
            if(duplicate)
            {
                static const std::vector<uint8_t> duplicate_payload={0x03,0x02,0x01,0x06};
                updated.push_back(make_key_usage_extension(critical,duplicate_payload));
            }
        }
        else
        {
            updated.push_back(extensions[i]);
        }
    }
    if(!found)
    {
        return false;
    }
    return cert_rebuild_with_extensions(cert,updated,out);
}

static bool extension_has_oid_value(const std::vector<uint8_t> &extension,const std::vector<uint8_t> &oid_value)
{
    uint8_t tag=0;
    std::vector<uint8_t> value;
    if(!der_tlv_parts(extension,tag,value) || (tag!=0x30))
    {
        return false;
    }
    std::vector<std::vector<uint8_t> > fields;
    if(!der_split_children(value,fields) || fields.empty())
    {
        return false;
    }
    uint8_t oid_tag=0;
    std::vector<uint8_t> oid;
    if(!der_tlv_parts(fields[0],oid_tag,oid) || (oid_tag!=0x06))
    {
        return false;
    }
    return oid==oid_value;
}

static std::vector<uint8_t> make_extension(const std::vector<uint8_t> &oid_value,bool critical,const std::vector<uint8_t> &payload)
{
    std::vector<uint8_t> fields=der_build_tlv(0x06,oid_value);
    if(critical)
    {
        static const std::vector<uint8_t> boolean_true={0x01,0x01,0xFF};
        fields.insert(fields.end(),boolean_true.begin(),boolean_true.end());
    }
    std::vector<uint8_t> octet=der_build_tlv(0x04,payload);
    fields.insert(fields.end(),octet.begin(),octet.end());
    return der_build_tlv(0x30,fields);
}

static bool cert_add_extension(const std::vector<uint8_t> &cert,const std::vector<uint8_t> &extension,std::vector<uint8_t> &out)
{
    std::vector<std::vector<uint8_t> > extensions;
    if(!cert_ext_list(cert,extensions))
    {
        return false;
    }
    extensions.push_back(extension);
    return cert_rebuild_with_extensions(cert,extensions,out);
}

static bool cert_replace_extension(const std::vector<uint8_t> &cert,const std::vector<uint8_t> &oid_value,const std::vector<uint8_t> &extension,std::vector<uint8_t> &out)
{
    std::vector<std::vector<uint8_t> > extensions;
    if(!cert_ext_list(cert,extensions))
    {
        return false;
    }
    bool found=false;
    std::vector<std::vector<uint8_t> > updated;
    for(size_t i=0; i<extensions.size(); i++)
    {
        if(extension_has_oid_value(extensions[i],oid_value))
        {
            if(!found)
            {
                found=true;
                updated.push_back(extension);
            }
        }
        else
        {
            updated.push_back(extensions[i]);
        }
    }
    if(!found)
    {
        return false;
    }
    return cert_rebuild_with_extensions(cert,updated,out);
}

static bool cert_duplicate_extension(const std::vector<uint8_t> &cert,const std::vector<uint8_t> &oid_value,std::vector<uint8_t> &out)
{
    std::vector<std::vector<uint8_t> > extensions;
    if(!cert_ext_list(cert,extensions))
    {
        return false;
    }
    std::vector<std::vector<uint8_t> > updated;
    bool found=false;
    for(size_t i=0; i<extensions.size(); i++)
    {
        updated.push_back(extensions[i]);
        if(!found && extension_has_oid_value(extensions[i],oid_value))
        {
            updated.push_back(extensions[i]);
            found=true;
        }
    }
    if(!found)
    {
        return false;
    }
    return cert_rebuild_with_extensions(cert,updated,out);
}

static bool cert_append_extension_field(const std::vector<uint8_t> &cert,const std::vector<uint8_t> &oid_value,std::vector<uint8_t> &out)
{
    std::vector<std::vector<uint8_t> > extensions;
    if(!cert_ext_list(cert,extensions))
    {
        return false;
    }
    bool found=false;
    for(size_t i=0; i<extensions.size(); i++)
    {
        if(!extension_has_oid_value(extensions[i],oid_value))
        {
            continue;
        }
        uint8_t tag=0;
        std::vector<uint8_t> value;
        if(!der_tlv_parts(extensions[i],tag,value) || (tag!=0x30))
        {
            return false;
        }
        value.insert(value.end(),{0x05,0x00});
        extensions[i]=der_build_tlv(0x30,value);
        found=true;
        break;
    }
    if(!found)
    {
        return false;
    }
    return cert_rebuild_with_extensions(cert,extensions,out);
}

static bool cert_mutate_extension_wrapper(const std::vector<uint8_t> &cert,bool wrapper_trailing,bool sequence_trailing,std::vector<uint8_t> &out)
{
    size_t offset=0;
    uint8_t tag=0;
    std::vector<uint8_t> cert_value;
    if(!der_parse_tlv(cert.data(),cert.size(),offset,tag,cert_value,cert_value) || (tag!=0x30) || (offset!=cert.size()))
    {
        return false;
    }
    std::vector<std::vector<uint8_t> > cert_fields;
    if(!der_split_children(cert_value,cert_fields) || (cert_fields.size()<3))
    {
        return false;
    }
    uint8_t tbs_tag=0;
    std::vector<uint8_t> tbs_value;
    if(!der_tlv_parts(cert_fields[0],tbs_tag,tbs_value) || (tbs_tag!=0x30))
    {
        return false;
    }
    std::vector<std::vector<uint8_t> > tbs_fields;
    if(!der_split_children(tbs_value,tbs_fields))
    {
        return false;
    }
    bool found=false;
    for(size_t i=0; i<tbs_fields.size(); i++)
    {
        uint8_t field_tag=0;
        std::vector<uint8_t> field_value;
        if(!der_tlv_parts(tbs_fields[i],field_tag,field_value) || (field_tag!=0xA3))
        {
            continue;
        }
        if(wrapper_trailing)
        {
            field_value.push_back(0x00);
        }
        else if(sequence_trailing)
        {
            size_t seq_offset=0;
            uint8_t seq_tag=0;
            std::vector<uint8_t> seq_value;
            if(!der_parse_tlv(field_value.data(),field_value.size(),seq_offset,seq_tag,seq_value,seq_value) || (seq_tag!=0x30) || (seq_offset!=field_value.size()))
            {
                return false;
            }
            seq_value.push_back(0x00);
            field_value=der_build_tlv(0x30,seq_value);
        }
        else
        {
            return false;
        }
        tbs_fields[i]=der_build_tlv(0xA3,field_value);
        found=true;
        break;
    }
    if(!found)
    {
        return false;
    }
    std::vector<uint8_t> new_tbs_value;
    for(size_t i=0; i<tbs_fields.size(); i++)
    {
        new_tbs_value.insert(new_tbs_value.end(),tbs_fields[i].begin(),tbs_fields[i].end());
    }
    cert_fields[0]=der_build_tlv(0x30,new_tbs_value);
    std::vector<uint8_t> new_cert_value;
    for(size_t i=0; i<cert_fields.size(); i++)
    {
        new_cert_value.insert(new_cert_value.end(),cert_fields[i].begin(),cert_fields[i].end());
    }
    out=der_build_tlv(0x30,new_cert_value);
    return true;
}

static bool check_policy_ca(const std::vector<uint8_t> &cert,int64_t when,uint16_t required);
static hx509_path_validation_result_t validate_self_anchor(const std::vector<uint8_t> &cert,int64_t when);

static bool test_extension_strict_vectors(void)
{
    const int64_t when=INT64_C(1767225600);
    static const std::vector<uint8_t> oid_basic={0x55,0x1D,0x13};
    static const std::vector<uint8_t> oid_key_usage={0x55,0x1D,0x0F};
    static const std::vector<uint8_t> oid_eku={0x55,0x1D,0x25};
    static const std::vector<uint8_t> oid_server_auth={0x2B,0x06,0x01,0x05,0x05,0x07,0x03,0x01};
    static const std::vector<uint8_t> oid_client_auth={0x2B,0x06,0x01,0x05,0x05,0x07,0x03,0x02};
    std::vector<uint8_t> ca;
    std::vector<uint8_t> leaf;
    if(!hex_decode(x509_ku_ca_hex,ca) || !hex_decode(x509_ku_leaf_hex,leaf))
    {
        return false;
    }
    uint16_t usage=0;
    bool is_ca=false;
    int path_length=-1;
    expect("strict baseline ca",hx509_certificate_basic_constraints_get(ca.data(),ca.size(),&is_ca,&path_length) && is_ca);
    expect("strict baseline leaf",hx509_certificate_basic_constraints_get(leaf.data(),leaf.size(),&is_ca,&path_length) && !is_ca);

    // 重复basicConstraints扩展必须拒绝。
    {
        std::vector<uint8_t> cert;
        expect("dup basic build",cert_duplicate_extension(ca,oid_basic,cert));
        expect("dup basic get",!hx509_certificate_basic_constraints_get(cert.data(),cert.size(),&is_ca,&path_length));
        expect("dup basic policy",!check_policy_ca(cert,when,HX509_KEY_USAGE_KEY_CERT_SIGN));
        expect("dup basic critical",validate_self_anchor(cert,when)==HX509_PATH_VALIDATION_ERROR_CRITICAL_EXTENSION);
        std::vector<uint8_t> leaf_dup;
        expect("dup leaf basic build",cert_duplicate_extension(leaf,oid_basic,leaf_dup));
        expect("dup leaf basic get",!hx509_certificate_basic_constraints_get(leaf_dup.data(),leaf_dup.size(),&is_ca,&path_length));
        expect("dup leaf basic critical",validate_self_anchor(leaf_dup,when)==HX509_PATH_VALIDATION_ERROR_CRITICAL_EXTENSION);
    }

    // 重复extendedKeyUsage扩展必须拒绝，单个合法扩展仍可识别。
    {
        std::vector<uint8_t> eku_payload=der_build_tlv(0x30,der_build_tlv(0x06,oid_server_auth));
        std::vector<uint8_t> eku_ext=make_extension(oid_eku,false,eku_payload);
        std::vector<uint8_t> cert;
        expect("eku single build",cert_add_extension(ca,eku_ext,cert));
        expect("eku single server",hx509_certificate_extended_key_usage_has(cert.data(),cert.size(),oid_server_auth.data(),oid_server_auth.size()));
        expect("eku single client",!hx509_certificate_extended_key_usage_has(cert.data(),cert.size(),oid_client_auth.data(),oid_client_auth.size()));
        expect("eku single critical",validate_self_anchor(cert,when)==HX509_PATH_VALIDATION_OK);
        std::vector<uint8_t> dup_eku;
        expect("eku dup build",cert_add_extension(cert,eku_ext,dup_eku));
        expect("eku dup get",!hx509_certificate_extended_key_usage_has(dup_eku.data(),dup_eku.size(),oid_server_auth.data(),oid_server_auth.size()));
        expect("eku dup critical",validate_self_anchor(dup_eku,when)==HX509_PATH_VALIDATION_ERROR_CRITICAL_EXTENSION);
        // EKU OCTET STRING内尾随字段/非OID必须拒绝。
        std::vector<uint8_t> trailing_payload=eku_payload;
        trailing_payload.push_back(0x05);
        trailing_payload.push_back(0x00);
        std::vector<uint8_t> bad_eku_ext=make_extension(oid_eku,false,trailing_payload);
        std::vector<uint8_t> bad_eku;
        expect("eku trailing build",cert_add_extension(ca,bad_eku_ext,bad_eku));
        expect("eku trailing get",!hx509_certificate_extended_key_usage_has(bad_eku.data(),bad_eku.size(),oid_server_auth.data(),oid_server_auth.size()));
    }

    // 扩展SEQUENCE在extnValue OCTET STRING后带多余字段必须拒绝。
    {
        std::vector<uint8_t> cert;
        expect("octet tail build",cert_append_extension_field(ca,oid_key_usage,cert));
        expect("octet tail key usage",!hx509_certificate_key_usage_get(cert.data(),cert.size(),&usage));
        expect("octet tail basic",!hx509_certificate_basic_constraints_get(cert.data(),cert.size(),&is_ca,&path_length));
        expect("octet tail policy",!check_policy_ca(cert,when,HX509_KEY_USAGE_KEY_CERT_SIGN));
        expect("octet tail critical",validate_self_anchor(cert,when)==HX509_PATH_VALIDATION_ERROR_CRITICAL_EXTENSION);
    }

    // 外层[3]包装或extensions SEQUENCE后的尾随字节必须拒绝。
    {
        std::vector<uint8_t> wrapper_cert;
        expect("wrapper tail build",cert_mutate_extension_wrapper(ca,true,false,wrapper_cert));
        expect("wrapper tail key usage",!hx509_certificate_key_usage_get(wrapper_cert.data(),wrapper_cert.size(),&usage));
        expect("wrapper tail policy",!check_policy_ca(wrapper_cert,when,HX509_KEY_USAGE_KEY_CERT_SIGN));
        expect("wrapper tail critical",validate_self_anchor(wrapper_cert,when)==HX509_PATH_VALIDATION_ERROR_CRITICAL_EXTENSION);
        std::vector<uint8_t> sequence_cert;
        expect("sequence tail build",cert_mutate_extension_wrapper(ca,false,true,sequence_cert));
        expect("sequence tail key usage",!hx509_certificate_key_usage_get(sequence_cert.data(),sequence_cert.size(),&usage));
        expect("sequence tail policy",!check_policy_ca(sequence_cert,when,HX509_KEY_USAGE_KEY_CERT_SIGN));
        expect("sequence tail critical",validate_self_anchor(sequence_cert,when)==HX509_PATH_VALIDATION_ERROR_CRITICAL_EXTENSION);
    }
    return true;
}

static bool check_policy_ca(const std::vector<uint8_t> &cert,int64_t when,uint16_t required)
{
    return hx509_certificate_check_policy(cert.data(),cert.size(),when,true,required);
}

static hx509_path_validation_result_t validate_leaf_with_anchor(const std::vector<uint8_t> &leaf,const std::vector<uint8_t> &anchor,int64_t when)
{
    hx509_certificate_der_t anchors[1];
    anchors[0].der=anchor.data();
    anchors[0].length=anchor.size();
    hx509_path_validation_params_t params;
    memset(&params,0,sizeof(params));
    params.trust_anchors=anchors;
    params.trust_anchor_count=1;
    params.validation_time=when;
    params.revocation_mode=HX509_REVOCATION_MODE_NONE;
    params.purpose=HX509_PURPOSE_ANY;
    return hx509_path_validate(leaf.data(),leaf.size(),NULL,0,&params);
}

static hx509_path_validation_result_t validate_self_anchor(const std::vector<uint8_t> &cert,int64_t when)
{
    hx509_certificate_der_t anchors[1];
    anchors[0].der=cert.data();
    anchors[0].length=cert.size();
    hx509_path_validation_params_t params;
    memset(&params,0,sizeof(params));
    params.trust_anchors=anchors;
    params.trust_anchor_count=1;
    params.validation_time=when;
    params.revocation_mode=HX509_REVOCATION_MODE_NONE;
    params.purpose=HX509_PURPOSE_ANY;
    return hx509_path_validate(cert.data(),cert.size(),NULL,0,&params);
}

static hx509_path_validation_result_t validate_self_purpose(const std::vector<uint8_t> &cert,int64_t when,hx509_key_purpose_t purpose)
{
    hx509_certificate_der_t anchors[1];
    anchors[0].der=cert.data();
    anchors[0].length=cert.size();
    hx509_path_validation_params_t params;
    memset(&params,0,sizeof(params));
    params.trust_anchors=anchors;
    params.trust_anchor_count=1;
    params.validation_time=when;
    params.revocation_mode=HX509_REVOCATION_MODE_NONE;
    params.purpose=purpose;
    return hx509_path_validate(cert.data(),cert.size(),NULL,0,&params);
}

static hx509_path_validation_result_t validate_leaf_purpose(const std::vector<uint8_t> &leaf,const std::vector<uint8_t> &anchor,int64_t when,hx509_key_purpose_t purpose)
{
    hx509_certificate_der_t anchors[1];
    anchors[0].der=anchor.data();
    anchors[0].length=anchor.size();
    hx509_path_validation_params_t params;
    memset(&params,0,sizeof(params));
    params.trust_anchors=anchors;
    params.trust_anchor_count=1;
    params.validation_time=when;
    params.revocation_mode=HX509_REVOCATION_MODE_NONE;
    params.purpose=purpose;
    return hx509_path_validate(leaf.data(),leaf.size(),NULL,0,&params);
}

static std::vector<uint8_t> make_eku_payload(const std::vector<std::vector<uint8_t> > &oids)
{
    std::vector<uint8_t> content;
    for(size_t i=0; i<oids.size(); i++)
    {
        std::vector<uint8_t> oid_tlv=der_build_tlv(0x06,oids[i]);
        content.insert(content.end(),oid_tlv.begin(),oid_tlv.end());
    }
    return der_build_tlv(0x30,content);
}

static bool add_eku(const std::vector<uint8_t> &cert,const std::vector<std::vector<uint8_t> > &oids,bool critical,std::vector<uint8_t> &out)
{
    static const std::vector<uint8_t> oid_eku={0x55,0x1D,0x25};
    return cert_add_extension(cert,make_extension(oid_eku,critical,make_eku_payload(oids)),out);
}

static bool test_key_usage_vectors(void)
{
    const int64_t when=INT64_C(1767225600);
    std::vector<uint8_t> ca;
    std::vector<uint8_t> leaf;
    if(!hex_decode(x509_ku_ca_hex,ca) || !hex_decode(x509_ku_leaf_hex,leaf))
    {
        return false;
    }
    bool ok=true;

    // 合法基线：CA keyCertSign+cRLSign关键扩展可完成路径与策略校验。
    uint16_t usage=0;
    expect("baseline ca get",hx509_certificate_key_usage_get(ca.data(),ca.size(),&usage) && (usage==(HX509_KEY_USAGE_DIGITAL_SIGNATURE|HX509_KEY_USAGE_KEY_CERT_SIGN|HX509_KEY_USAGE_CRL_SIGN)));
    expect("baseline ca policy",check_policy_ca(ca,when,HX509_KEY_USAGE_KEY_CERT_SIGN));
    expect("baseline path",validate_leaf_with_anchor(leaf,ca,when)==HX509_PATH_VALIDATION_OK);

    // 两字节BIT STRING：keyCertSign|decipherOnly必须保留全部已用位。
    {
        static const std::vector<uint8_t> payload={0x03,0x03,0x07,0x04,0x80};
        std::vector<uint8_t> cert;
        expect("decipherOnly build",mutate_key_usage(ca,payload,true,false,cert));
        uint16_t ku=0;
        expect("decipherOnly get",hx509_certificate_key_usage_get(cert.data(),cert.size(),&ku)
               && (ku==(HX509_KEY_USAGE_KEY_CERT_SIGN|HX509_KEY_USAGE_DECIPHER_ONLY)));
        expect("decipherOnly policy",check_policy_ca(cert,when,HX509_KEY_USAGE_KEY_CERT_SIGN));
        expect("decipherOnly path",validate_leaf_with_anchor(leaf,cert,when)==HX509_PATH_VALIDATION_OK);
        static const std::vector<uint8_t> only_payload={0x03,0x03,0x07,0x00,0x80};
        expect("only decipherOnly build",mutate_key_usage(ca,only_payload,false,false,cert));
        expect("only decipherOnly get",hx509_certificate_key_usage_get(cert.data(),cert.size(),&ku) && (ku==HX509_KEY_USAGE_DECIPHER_ONLY));
        expect("only decipherOnly policy reject",!check_policy_ca(cert,when,HX509_KEY_USAGE_KEY_CERT_SIGN));
    }

    // 损坏/非法keyUsage不得被当作扩展不存在而绕过检查。
    {
        static const std::vector<std::vector<uint8_t> > invalid_payloads=
        {
            {0x04,0x02,0x01,0x06},             // 非BIT STRING
            {0x03,0x01,0x01},                   // 无数据字节
            {0x03,0x02,0x08,0x00},              // unused bits越界
            {0x03,0x02,0x01,0x07},              // 未使用位非零
            {0x03,0x04,0x00,0x04,0x06,0x01},   // 超过2字节
            {0x03,0x02,0x01,0x06,0x05,0x00},   // OCTET STRING内尾随字段
            {0x03,0x02,0x01,0x06,0x03,0x02,0x01,0x06} // 完整BIT STRING后尾随
        };
        for(size_t i=0; i<invalid_payloads.size(); i++)
        {
            std::vector<uint8_t> cert;
            char name[64];
            snprintf(name,sizeof(name),"invalid[%u] build",(unsigned)i);
            expect(name,mutate_key_usage(ca,invalid_payloads[i],true,false,cert));
            snprintf(name,sizeof(name),"invalid[%u] get",(unsigned)i);
            expect(name,!hx509_certificate_key_usage_get(cert.data(),cert.size(),&usage));
            snprintf(name,sizeof(name),"invalid[%u] policy",(unsigned)i);
            expect(name,!check_policy_ca(cert,when,HX509_KEY_USAGE_KEY_CERT_SIGN));
            snprintf(name,sizeof(name),"invalid[%u] path",(unsigned)i);
            expect(name,validate_leaf_with_anchor(leaf,cert,when)==HX509_PATH_VALIDATION_ERROR_KEY_USAGE);
        }
        // 叶子证书损坏关键扩展：关键扩展检查 fail-closed。
        std::vector<uint8_t> bad_leaf;
        expect("bad leaf build",mutate_key_usage(leaf,invalid_payloads[4],true,false,bad_leaf));
        expect("bad leaf path critical",validate_self_anchor(bad_leaf,when)==HX509_PATH_VALIDATION_ERROR_CRITICAL_EXTENSION);
        expect("bad leaf policy",!hx509_certificate_check_policy(bad_leaf.data(),bad_leaf.size(),when,false,HX509_KEY_USAGE_KEY_CERT_SIGN));
    }

    // 重复keyUsage扩展必须拒绝。
    {
        static const std::vector<uint8_t> valid_payload={0x03,0x02,0x01,0x06};
        std::vector<uint8_t> cert;
        expect("duplicate build",mutate_key_usage(ca,valid_payload,true,true,cert));
        expect("duplicate get",!hx509_certificate_key_usage_get(cert.data(),cert.size(),&usage));
        expect("duplicate policy",!check_policy_ca(cert,when,HX509_KEY_USAGE_KEY_CERT_SIGN));
        expect("duplicate path",validate_leaf_with_anchor(leaf,cert,when)==HX509_PATH_VALIDATION_ERROR_KEY_USAGE);
        std::vector<uint8_t> dup_leaf;
        expect("duplicate leaf build",mutate_key_usage(leaf,valid_payload,false,true,dup_leaf));
        expect("duplicate leaf path",validate_self_anchor(dup_leaf,when)==HX509_PATH_VALIDATION_ERROR_CRITICAL_EXTENSION);
    }

    // keyCertSign缺失但扩展合法仍需拒绝CA用途检查。
    {
        static const std::vector<uint8_t> no_key_cert_sign={0x03,0x02,0x01,0x80};
        std::vector<uint8_t> cert;
        expect("no keyCertSign build",mutate_key_usage(ca,no_key_cert_sign,true,false,cert));
        expect("no keyCertSign get",hx509_certificate_key_usage_get(cert.data(),cert.size(),&usage)
               && ((usage&HX509_KEY_USAGE_KEY_CERT_SIGN)==0));
        expect("no keyCertSign policy",!check_policy_ca(cert,when,HX509_KEY_USAGE_KEY_CERT_SIGN));
        expect("no keyCertSign path",validate_leaf_with_anchor(leaf,cert,when)==HX509_PATH_VALIDATION_ERROR_KEY_USAGE);
    }
    return ok;
}

static bool test_purpose_vectors(void)
{
    const int64_t when=INT64_C(1767225600);
    std::vector<uint8_t> ca;
    std::vector<uint8_t> leaf;
    if(!hex_decode(x509_ku_ca_hex,ca) || !hex_decode(x509_ku_leaf_hex,leaf))
    {
        return false;
    }
    static const std::vector<uint8_t> oid_server_auth={0x2B,0x06,0x01,0x05,0x05,0x07,0x03,0x01};
    static const std::vector<uint8_t> oid_client_auth={0x2B,0x06,0x01,0x05,0x05,0x07,0x03,0x02};
    static const std::vector<uint8_t> oid_code_signing={0x2B,0x06,0x01,0x05,0x05,0x07,0x03,0x03};
    static const std::vector<uint8_t> oid_email_protection={0x2B,0x06,0x01,0x05,0x05,0x07,0x03,0x04};
    static const std::vector<uint8_t> oid_ocsp_signing={0x2B,0x06,0x01,0x05,0x05,0x07,0x03,0x09};
    static const std::vector<uint8_t> oid_any_eku={0x55,0x1D,0x25,0x00};
    static const std::vector<uint8_t> ku_digital_signature={0x03,0x02,0x07,0x80};
    static const std::vector<uint8_t> ku_key_cert_sign_only={0x03,0x02,0x02,0x04};
    static const std::vector<uint8_t> ku_digital_signature_and_key_cert_sign={0x03,0x02,0x02,0x84};
    static const std::vector<std::vector<uint8_t> > eku_server={oid_server_auth};
    static const std::vector<std::vector<uint8_t> > eku_client={oid_client_auth};
    static const std::vector<std::vector<uint8_t> > eku_code={oid_code_signing};
    static const std::vector<std::vector<uint8_t> > eku_email={oid_email_protection};
    static const std::vector<std::vector<uint8_t> > eku_ocsp={oid_ocsp_signing};
    static const std::vector<std::vector<uint8_t> > eku_code_and_server={oid_code_signing,oid_server_auth};
    static const std::vector<std::vector<uint8_t> > eku_code_and_any={oid_code_signing,oid_any_eku};
    static const std::vector<std::vector<uint8_t> > eku_any={oid_any_eku};

    // 无EKU的叶证书：TLS/email/OCSP按可选EKU处理，codeSigning缺少EKU必须拒绝。
    expect("purpose leaf server",validate_self_purpose(leaf,when,HX509_PURPOSE_SERVER_AUTH)==HX509_PATH_VALIDATION_OK);
    expect("purpose leaf client",validate_self_purpose(leaf,when,HX509_PURPOSE_CLIENT_AUTH)==HX509_PATH_VALIDATION_OK);
    expect("purpose leaf email",validate_self_purpose(leaf,when,HX509_PURPOSE_EMAIL_PROTECTION)==HX509_PATH_VALIDATION_OK);
    expect("purpose leaf ocsp",validate_self_purpose(leaf,when,HX509_PURPOSE_OCSP_SIGNING)==HX509_PATH_VALIDATION_OK);
    expect("purpose leaf code missing eku",validate_self_purpose(leaf,when,HX509_PURPOSE_CODE_SIGNING)==HX509_PATH_VALIDATION_ERROR_PURPOSE);

    // 合法EKU正样本。
    {
        std::vector<uint8_t> cert;
        expect("purpose server eku build",add_eku(leaf,eku_server,false,cert));
        expect("purpose server eku ok",validate_self_purpose(cert,when,HX509_PURPOSE_SERVER_AUTH)==HX509_PATH_VALIDATION_OK);
        expect("purpose server eku client reject",validate_self_purpose(cert,when,HX509_PURPOSE_CLIENT_AUTH)==HX509_PATH_VALIDATION_ERROR_PURPOSE);
        expect("purpose server eku email reject",validate_self_purpose(cert,when,HX509_PURPOSE_EMAIL_PROTECTION)==HX509_PATH_VALIDATION_ERROR_PURPOSE);
        expect("purpose server eku ocsp reject",validate_self_purpose(cert,when,HX509_PURPOSE_OCSP_SIGNING)==HX509_PATH_VALIDATION_ERROR_PURPOSE);
        expect("purpose server eku code reject",validate_self_purpose(cert,when,HX509_PURPOSE_CODE_SIGNING)==HX509_PATH_VALIDATION_ERROR_PURPOSE);
    }
    {
        std::vector<uint8_t> cert;
        expect("purpose client eku build",add_eku(leaf,eku_client,false,cert));
        expect("purpose client eku ok",validate_self_purpose(cert,when,HX509_PURPOSE_CLIENT_AUTH)==HX509_PATH_VALIDATION_OK);
        expect("purpose client eku server reject",validate_self_purpose(cert,when,HX509_PURPOSE_SERVER_AUTH)==HX509_PATH_VALIDATION_ERROR_PURPOSE);
    }
    {
        std::vector<uint8_t> cert;
        expect("purpose email eku build",add_eku(leaf,eku_email,false,cert));
        expect("purpose email eku ok",validate_self_purpose(cert,when,HX509_PURPOSE_EMAIL_PROTECTION)==HX509_PATH_VALIDATION_OK);
    }
    {
        std::vector<uint8_t> cert;
        expect("purpose code eku build",add_eku(leaf,eku_code,false,cert));
        expect("purpose code eku ok",validate_self_purpose(cert,when,HX509_PURPOSE_CODE_SIGNING)==HX509_PATH_VALIDATION_OK);
        expect("purpose code eku server reject",validate_self_purpose(cert,when,HX509_PURPOSE_SERVER_AUTH)==HX509_PATH_VALIDATION_ERROR_PURPOSE);
        std::vector<uint8_t> conflict;
        expect("purpose code server conflict build",add_eku(leaf,eku_code_and_server,false,conflict));
        expect("purpose code server conflict reject",validate_self_purpose(conflict,when,HX509_PURPOSE_CODE_SIGNING)==HX509_PATH_VALIDATION_ERROR_PURPOSE);
        std::vector<uint8_t> conflict_any;
        expect("purpose code any conflict build",add_eku(leaf,eku_code_and_any,false,conflict_any));
        expect("purpose code any conflict reject",validate_self_purpose(conflict_any,when,HX509_PURPOSE_CODE_SIGNING)==HX509_PATH_VALIDATION_ERROR_PURPOSE);
    }
    {
        std::vector<uint8_t> cert;
        expect("purpose ocsp eku build",add_eku(leaf,eku_ocsp,false,cert));
        expect("purpose ocsp eku ok",validate_self_purpose(cert,when,HX509_PURPOSE_OCSP_SIGNING)==HX509_PATH_VALIDATION_OK);
    }
    {
        std::vector<uint8_t> cert;
        expect("purpose any eku build",add_eku(leaf,eku_any,false,cert));
        expect("purpose any eku server reject",validate_self_purpose(cert,when,HX509_PURPOSE_SERVER_AUTH)==HX509_PATH_VALIDATION_ERROR_PURPOSE);
        expect("purpose any eku client reject",validate_self_purpose(cert,when,HX509_PURPOSE_CLIENT_AUTH)==HX509_PATH_VALIDATION_ERROR_PURPOSE);
        expect("purpose any eku email reject",validate_self_purpose(cert,when,HX509_PURPOSE_EMAIL_PROTECTION)==HX509_PATH_VALIDATION_ERROR_PURPOSE);
    }

    // keyUsage允许位：keyCertSign-only不得用于TLS/client/email/OCSP/codeSigning。
    {
        std::vector<uint8_t> key_cert_only;
        expect("purpose keyCertSign build",mutate_key_usage(leaf,ku_key_cert_sign_only,true,false,key_cert_only));
        expect("purpose keyCertSign server reject",validate_self_purpose(key_cert_only,when,HX509_PURPOSE_SERVER_AUTH)==HX509_PATH_VALIDATION_ERROR_KEY_USAGE);
        expect("purpose keyCertSign client reject",validate_self_purpose(key_cert_only,when,HX509_PURPOSE_CLIENT_AUTH)==HX509_PATH_VALIDATION_ERROR_KEY_USAGE);
        expect("purpose keyCertSign email reject",validate_self_purpose(key_cert_only,when,HX509_PURPOSE_EMAIL_PROTECTION)==HX509_PATH_VALIDATION_ERROR_KEY_USAGE);
        expect("purpose keyCertSign ocsp reject",validate_self_purpose(key_cert_only,when,HX509_PURPOSE_OCSP_SIGNING)==HX509_PATH_VALIDATION_ERROR_KEY_USAGE);
        std::vector<uint8_t> key_cert_with_server;
        expect("purpose keyCertSign server eku build",add_eku(key_cert_only,eku_server,false,key_cert_with_server));
        expect("purpose keyCertSign server eku reject",validate_self_purpose(key_cert_with_server,when,HX509_PURPOSE_SERVER_AUTH)==HX509_PATH_VALIDATION_ERROR_KEY_USAGE);
        std::vector<uint8_t> key_cert_with_code;
        expect("purpose keyCertSign code eku build",add_eku(key_cert_only,eku_code,false,key_cert_with_code));
        expect("purpose keyCertSign code reject",validate_self_purpose(key_cert_with_code,when,HX509_PURPOSE_CODE_SIGNING)==HX509_PATH_VALIDATION_ERROR_KEY_USAGE);
    }

    // codeSigning要求keyUsage关键且仅允许签名用途，EKU必须包含codeSigning且不含serverAuth/anyEKU。
    {
        std::vector<uint8_t> ds_only;
        expect("purpose code ds build",mutate_key_usage(leaf,ku_digital_signature,true,false,ds_only));
        std::vector<uint8_t> ds_and_code;
        expect("purpose code ds eku build",add_eku(ds_only,eku_code,false,ds_and_code));
        expect("purpose code ds eku ok",validate_self_purpose(ds_and_code,when,HX509_PURPOSE_CODE_SIGNING)==HX509_PATH_VALIDATION_OK);
        std::vector<uint8_t> ds_and_key_cert_eku;
        expect("purpose code certsign build",mutate_key_usage(leaf,ku_digital_signature_and_key_cert_sign,true,false,ds_and_key_cert_eku));
        std::vector<uint8_t> bad_code_ku;
        expect("purpose code certsign eku build",add_eku(ds_and_key_cert_eku,eku_code,false,bad_code_ku));
        expect("purpose code certsign reject",validate_self_purpose(bad_code_ku,when,HX509_PURPOSE_CODE_SIGNING)==HX509_PATH_VALIDATION_ERROR_KEY_USAGE);
        std::vector<uint8_t> noncritical_ku;
        expect("purpose code noncritical ku build",mutate_key_usage(leaf,ku_digital_signature,false,false,noncritical_ku));
        std::vector<uint8_t> noncritical_code;
        expect("purpose code noncritical eku build",add_eku(noncritical_ku,eku_code,false,noncritical_code));
        expect("purpose code noncritical reject",validate_self_purpose(noncritical_code,when,HX509_PURPOSE_CODE_SIGNING)==HX509_PATH_VALIDATION_ERROR_KEY_USAGE);
    }

    // 中间CA/信任锚的EKU约束。
    {
        std::vector<uint8_t> ca_code;
        expect("purpose ca code eku build",add_eku(ca,eku_code,false,ca_code));
        expect("purpose ca code eku server reject",validate_leaf_purpose(leaf,ca_code,when,HX509_PURPOSE_SERVER_AUTH)==HX509_PATH_VALIDATION_ERROR_PURPOSE);
        std::vector<uint8_t> ca_server;
        expect("purpose ca server eku build",add_eku(ca,eku_server,false,ca_server));
        expect("purpose ca server eku server ok",validate_leaf_purpose(leaf,ca_server,when,HX509_PURPOSE_SERVER_AUTH)==HX509_PATH_VALIDATION_OK);
        std::vector<uint8_t> ca_client;
        expect("purpose ca client eku build",add_eku(ca,eku_client,false,ca_client));
        expect("purpose ca client eku server reject",validate_leaf_purpose(leaf,ca_client,when,HX509_PURPOSE_SERVER_AUTH)==HX509_PATH_VALIDATION_ERROR_PURPOSE);
        std::vector<uint8_t> ca_email;
        expect("purpose ca email eku build",add_eku(ca,eku_email,false,ca_email));
        expect("purpose ca email eku email ok",validate_leaf_purpose(leaf,ca_email,when,HX509_PURPOSE_EMAIL_PROTECTION)==HX509_PATH_VALIDATION_OK);
        expect("purpose ca email eku server reject",validate_leaf_purpose(leaf,ca_email,when,HX509_PURPOSE_SERVER_AUTH)==HX509_PATH_VALIDATION_ERROR_PURPOSE);
    }
    return true;
}

static bool test_name_constraints_extension_strict(void)
{
    const int64_t when=INT64_C(1767225600);
    static const std::vector<uint8_t> oid_name_constraints={0x55,0x1D,0x1E};
    static const std::vector<uint8_t> oid_san={0x55,0x1D,0x11};
    std::vector<uint8_t> ca;
    std::vector<uint8_t> leaf;
    if(!hex_decode(x509_ku_ca_hex,ca) || !hex_decode(x509_ku_leaf_hex,leaf))
    {
        return false;
    }
    std::vector<uint8_t> ca_nc;
    expect("nc build issuer",cert_add_extension(ca,make_extension(oid_name_constraints,true,{0x30,0x00}),ca_nc));
    expect("nc baseline check",hx509_certificate_name_constraints_check(leaf.data(),leaf.size(),ca_nc.data(),ca_nc.size()));
    expect("nc baseline path",validate_leaf_with_anchor(leaf,ca_nc,when)==HX509_PATH_VALIDATION_OK);

    // issuer: 重复NameConstraints扩展必须拒绝。
    {
        std::vector<uint8_t> dup;
        expect("nc dup build",cert_duplicate_extension(ca_nc,oid_name_constraints,dup));
        expect("nc dup unit reject",!hx509_certificate_name_constraints_check(leaf.data(),leaf.size(),dup.data(),dup.size()));
        expect("nc dup path reject",validate_leaf_with_anchor(leaf,dup,when)!=HX509_PATH_VALIDATION_OK);
    }
    // issuer: 畸形外层(尾随字段/尾随包装)必须拒绝。
    {
        std::vector<uint8_t> bad_field;
        expect("nc field tail build",cert_append_extension_field(ca_nc,oid_name_constraints,bad_field));
        expect("nc field tail unit reject",!hx509_certificate_name_constraints_check(leaf.data(),leaf.size(),bad_field.data(),bad_field.size()));
        expect("nc field tail path reject",validate_leaf_with_anchor(leaf,bad_field,when)!=HX509_PATH_VALIDATION_OK);
        std::vector<uint8_t> bad_wrapper;
        expect("nc wrapper tail build",cert_mutate_extension_wrapper(ca_nc,true,false,bad_wrapper));
        expect("nc wrapper tail unit reject",!hx509_certificate_name_constraints_check(leaf.data(),leaf.size(),bad_wrapper.data(),bad_wrapper.size()));
        expect("nc wrapper tail path reject",validate_leaf_with_anchor(leaf,bad_wrapper,when)!=HX509_PATH_VALIDATION_OK);
        std::vector<uint8_t> bad_sequence;
        expect("nc sequence tail build",cert_mutate_extension_wrapper(ca_nc,false,true,bad_sequence));
        expect("nc sequence tail unit reject",!hx509_certificate_name_constraints_check(leaf.data(),leaf.size(),bad_sequence.data(),bad_sequence.size()));
        expect("nc sequence tail path reject",validate_leaf_with_anchor(leaf,bad_sequence,when)!=HX509_PATH_VALIDATION_OK);
    }
    // issuer: 空OCTET STRING或畸形NameConstraints值必须拒绝。
    {
        std::vector<uint8_t> ca_empty;
        expect("nc empty build",cert_add_extension(ca,make_extension(oid_name_constraints,true,{}),ca_empty));
        expect("nc empty unit reject",!hx509_certificate_name_constraints_check(leaf.data(),leaf.size(),ca_empty.data(),ca_empty.size()));
        expect("nc empty path reject",validate_leaf_with_anchor(leaf,ca_empty,when)==HX509_PATH_VALIDATION_ERROR_NAME_CONSTRAINTS);
        std::vector<uint8_t> ca_bad;
        expect("nc malformed build",cert_add_extension(ca,make_extension(oid_name_constraints,true,{0x30,0x00,0x00}),ca_bad));
        expect("nc malformed unit reject",!hx509_certificate_name_constraints_check(leaf.data(),leaf.size(),ca_bad.data(),ca_bad.size()));
        expect("nc malformed path reject",validate_leaf_with_anchor(leaf,ca_bad,when)==HX509_PATH_VALIDATION_ERROR_NAME_CONSTRAINTS);
    }
    // leaf: 重复SAN扩展必须拒绝。
    {
        std::vector<uint8_t> leaf_dup;
        expect("san dup build",cert_duplicate_extension(leaf,oid_san,leaf_dup));
        expect("san dup unit reject",!hx509_certificate_name_constraints_check(leaf_dup.data(),leaf_dup.size(),ca_nc.data(),ca_nc.size()));
        expect("san dup path reject",validate_self_anchor(leaf_dup,when)==HX509_PATH_VALIDATION_ERROR_CRITICAL_EXTENSION);
    }
    // leaf: 损坏/空SAN值必须拒绝。
    {
        std::vector<uint8_t> cert_empty_san;
        expect("san empty build",cert_add_extension(ca,make_extension(oid_san,false,{}),cert_empty_san));
        expect("san empty unit with nc reject",!hx509_certificate_name_constraints_check(cert_empty_san.data(),cert_empty_san.size(),ca_nc.data(),ca_nc.size()));
        expect("san empty unit no nc reject",!hx509_certificate_name_constraints_check(cert_empty_san.data(),cert_empty_san.size(),ca.data(),ca.size()));
        expect("san empty path reject",validate_self_anchor(cert_empty_san,when)!=HX509_PATH_VALIDATION_OK);
        std::vector<uint8_t> cert_bad_san;
        expect("san malformed build",cert_add_extension(ca,make_extension(oid_san,false,{0x04,0x00}),cert_bad_san));
        expect("san malformed unit reject",!hx509_certificate_name_constraints_check(cert_bad_san.data(),cert_bad_san.size(),ca_nc.data(),ca_nc.size()));
        expect("san malformed path reject",validate_self_anchor(cert_bad_san,when)!=HX509_PATH_VALIDATION_OK);
        std::vector<uint8_t> cert_trailing_san;
        std::vector<uint8_t> san_payload=der_build_tlv(0x30,der_build_tlv(0x82,{0x61}));
        san_payload.push_back(0x00);
        expect("san trailing build",cert_add_extension(ca,make_extension(oid_san,false,san_payload),cert_trailing_san));
        expect("san trailing unit reject",!hx509_certificate_name_constraints_check(cert_trailing_san.data(),cert_trailing_san.size(),ca_nc.data(),ca_nc.size()));
        expect("san trailing path reject",validate_self_anchor(cert_trailing_san,when)!=HX509_PATH_VALIDATION_OK);
    }
    // 证书级与路径校验: URI SAN/约束中的NUL必须拒绝，合法URI保持通过。
    {
        std::vector<uint8_t> uri_nul={'h','t','t','p','s',':','/','/','e','v','i','l','.','c','o','m',0,'.','e','x','a','m','p','l','e','.','c','o','m','/'};
        std::vector<uint8_t> uri_ok={'h','t','t','p','s',':','/','/','e','v','i','l','.','e','x','a','m','p','l','e','.','c','o','m','/'};
        std::vector<uint8_t> nc_base={'.','e','x','a','m','p','l','e','.','c','o','m'};
        auto make_uri_nc=[&](const std::vector<uint8_t> &base)
        {
            std::vector<uint8_t> gn=der_build_tlv(0x86,base);
            std::vector<uint8_t> subtree=der_build_tlv(0x30,gn);
            std::vector<uint8_t> list=der_build_tlv(0xA0,subtree);
            return der_build_tlv(0x30,list);
        };
        std::vector<uint8_t> ca_uri_nc;
        expect("uri nc issuer build",cert_add_extension(ca,make_extension(oid_name_constraints,true,make_uri_nc(nc_base)),ca_uri_nc));
        std::vector<uint8_t> leaf_uri_nul;
        std::vector<uint8_t> leaf_uri_ok;
        expect("uri san nul build",cert_add_extension(ca,make_extension(oid_san,false,der_build_tlv(0x30,der_build_tlv(0x86,uri_nul))),leaf_uri_nul));
        expect("uri san ok build",cert_add_extension(ca,make_extension(oid_san,false,der_build_tlv(0x30,der_build_tlv(0x86,uri_ok))),leaf_uri_ok));
        expect("uri nul unit reject",!hx509_certificate_name_constraints_check(leaf_uri_nul.data(),leaf_uri_nul.size(),ca_uri_nc.data(),ca_uri_nc.size()));
        expect("uri nul path reject",validate_self_anchor(leaf_uri_nul,when)!=HX509_PATH_VALIDATION_OK);
        expect("uri ok unit",hx509_certificate_name_constraints_check(leaf_uri_ok.data(),leaf_uri_ok.size(),ca_uri_nc.data(),ca_uri_nc.size()));
        expect("uri ok path",validate_self_anchor(leaf_uri_ok,when)==HX509_PATH_VALIDATION_OK);
    }
    return true;
}

static std::vector<uint8_t> make_basic_constraints_payload(const std::vector<uint8_t> &path_length_integer)
{
    std::vector<uint8_t> fields=der_build_tlv(0x01,{0xFF});
    if(!path_length_integer.empty())
    {
        std::vector<uint8_t> integer=der_build_tlv(0x02,path_length_integer);
        fields.insert(fields.end(),integer.begin(),integer.end());
    }
    return der_build_tlv(0x30,fields);
}

static bool test_basic_constraints_pathlen(void)
{
    const int64_t when=INT64_C(1767225600);
    static const std::vector<uint8_t> oid_basic={0x55,0x1D,0x13};
    std::vector<uint8_t> ca;
    std::vector<uint8_t> leaf;
    if(!hex_decode(x509_ku_ca_hex,ca) || !hex_decode(x509_ku_leaf_hex,leaf))
    {
        return false;
    }
    bool is_ca=false;
    int path_length=-1;
    {
        std::vector<uint8_t> cert;
        expect("bc pathlen 0 build",cert_replace_extension(ca,oid_basic,make_extension(oid_basic,true,make_basic_constraints_payload({0x00})),cert));
        expect("bc pathlen 0 get",hx509_certificate_basic_constraints_get(cert.data(),cert.size(),&is_ca,&path_length) && is_ca && (path_length==0));
        expect("bc pathlen 0 path",validate_leaf_with_anchor(leaf,cert,when)==HX509_PATH_VALIDATION_OK);
    }
    {
        std::vector<uint8_t> cert;
        expect("bc pathlen 255 build",cert_replace_extension(ca,oid_basic,make_extension(oid_basic,true,make_basic_constraints_payload({0x00,0xFF})),cert));
        expect("bc pathlen 255 get",hx509_certificate_basic_constraints_get(cert.data(),cert.size(),&is_ca,&path_length) && is_ca && (path_length==255));
        expect("bc pathlen 255 path",validate_leaf_with_anchor(leaf,cert,when)==HX509_PATH_VALIDATION_OK);
    }
    {
        std::vector<uint8_t> cert;
        expect("bc pathlen 256 build",cert_replace_extension(ca,oid_basic,make_extension(oid_basic,true,make_basic_constraints_payload({0x01,0x00})),cert));
        expect("bc pathlen 256 get reject",!hx509_certificate_basic_constraints_get(cert.data(),cert.size(),&is_ca,&path_length));
        expect("bc pathlen 256 path reject",validate_leaf_with_anchor(leaf,cert,when)!=HX509_PATH_VALIDATION_OK);
    }
    {
        std::vector<uint8_t> cert;
        expect("bc pathlen intmax build",cert_replace_extension(ca,oid_basic,make_extension(oid_basic,true,make_basic_constraints_payload({0x7F,0xFF,0xFF,0xFF})),cert));
        expect("bc pathlen intmax get reject",!hx509_certificate_basic_constraints_get(cert.data(),cert.size(),&is_ca,&path_length));
        expect("bc pathlen intmax path reject",validate_leaf_with_anchor(leaf,cert,when)!=HX509_PATH_VALIDATION_OK);
    }
    {
        std::vector<uint8_t> cert;
        expect("bc pathlen 65535 build",cert_replace_extension(ca,oid_basic,make_extension(oid_basic,true,make_basic_constraints_payload({0x00,0xFF,0xFF})),cert));
        expect("bc pathlen 65535 get reject",!hx509_certificate_basic_constraints_get(cert.data(),cert.size(),&is_ca,&path_length));
    }
    return true;
}

int main(void)
{
    int ret=(test_key_usage_vectors() && test_extension_strict_vectors() && test_purpose_vectors() && test_name_constraints_extension_strict() && test_basic_constraints_pathlen() && (g_fails==0))?0:1;
    printf("hx509_key_usage_test: %s\n",ret==0?"ok":"failed");
    return ret;
}
