/*
 * hasn1_file_pem 单元测试
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>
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
/* 不依赖hrc资源组件:缺少资源时返回NULL */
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
    std::string label;
    std::vector<uint8_t> data;
} hasn1_file_pem_block_t;

typedef std::vector<hasn1_file_pem_block_t> hasn1_file_pem_blocks_t;

static bool hasn1_file_pem_test_decode_callback(void *usr,hasn1_file_pem_event_t event,const char *label,const uint8_t *data,size_t length)
{
    hasn1_file_pem_blocks_t *blocks=(hasn1_file_pem_blocks_t *)usr;
    if(event==HASN1_FILE_PEM_EVENT_BEGIN)
    {
        hasn1_file_pem_block_t block;
        if(label!=NULL)
        {
            block.label=label;
        }
        blocks->push_back(block);
    }
    else if(event==HASN1_FILE_PEM_EVENT_DATA)
    {
        if(blocks->empty() || data==NULL)
        {
            return false;
        }
        blocks->back().data.insert(blocks->back().data.end(),data,data+length);
    }
    else if(event==HASN1_FILE_PEM_EVENT_END)
    {
        if(blocks->empty())
        {
            return false;
        }
    }
    return true;
}

static bool hasn1_file_pem_test_text_callback(void *usr,hasn1_file_pem_event_t event,const char *label,const uint8_t *data,size_t length)
{
    (void)event;
    (void)label;
    std::string *text=(std::string *)usr;
    if(data!=NULL)
    {
        text->append((const char *)data,length);
    }
    return true;
}

static bool hasn1_file_pem_test_decode(const uint8_t *data,size_t data_length,hasn1_file_pem_mode_t mode,size_t chunk_size,hasn1_file_pem_blocks_t &blocks)
{
    blocks.clear();
    hasn1_file_pem_decode_context_t decoder;
    hasn1_file_pem_decode_init(&decoder,mode,hasn1_file_pem_test_decode_callback,&blocks);
    for(size_t i=0; i<data_length;)
    {
        size_t current_length=(data_length-i<chunk_size)?(data_length-i):chunk_size;
        if(!hasn1_file_pem_decode_update(&decoder,data+i,current_length))
        {
            return false;
        }
        i+=current_length;
    }
    return hasn1_file_pem_decode_finish(&decoder);
}

static bool hasn1_file_pem_test_encode(const std::vector<uint8_t> &data,const char *label,const char *header,size_t chunk_size,std::string &text)
{
    text.clear();
    hasn1_file_pem_encode_context_t encoder;
    hasn1_file_pem_encode_init(&encoder,label,header,hasn1_file_pem_test_text_callback,&text);
    for(size_t i=0; i<data.size();)
    {
        size_t current_length=(data.size()-i<chunk_size)?(data.size()-i):chunk_size;
        if(!hasn1_file_pem_encode_update(&encoder,data.data()+i,current_length))
        {
            return false;
        }
        i+=current_length;
    }
    return hasn1_file_pem_encode_finish(&encoder);
}

static bool hasn1_file_pem_test_b64(void)
{
    const char *raw[]=
    {
        "hello world",
        "a very ooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooooong input"
    };
    const char *encoded[]=
    {
        "aGVsbG8gd29ybGQ=",
        "YSB2ZXJ5IG9vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29vb29uZyBpbnB1dA=="
    };
    const char *pem_type="PEMTESTDATA";
    bool ok=true;
    for(size_t i=0; i<sizeof(raw)/sizeof(raw[0]); i++)
    {
        std::string pem=std::string("Some leading text\r\n-----BEGIN ")+pem_type+"-----\n"+encoded[i]+"\n-----END "+pem_type+"-----\n";
        const size_t chunk_sizes[]= {1,2,3,7,pem.length()};
        for(size_t j=0; j<sizeof(chunk_sizes)/sizeof(chunk_sizes[0]); j++)
        {
            hasn1_file_pem_blocks_t blocks;
            bool decode_ok=hasn1_file_pem_test_decode((const uint8_t *)pem.data(),pem.length(),HASN1_FILE_PEM_MODE_PEM,chunk_sizes[j],blocks);
            bool same=decode_ok && (blocks.size()==1) && (blocks[0].label==pem_type)
                      && (blocks[0].data.size()==strlen(raw[i]))
                      && (memcmp(blocks[0].data.data(),raw[i],strlen(raw[i]))==0);
            printf("hcrypto asn1 pem b64 test %d chunk %d: %s\r\n",(int)i,(int)chunk_sizes[j],same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
        }
    }
    return ok;
}

static bool hasn1_file_pem_test_invalid(void)
{
    bool ok=true;
    {
        /*
         * 数据行中出现非Base64字符。
         */
        const char *invalid="-----BEGIN PEMTESTDATA-----\nYWJj\n:YWJj\n-----END PEMTESTDATA-----\n";
        hasn1_file_pem_blocks_t blocks;
        bool decode_ok=hasn1_file_pem_test_decode((const uint8_t *)invalid,strlen(invalid),HASN1_FILE_PEM_MODE_PEM,5,blocks);
        printf("hcrypto asn1 pem invalid char test: %s\r\n",decode_ok?"failed":"ok");
        if(decode_ok)
        {
            ok=false;
        }
    }
    {
        const char *empty="-----BEGIN CERTIFICATE-----\n"
                          "-\n"
                          "-----END CERTIFICATE-----";
        hasn1_file_pem_blocks_t blocks;
        bool decode_ok=hasn1_file_pem_test_decode((const uint8_t *)empty,strlen(empty),HASN1_FILE_PEM_MODE_PEM,3,blocks);
        printf("hcrypto asn1 pem empty payload test: %s\r\n",decode_ok?"failed":"ok");
        if(decode_ok)
        {
            ok=false;
        }
    }
    {
        /*
         * BEGIN/END标签不一致。
         */
        const char *mismatch="-----BEGIN X-----\nYWJj\n-----END Y-----\n";
        hasn1_file_pem_blocks_t blocks;
        bool decode_ok=hasn1_file_pem_test_decode((const uint8_t *)mismatch,strlen(mismatch),HASN1_FILE_PEM_MODE_PEM,4,blocks);
        printf("hcrypto asn1 pem label mismatch test: %s\r\n",decode_ok?"failed":"ok");
        if(decode_ok)
        {
            ok=false;
        }
    }
    return ok;
}

static bool hasn1_file_pem_test_header(void)
{
    /*
     * 带PEM头的数据。
     */
    const char *protected_pem="-----BEGIN RSA PRIVATE KEY-----\n"
                              "Proc-Type: 4,ENCRYPTED\n"
                              "DEK-Info: AES-256-CBC,4A44448ED28992710556549B35100CEA\n"
                              "\n"
                              "Xw3INxKeH+rUUF57mjATpvj6zknVhedwrlRmRvnwlLv5wqIy5Ae4UVLPh7SUswfC\n"
                              "-----END RSA PRIVATE KEY-----\n";
    hasn1_file_pem_blocks_t blocks;
    bool decode_ok=hasn1_file_pem_test_decode((const uint8_t *)protected_pem,strlen(protected_pem),HASN1_FILE_PEM_MODE_PEM,1,blocks);
    bool same=decode_ok && (blocks.size()==1) && (blocks[0].label=="RSA PRIVATE KEY") && (blocks[0].data.size()==48);
    printf("hcrypto asn1 pem header test: %s\r\n",same?"ok":"failed");
    return same;
}

static bool hasn1_file_pem_test_cert_key_cert(void)
{
    const uint8_t *data=hbox_unittest_resource_get("pem/cert-key-cert.pem");
    size_t data_length=hbox_unittest_resource_size("pem/cert-key-cert.pem");
    if((data==NULL) || (data_length==0))
    {
        printf("hcrypto asn1 pem cert-key-cert: skipped(no resource)\r\n");
        return true;
    }

    hasn1_file_pem_blocks_t blocks;
    bool decode_ok=hasn1_file_pem_test_decode(data,data_length,HASN1_FILE_PEM_MODE_PEM,7,blocks);
    bool same=decode_ok && (blocks.size()==3);
    if(same)
    {
        same=(blocks[0].label=="CERTIFICATE") && (blocks[1].label=="PRIVATE KEY") && (blocks[2].label=="CERTIFICATE");
    }
    for(size_t i=0; same && i<blocks.size(); i++)
    {
        same=(!blocks[i].data.empty()) && (blocks[i].data[0]==0x30);
        if(same)
        {
            same=hasn1_ber_parse([](void *usr,size_t depth,size_t index,const hasn1_ber_type_t *type,const hasn1_ber_value_t *value)
            {
                (void)usr;
                (void)depth;
                (void)index;
                (void)type;
                (void)value;
            },NULL,0,blocks[i].data.data(),blocks[i].data.size());
        }
    }
    if(same)
    {
        same=(blocks[0].data==blocks[2].data);
    }
    printf("hcrypto asn1 pem cert-key-cert test: %s\r\n",same?"ok":"failed");
    return same;
}

static bool hasn1_file_pem_test_roundtrip(void)
{
    bool ok=true;
    std::vector<uint8_t> data;
    for(size_t i=0; i<1024; i++)
    {
        data.push_back((uint8_t)((i*37+11)&0xFF));
    }

    {
        std::string text;
        bool encode_ok=hasn1_file_pem_test_encode(data,"TEST DATA",NULL,5,text);
        bool format_ok=encode_ok && (text.find("-----BEGIN TEST DATA-----\n")==0)
                       && (text.find("-----END TEST DATA-----\n")!=std::string::npos);
        if(format_ok)
        {
            /*
             * 检查编码行宽不超过64。
             */
            size_t pos=0;
            while(pos<text.size())
            {
                size_t end=text.find('\n',pos);
                if(end==std::string::npos)
                {
                    break;
                }
                std::string line=text.substr(pos,end-pos);
                if((line.find("-----")==std::string::npos) && (line.size()>HASN1_FILE_PEM_LINE_LENGTH))
                {
                    format_ok=false;
                    break;
                }
                pos=end+1;
            }
        }
        hasn1_file_pem_blocks_t blocks;
        bool decode_ok=hasn1_file_pem_test_decode((const uint8_t *)text.data(),text.size(),HASN1_FILE_PEM_MODE_PEM,11,blocks);
        bool same=format_ok && decode_ok && (blocks.size()==1) && (blocks[0].data==data);
        printf("hcrypto asn1 pem encode/decode roundtrip test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        /*
         * 无装甲Base64。
         */
        std::string text;
        bool encode_ok=hasn1_file_pem_test_encode(data,NULL,NULL,3,text);
        bool format_ok=encode_ok && (text.find("-----")==std::string::npos);
        hasn1_file_pem_blocks_t blocks;
        bool decode_ok=hasn1_file_pem_test_decode((const uint8_t *)text.data(),text.size(),HASN1_FILE_PEM_MODE_BASE64,13,blocks);
        bool same=format_ok && decode_ok && (blocks.size()==1) && (blocks[0].data==data);
        printf("hcrypto asn1 base64 encode/decode roundtrip test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    return ok;
}

static bool hasn1_file_pem_test_binary_auto(void)
{
    bool ok=true;
    std::vector<uint8_t> data;
    for(size_t i=0; i<300; i++)
    {
        data.push_back((uint8_t)(i&0xFF));
    }

    {
        hasn1_file_pem_blocks_t blocks;
        bool decode_ok=hasn1_file_pem_test_decode(data.data(),data.size(),HASN1_FILE_PEM_MODE_AUTO,1,blocks);
        bool same=decode_ok && (blocks.size()==1) && (blocks[0].label.empty()) && (blocks[0].data==data);
        printf("hcrypto asn1 pem auto binary test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const char *pem="  \r\n-----BEGIN PEMTESTDATA-----\naGVsbG8gd29ybGQ=\n-----END PEMTESTDATA-----\n";
        hasn1_file_pem_blocks_t blocks;
        bool decode_ok=hasn1_file_pem_test_decode((const uint8_t *)pem,strlen(pem),HASN1_FILE_PEM_MODE_AUTO,2,blocks);
        bool same=decode_ok && (blocks.size()==1) && (blocks[0].label=="PEMTESTDATA")
                  && (blocks[0].data.size()==11) && (memcmp(blocks[0].data.data(),"hello world",11)==0);
        printf("hcrypto asn1 pem auto armored test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }
    return ok;
}

static bool hasn1_file_pem_test_crlf_bom(void)
{
    const uint8_t bom[]= {0xEF,0xBB,0xBF};
    std::string pem="-----BEGIN PEMTESTDATA-----\r\n";
    pem+="aGVsbG8gd29ybGQ=\r\n";
    pem+="-----END PEMTESTDATA-----\r\n";
    std::vector<uint8_t> data;
    data.insert(data.end(),bom,bom+sizeof(bom));
    data.insert(data.end(),pem.begin(),pem.end());
    hasn1_file_pem_blocks_t blocks;
    bool decode_ok=hasn1_file_pem_test_decode(data.data(),data.size(),HASN1_FILE_PEM_MODE_PEM,1,blocks);
    bool same=decode_ok && (blocks.size()==1) && (blocks[0].data.size()==11)
              && (memcmp(blocks[0].data.data(),"hello world",11)==0);
    printf("hcrypto asn1 pem crlf/bom test: %s\r\n",same?"ok":"failed");
    return same;
}

typedef struct
{
    std::vector<hasn1_file_pem_field_t> fields;
} hasn1_file_pem_field_log_t;

static bool hasn1_file_pem_test_field_callback(void *usr,hasn1_file_pem_object_type_t type,const char *label,hasn1_file_pem_field_t field,const hasn1_file_pem_slice_t *value)
{
    (void)type;
    (void)label;
    if((value==NULL) || (value->data==NULL) || (value->length==0))
    {
        return false;
    }
    hasn1_file_pem_field_log_t *log=(hasn1_file_pem_field_log_t *)usr;
    log->fields.push_back(field);
    return true;
}

static bool hasn1_file_pem_test_has_field(const hasn1_file_pem_field_log_t &log,hasn1_file_pem_field_t field)
{
    return std::find(log.fields.begin(),log.fields.end(),field)!=log.fields.end();
}

static bool hasn1_file_pem_test_load_resource(const char *name,std::string &label,std::vector<uint8_t> &der)
{
    const uint8_t *data=hbox_unittest_resource_get(name);
    size_t data_length=hbox_unittest_resource_size(name);
    if((data==NULL) || (data_length==0))
    {
        return false;
    }
    hasn1_file_pem_blocks_t blocks;
    if(!hasn1_file_pem_test_decode(data,data_length,HASN1_FILE_PEM_MODE_PEM,9,blocks) || (blocks.size()!=1))
    {
        return false;
    }
    label=blocks[0].label;
    der=blocks[0].data;
    return !der.empty();
}

static bool hasn1_file_pem_test_objects(void)
{
    bool ok=true;

    std::vector<uint8_t> rsa_private_modulus;
    {
        std::string label;
        std::vector<uint8_t> der;
        bool loaded=hasn1_file_pem_test_load_resource("pem/alt1-key.pem",label,der);
        hasn1_file_pem_object_t object;
        hasn1_file_pem_field_log_t log;
        bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,hasn1_file_pem_test_field_callback,&log);
        bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY)
                  && (object.data.rsa_private_key.algorithm.length>0)
                  && (object.data.rsa_private_key.private_key.length>0)
                  && (object.data.rsa_private_key.modulus.length>0)
                  && (object.data.rsa_private_key.public_exponent.length>0)
                  && (object.data.rsa_private_key.private_exponent.length>0)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_MODULUS)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_PRIVATE_EXPONENT);
        if(same)
        {
            hasn1_file_pem_slice_t value;
            same=hasn1_file_pem_slice_value(&object.data.rsa_private_key.modulus,&value);
            if(same)
            {
                rsa_private_modulus.assign(value.data,value.data+value.length);
            }
        }
        printf("hcrypto asn1 pem PKCS#8 object test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        std::string label;
        std::vector<uint8_t> der;
        bool loaded=hasn1_file_pem_test_load_resource("pem/rsapublickey.pem",label,der);
        hasn1_file_pem_object_t object;
        hasn1_file_pem_field_log_t log;
        bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,hasn1_file_pem_test_field_callback,&log);
        bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY)
                  && (object.data.rsa_public_key.algorithm.length>0)
                  && (object.data.rsa_public_key.public_key.length>0)
                  && (object.data.rsa_public_key.modulus.length>0)
                  && (object.data.rsa_public_key.public_exponent.length>0)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_MODULUS);
        printf("hcrypto asn1 pem SubjectPublicKeyInfo object test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        std::string label;
        std::vector<uint8_t> der;
        bool loaded=hasn1_file_pem_test_load_resource("pem/rsapublickey-pkcs1.pem",label,der);
        hasn1_file_pem_object_t object;
        bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,NULL,NULL);
        bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_RSA_PUBLIC_KEY)
                  && (object.data.rsa_public_key.modulus.length>0)
                  && (object.data.rsa_public_key.public_exponent.length>0);
        printf("hcrypto asn1 pem RSA public key object test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        std::string label;
        std::vector<uint8_t> der;
        bool loaded=hasn1_file_pem_test_load_resource("emqx/client-key.pem",label,der);
        hasn1_file_pem_object_t object;
        bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,NULL,NULL);
        bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_RSA_PRIVATE_KEY)
                  && (object.data.rsa_private_key.modulus.length>0)
                  && (object.data.rsa_private_key.private_exponent.length>0);
        printf("hcrypto asn1 pem RSA private key object test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        std::string label;
        std::vector<uint8_t> der;
        bool loaded=hasn1_file_pem_test_load_resource("pem/alt1-cert.pem",label,der);
        hasn1_file_pem_object_t object;
        hasn1_file_pem_field_log_t log;
        bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,hasn1_file_pem_test_field_callback,&log);
        bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE)
                  && (object.data.certificate.tbs_certificate.length>0)
                  && (object.data.certificate.version.length>0)
                  && (object.data.certificate.serial_number.length>0)
                  && (object.data.certificate.issuer.length>0)
                  && (object.data.certificate.subject.length>0)
                  && (object.data.certificate.not_before.length>0)
                  && (object.data.certificate.not_after.length>0)
                  && (object.data.certificate.subject_public_key_info.length>0)
                  && (object.data.certificate.signature_algorithm.length>0)
                  && (object.data.certificate.signature.length>0)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_SUBJECT)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_EXTENSIONS);
        if(same && !rsa_private_modulus.empty())
        {
            hasn1_file_pem_object_t public_key_object;
            hasn1_file_pem_slice_t public_key_slice=object.data.certificate.subject_public_key_info;
            same=hasn1_file_pem_parse_object(public_key_slice.data,public_key_slice.length,"PUBLIC KEY",&public_key_object,NULL,NULL);
            if(same)
            {
                hasn1_file_pem_slice_t modulus_value;
                same=hasn1_file_pem_slice_value(&public_key_object.data.rsa_public_key.modulus,&modulus_value);
                if(same)
                {
                    same=(modulus_value.length==rsa_private_modulus.size())
                         && (memcmp(modulus_value.data,rsa_private_modulus.data(),modulus_value.length)==0);
                }
            }
        }
        printf("hcrypto asn1 pem certificate object test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        std::string label;
        std::vector<uint8_t> der;
        bool loaded=hasn1_file_pem_test_load_resource("pem/req.pem",label,der);
        hasn1_file_pem_object_t object;
        hasn1_file_pem_field_log_t log;
        bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,hasn1_file_pem_test_field_callback,&log);
        bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE_REQUEST)
                  && (object.data.certificate_request.certification_request_info.length>0)
                  && (object.data.certificate_request.version.length>0)
                  && (object.data.certificate_request.subject.length>0)
                  && (object.data.certificate_request.subject_public_key_info.length>0)
                  && (object.data.certificate_request.signature_algorithm.length>0)
                  && (object.data.certificate_request.signature.length>0)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_SUBJECT)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_ATTRIBUTES);
        printf("hcrypto asn1 pem certificate request object test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        std::string label;
        std::vector<uint8_t> der;
        bool loaded=hasn1_file_pem_test_load_resource("pem/dsa-private.pem",label,der);
        hasn1_file_pem_object_t object;
        hasn1_file_pem_field_log_t log;
        bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,hasn1_file_pem_test_field_callback,&log);
        bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_DSA_PRIVATE_KEY)
                  && (object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_DSA)
                  && (object.data.dsa_private_key.version.length>0)
                  && (object.data.dsa_private_key.p.length>0)
                  && (object.data.dsa_private_key.q.length>0)
                  && (object.data.dsa_private_key.g.length>0)
                  && (object.data.dsa_private_key.public_key.length>0)
                  && (object.data.dsa_private_key.private_key.length>0)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_P)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_G);
        printf("hcrypto asn1 pem DSA private key object test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        std::string label;
        std::vector<uint8_t> der;
        bool loaded=hasn1_file_pem_test_load_resource("pem/ec-private.pem",label,der);
        hasn1_file_pem_object_t object;
        hasn1_file_pem_field_log_t log;
        bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,hasn1_file_pem_test_field_callback,&log);
        bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_EC_PRIVATE_KEY)
                  && (object.data.pkey.algorithm_type==HASN1_FILE_PEM_PKEY_ALGORITHM_EC)
                  && (object.data.ec_private_key.version.length>0)
                  && (object.data.ec_private_key.private_key.length>0)
                  && (object.data.ec_private_key.parameters.length>0)
                  && (object.data.ec_private_key.public_key.length>0)
                  && hasn1_file_pem_test_has_field(log,HASN1_FILE_PEM_FIELD_PARAMETERS);
        printf("hcrypto asn1 pem EC private key object test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const char *names[]= {"pem/ed25519-private.pem","pem/ed448-private.pem","pem/x25519-private.pem"};
        const hasn1_file_pem_pkey_algorithm_t algorithms[]=
        {
            HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519,
            HASN1_FILE_PEM_PKEY_ALGORITHM_ED448,
            HASN1_FILE_PEM_PKEY_ALGORITHM_X25519
        };
        for(size_t i=0; i<sizeof(names)/sizeof(names[0]); i++)
        {
            std::string label;
            std::vector<uint8_t> der;
            bool loaded=hasn1_file_pem_test_load_resource(names[i],label,der);
            hasn1_file_pem_object_t object;
            bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,NULL,NULL);
            bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY)
                      && (object.data.pkey.algorithm_type==algorithms[i])
                      && (object.data.pkey.algorithm.length>0)
                      && (object.data.pkey.private_key.length>0);
            printf("hcrypto asn1 pem private key object test %d: %s\r\n",(int)i,same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
        }
    }

    {
        const char *names[]= {"pem/ed25519-public.pem","pem/ec-public.pem","pem/dsa-public.pem","pem/sm2-public.pem","pem/x25519-public.pem","pem/ed448-public.pem","pem/x448-public.pem"};
        const hasn1_file_pem_pkey_algorithm_t algorithms[]=
        {
            HASN1_FILE_PEM_PKEY_ALGORITHM_ED25519,
            HASN1_FILE_PEM_PKEY_ALGORITHM_EC,
            HASN1_FILE_PEM_PKEY_ALGORITHM_DSA,
            HASN1_FILE_PEM_PKEY_ALGORITHM_SM2,
            HASN1_FILE_PEM_PKEY_ALGORITHM_X25519,
            HASN1_FILE_PEM_PKEY_ALGORITHM_ED448,
            HASN1_FILE_PEM_PKEY_ALGORITHM_X448
        };
        for(size_t i=0; i<sizeof(names)/sizeof(names[0]); i++)
        {
            std::string label;
            std::vector<uint8_t> der;
            bool loaded=hasn1_file_pem_test_load_resource(names[i],label,der);
            hasn1_file_pem_object_t object;
            bool parsed=loaded && hasn1_file_pem_parse_object(der.data(),der.size(),label.c_str(),&object,NULL,NULL);
            bool same=parsed && (object.type==HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY)
                      && (object.data.pkey.algorithm_type==algorithms[i])
                      && (object.data.pkey.algorithm.length>0)
                      && (object.data.pkey.public_key.length>0);
            printf("hcrypto asn1 pem public key object test %d: %s\r\n",(int)i,same?"ok":"failed");
            if(!same)
            {
                ok=false;
            }
        }
    }

    return ok;
}

static bool hasn1_file_pem_test_crypto_api(void)
{
    bool ok=true;

    {
        const uint8_t *pem=hbox_unittest_resource_get("pem/rsapublickey.pem");
        size_t pem_length=hbox_unittest_resource_size("pem/rsapublickey.pem");
        hrsa2048_public_key_t public_key;
        memset(&public_key,0,sizeof(public_key));
        bool read_ok=(pem!=NULL) && hasn1_file_pem_hrsa2048_public_key_read(pem,pem_length,&public_key);
        std::string text;
        bool write_ok=read_ok && hasn1_file_pem_hrsa2048_public_key_write(hasn1_file_pem_test_text_callback,&text,&public_key);
        hrsa2048_public_key_t public_key2;
        memset(&public_key2,0,sizeof(public_key2));
        bool read_back=write_ok && hasn1_file_pem_hrsa2048_public_key_read((const uint8_t *)text.data(),text.size(),&public_key2);
        bool same=read_back && (memcmp(&public_key,&public_key2,sizeof(public_key))==0);
        printf("hcrypto asn1 pem RSA2048 public key API test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const uint8_t *public_pem=hbox_unittest_resource_get("pem/rsa1024-public.pem");
        size_t public_pem_length=hbox_unittest_resource_size("pem/rsa1024-public.pem");
        hrsa1024_public_key_t public_key;
        memset(&public_key,0,sizeof(public_key));
        bool public_read=hasn1_file_pem_hrsa1024_public_key_read(public_pem,public_pem_length,&public_key);
        std::string public_text;
        bool public_write=public_read && hasn1_file_pem_hrsa1024_public_key_write(hasn1_file_pem_test_text_callback,&public_text,&public_key);
        hrsa1024_public_key_t public_key2;
        memset(&public_key2,0,sizeof(public_key2));
        bool public_read_back=public_write && hasn1_file_pem_hrsa1024_public_key_read((const uint8_t *)public_text.data(),public_text.size(),&public_key2);

        const uint8_t *private_pem=hbox_unittest_resource_get("pem/rsa1024-private.pem");
        size_t private_pem_length=hbox_unittest_resource_size("pem/rsa1024-private.pem");
        hrsa1024_private_key_t private_key;
        memset(&private_key,0,sizeof(private_key));
        bool private_read=hasn1_file_pem_hrsa1024_private_key_read(private_pem,private_pem_length,&private_key);
        std::string private_text;
        bool private_write=private_read && hasn1_file_pem_hrsa1024_private_key_write(hasn1_file_pem_test_text_callback,&private_text,&private_key,&public_key);
        hrsa1024_private_key_t private_key2;
        memset(&private_key2,0,sizeof(private_key2));
        bool private_read_back=private_write && hasn1_file_pem_hrsa1024_private_key_read((const uint8_t *)private_text.data(),private_text.size(),&private_key2);

        bool same=public_read_back && private_read_back
                  && (memcmp(&public_key,&public_key2,sizeof(public_key))==0)
                  && (memcmp(&private_key,&private_key2,sizeof(private_key))==0);
        printf("hcrypto asn1 pem RSA1024 key API test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const uint8_t *pem=hbox_unittest_resource_get("pem/alt1-key.pem");
        size_t pem_length=hbox_unittest_resource_size("pem/alt1-key.pem");
        hrsa2048_private_key_t private_key;
        memset(&private_key,0,sizeof(private_key));
        bool read_ok=(pem!=NULL) && hasn1_file_pem_hrsa2048_private_key_read(pem,pem_length,&private_key);
        std::string text;
        bool write_ok=read_ok && hasn1_file_pem_hrsa2048_private_key_write(hasn1_file_pem_test_text_callback,&text,&private_key,NULL);
        hrsa2048_private_key_t private_key2;
        memset(&private_key2,0,sizeof(private_key2));
        bool read_back=write_ok && hasn1_file_pem_hrsa2048_private_key_read((const uint8_t *)text.data(),text.size(),&private_key2);
        bool same=read_back && (memcmp(&private_key,&private_key2,sizeof(private_key))==0);
        printf("hcrypto asn1 pem RSA2048 private key API test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const uint8_t *cert_pem=hbox_unittest_resource_get("emqx/client-cert.pem");
        size_t cert_pem_length=hbox_unittest_resource_size("emqx/client-cert.pem");
        hrsa2048_public_key_t public_key;
        memset(&public_key,0,sizeof(public_key));
        bool cert_ok=(cert_pem!=NULL) && hasn1_file_pem_hrsa2048_public_key_read(cert_pem,cert_pem_length,&public_key);

        const uint8_t *key_pem=hbox_unittest_resource_get("emqx/client-key.pem");
        size_t key_pem_length=hbox_unittest_resource_size("emqx/client-key.pem");
        hrsa2048_private_key_t private_key;
        memset(&private_key,0,sizeof(private_key));
        bool key_ok=(key_pem!=NULL) && hasn1_file_pem_hrsa2048_private_key_read(key_pem,key_pem_length,&private_key);
        bool same=cert_ok && key_ok && (memcmp(&public_key.n,&private_key.n,sizeof(public_key.n))==0);
        printf("hcrypto asn1 pem RSA certificate public key API test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const uint8_t *private_pem=hbox_unittest_resource_get("pem/ec-private.pem");
        size_t private_pem_length=hbox_unittest_resource_size("pem/ec-private.pem");
        hecdsa256_private_key_t private_key;
        memset(private_key,0,sizeof(private_key));
        bool private_ok=(private_pem!=NULL) && hasn1_file_pem_hecdsa256_private_key_read(private_pem,private_pem_length,private_key);

        const uint8_t *public_pem=hbox_unittest_resource_get("pem/ec-public.pem");
        size_t public_pem_length=hbox_unittest_resource_size("pem/ec-public.pem");
        hecdsa256_public_key_t public_key;
        memset(public_key,0,sizeof(public_key));
        bool public_ok=(public_pem!=NULL) && hasn1_file_pem_hecdsa256_public_key_read(public_pem,public_pem_length,public_key);

        std::string private_text;
        std::string public_text;
        bool private_write=private_ok && hasn1_file_pem_hecdsa256_private_key_write(hasn1_file_pem_test_text_callback,&private_text,private_key);
        bool public_write=public_ok && hasn1_file_pem_hecdsa256_public_key_write(hasn1_file_pem_test_text_callback,&public_text,public_key);

        hecdsa256_private_key_t private_key2;
        hecdsa256_public_key_t public_key2;
        memset(private_key2,0,sizeof(private_key2));
        memset(public_key2,0,sizeof(public_key2));
        bool private_read_back=private_write && hasn1_file_pem_hecdsa256_private_key_read((const uint8_t *)private_text.data(),private_text.size(),private_key2);
        bool public_read_back=public_write && hasn1_file_pem_hecdsa256_public_key_read((const uint8_t *)public_text.data(),public_text.size(),public_key2);
        bool same=private_read_back && public_read_back
                  && (memcmp(private_key,private_key2,sizeof(private_key))==0)
                  && (memcmp(public_key,public_key2,sizeof(public_key))==0);
        printf("hcrypto asn1 pem ECDSA256 key API test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const uint8_t *private_pem=hbox_unittest_resource_get("pem/sm2-legacy-private.pem");
        size_t private_pem_length=hbox_unittest_resource_size("pem/sm2-legacy-private.pem");
        hsm2_private_key_t private_key;
        memset(private_key,0,sizeof(private_key));
        bool private_read=(private_pem!=NULL) && hasn1_file_pem_hsm2_private_key_read(private_pem,private_pem_length,private_key);

        hsm2_public_key_t public_key;
        memset(public_key,0,sizeof(public_key));
        bool public_from_private=private_read && hsm2_public_key_from_private(&hsm2_curve_sm2,public_key,private_key);

        std::string public_text;
        bool public_write=public_from_private && hasn1_file_pem_hsm2_public_key_write(hasn1_file_pem_test_text_callback,&public_text,public_key);
        hsm2_public_key_t public_key2;
        memset(public_key2,0,sizeof(public_key2));
        bool public_read_back=public_write && hasn1_file_pem_hsm2_public_key_read((const uint8_t *)public_text.data(),public_text.size(),public_key2);

        std::string private_text;
        bool private_write=private_read && hasn1_file_pem_hsm2_private_key_write(hasn1_file_pem_test_text_callback,&private_text,private_key);
        hsm2_private_key_t private_key2;
        memset(private_key2,0,sizeof(private_key2));
        bool private_read_back=private_write && hasn1_file_pem_hsm2_private_key_read((const uint8_t *)private_text.data(),private_text.size(),private_key2);

        bool same=public_read_back && private_read_back
                  && (memcmp(public_key,public_key2,sizeof(public_key))==0)
                  && (memcmp(private_key,private_key2,sizeof(private_key))==0);
        printf("hcrypto asn1 pem SM2 key API test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const uint8_t *private_pem=hbox_unittest_resource_get("pem/sm2-pkcs8-private.pem");
        size_t private_pem_length=hbox_unittest_resource_size("pem/sm2-pkcs8-private.pem");
        hsm2_private_key_t private_key;
        memset(private_key,0,sizeof(private_key));
        bool private_read=(private_pem!=NULL) && hasn1_file_pem_hsm2_private_key_read(private_pem,private_pem_length,private_key);

        const uint8_t *public_pem=hbox_unittest_resource_get("pem/sm2-public.pem");
        size_t public_pem_length=hbox_unittest_resource_size("pem/sm2-public.pem");
        hsm2_public_key_t public_key;
        memset(public_key,0,sizeof(public_key));
        bool public_read=(public_pem!=NULL) && hasn1_file_pem_hsm2_public_key_read(public_pem,public_pem_length,public_key);

        hsm2_public_key_t derived_public_key;
        memset(derived_public_key,0,sizeof(derived_public_key));
        bool derived=private_read && hsm2_public_key_from_private(&hsm2_curve_sm2,derived_public_key,private_key);
        bool same=public_read && derived && (memcmp(public_key,derived_public_key,sizeof(public_key))==0);
        printf("hcrypto asn1 pem SM2 PKCS#8 private/public key API test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

    {
        const uint8_t *cert_pem=hbox_unittest_resource_get("pem/sm2-cert.pem");
        size_t cert_pem_length=hbox_unittest_resource_size("pem/sm2-cert.pem");
        hsm2_public_key_t cert_public_key;
        memset(cert_public_key,0,sizeof(cert_public_key));
        bool cert_read=(cert_pem!=NULL) && hasn1_file_pem_hsm2_public_key_read(cert_pem,cert_pem_length,cert_public_key);

        const uint8_t *public_pem=hbox_unittest_resource_get("pem/sm2-public.pem");
        size_t public_pem_length=hbox_unittest_resource_size("pem/sm2-public.pem");
        hsm2_public_key_t public_key;
        memset(public_key,0,sizeof(public_key));
        bool public_read=(public_pem!=NULL) && hasn1_file_pem_hsm2_public_key_read(public_pem,public_pem_length,public_key);
        bool same=cert_read && public_read && (memcmp(cert_public_key,public_key,sizeof(public_key))==0);
        printf("hcrypto asn1 pem SM2 certificate public key API test: %s\r\n",same?"ok":"failed");
        if(!same)
        {
            ok=false;
        }
    }

#define HASN1_FILE_PEM_TEST_ECDSA_PEM(bits,private_name,public_name,curve) \
    do \
    { \
        const uint8_t *private_pem=hbox_unittest_resource_get(private_name); \
        size_t private_pem_length=hbox_unittest_resource_size(private_name); \
        const uint8_t *public_pem=hbox_unittest_resource_get(public_name); \
        size_t public_pem_length=hbox_unittest_resource_size(public_name); \
        hecdsa##bits##_private_key_t private_key; \
        hecdsa##bits##_public_key_t public_key; \
        hecdsa##bits##_public_key_t derived_public_key; \
        memset(private_key,0,sizeof(private_key)); \
        memset(public_key,0,sizeof(public_key)); \
        memset(derived_public_key,0,sizeof(derived_public_key)); \
        bool private_ok=(private_pem!=NULL) && hasn1_file_pem_hecdsa##bits##_private_key_read(private_pem,private_pem_length,private_key); \
        bool public_ok=(public_pem!=NULL) && hasn1_file_pem_hecdsa##bits##_public_key_read(public_pem,public_pem_length,public_key); \
        bool derived_ok=private_ok && hecdsa##bits##_public_key_from_private(curve,derived_public_key,private_key); \
        bool public_same=public_ok && derived_ok && (memcmp(public_key,derived_public_key,sizeof(public_key))==0); \
        std::string private_text; \
        std::string public_text; \
        bool private_write=private_ok && hasn1_file_pem_hecdsa##bits##_private_key_write(hasn1_file_pem_test_text_callback,&private_text,private_key); \
        bool public_write=public_ok && hasn1_file_pem_hecdsa##bits##_public_key_write(hasn1_file_pem_test_text_callback,&public_text,public_key); \
        hecdsa##bits##_private_key_t private_key2; \
        hecdsa##bits##_public_key_t public_key2; \
        memset(private_key2,0,sizeof(private_key2)); \
        memset(public_key2,0,sizeof(public_key2)); \
        bool private_read_back=private_write && hasn1_file_pem_hecdsa##bits##_private_key_read((const uint8_t *)private_text.data(),private_text.size(),private_key2); \
        bool public_read_back=public_write && hasn1_file_pem_hecdsa##bits##_public_key_read((const uint8_t *)public_text.data(),public_text.size(),public_key2); \
        bool same=public_same && private_read_back && public_read_back \
                  && (memcmp(private_key,private_key2,sizeof(private_key))==0) \
                  && (memcmp(public_key,public_key2,sizeof(public_key))==0); \
        printf("hcrypto asn1 pem ECDSA%d key API test: %s\r\n",(int)bits,same?"ok":"failed"); \
        if(!same) \
        { \
            ok=false; \
        } \
    } while(0)

    HASN1_FILE_PEM_TEST_ECDSA_PEM(224,"pem/ec-p224-private.pem","pem/ec-p224-public.pem",&hecdsa224_curve_secp224r1);
    HASN1_FILE_PEM_TEST_ECDSA_PEM(384,"pem/ec-p384-private.pem","pem/ec-p384-public.pem",&hecdsa384_curve_secp384r1);
    HASN1_FILE_PEM_TEST_ECDSA_PEM(521,"pem/ec-p521-private.pem","pem/ec-p521-public.pem",&hecdsa521_curve_secp521r1);
#undef HASN1_FILE_PEM_TEST_ECDSA_PEM

    {
        uint8_t user_key[HSM4_BLOCK_SIZE]= {0x01,0x23,0x45,0x67,0x89,0xAB,0xCD,0xEF,0xFE,0xDC,0xBA,0x98,0x76,0x54,0x32,0x10};
        hsm4_key_t encrypt_key;
        hsm4_key_t decrypt_key;
        memset(&encrypt_key,0,sizeof(encrypt_key));
        memset(&decrypt_key,0,sizeof(decrypt_key));
        hsm4_set_encrypt_key(user_key,&encrypt_key);
        std::string text;
        bool write_ok=hasn1_file_pem_hsm4_key_write(hasn1_file_pem_test_text_callback,&text,&encrypt_key);
        hsm4_key_t encrypt_key2;
        hsm4_key_t decrypt_key2;
        memset(&encrypt_key2,0,sizeof(encrypt_key2));
        memset(&decrypt_key2,0,sizeof(decrypt_key2));
        bool read_ok=write_ok && hasn1_file_pem_hsm4_key_read((const uint8_t *)text.data(),text.size(),&encrypt_key2,&decrypt_key2);
        uint8_t plain[HSM4_BLOCK_SIZE]= {0};
        uint8_t cipher[HSM4_BLOCK_SIZE]= {0};
        uint8_t output[HSM4_BLOCK_SIZE]= {0};
        for(size_t i=0; i<sizeof(plain); i++)
        {
            plain[i]=(uint8_t)(i*7+3);
        }
        bool crypto_ok=read_ok;
        if(crypto_ok)
        {
            hsm4_encrypt(plain,cipher,&encrypt_key);
            hsm4_decrypt(cipher,output,&decrypt_key2);
            crypto_ok=(memcmp(plain,output,sizeof(plain))==0);
        }
        printf("hcrypto asn1 pem SM4 key API test: %s\r\n",crypto_ok?"ok":"failed");
        if(!crypto_ok)
        {
            ok=false;
        }
    }

    return ok;
}

int hasn1_file_pem_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && hasn1_file_pem_test_b64());
    ok=(ok && hasn1_file_pem_test_invalid());
    ok=(ok && hasn1_file_pem_test_header());
    ok=(ok && hasn1_file_pem_test_cert_key_cert());
    ok=(ok && hasn1_file_pem_test_roundtrip());
    ok=(ok && hasn1_file_pem_test_binary_auto());
    ok=(ok && hasn1_file_pem_test_crlf_bom());
    ok=(ok && hasn1_file_pem_test_objects());
    ok=(ok && hasn1_file_pem_test_crypto_api());
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hasn1_file_pem_test(argc,argv);
}
