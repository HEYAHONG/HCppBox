#include "../../../hcrypto/hx509/hx509.h"
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <vector>
#include <string>

static int g_fails=0;
static void expect(const char *name,bool cond)
{
    if(!cond)
    {
        printf("FAIL %s\n",name);
        g_fails++;
    }
}
static std::vector<uint8_t> ph(const char *s)
{
    std::vector<uint8_t> out;
    while(*s)
    {
        if(*s==' ') { s++; continue; }
        unsigned v=0;
        sscanf(s,"%2x",&v);
        out.push_back((uint8_t)v);
        s+=2;
    }
    return out;
}
struct Tlv
{
    uint8_t tag;
    const uint8_t *raw;
    size_t raw_length;
    const uint8_t *value;
    size_t value_length;
};
// safer tlv_next using base pointer and length
static bool tlv_next_safe(const uint8_t *base,size_t base_len,size_t &off,Tlv &out)
{
    if(off+2>base_len) return false;
    const uint8_t *start=base+off;
    size_t pos=off+1;
    uint8_t tag=base[pos-1];
    size_t l=base[pos++];
    if(l&0x80)
    {
        size_t n=l&0x7f;
        if((n==0)||(n>4)||(pos+n>base_len)) return false;
        l=0;
        for(size_t i=0;i<n;i++) l=(l<<8)|base[pos++];
    }
    if(pos+l>base_len) return false;
    out.tag=tag;
    out.raw=start;
    out.raw_length=pos+l-off;
    out.value=base+pos;
    out.value_length=l;
    off=pos+l;
    return true;
}
struct CertParts
{
    Tlv tbs;
    Tlv spki;
    Tlv signature_value;
    // pointers into cert bytes; keep cert alive
};
static bool parse_cert(const std::vector<uint8_t>&cert,CertParts &parts)
{
    size_t off=0;Tlv seq;
    if(!tlv_next_safe(cert.data(),cert.size(),off,seq)||seq.tag!=0x30||off!=cert.size()) return false;
    std::vector<Tlv> fields;
    size_t i=0;
    while(i<seq.value_length)
    {
        Tlv t;
        if(!tlv_next_safe(seq.value,seq.value_length,i,t)) return false;
        fields.push_back(t);
    }
    if(fields.size()<3) return false;
    parts.tbs=fields[0];
    size_t j=0;
    std::vector<Tlv> tbs_fields;
    while(j<parts.tbs.value_length)
    {
        Tlv t;
        if(!tlv_next_safe(parts.tbs.value,parts.tbs.value_length,j,t)) return false;
        tbs_fields.push_back(t);
    }
    size_t idx=0;
    if(!tbs_fields.empty()&&tbs_fields[0].tag==0xA0) idx++;
    if(tbs_fields.size()<idx+6) return false;
    parts.spki=tbs_fields[idx+5];
    Tlv sig=fields[2];
    if(sig.tag!=0x03||sig.value_length<2||sig.value[0]!=0) return false;
    parts.signature_value.value=sig.value+1;
    parts.signature_value.value_length=sig.value_length-1;
    return true;
}
static std::vector<uint8_t> der_length(size_t length)
{
    std::vector<uint8_t> out;
    if(length<128)
    {
        out.push_back((uint8_t)length);
        return out;
    }
    uint8_t bytes[sizeof(size_t)];
    size_t count=0;
    size_t value=length;
    while(value>0)
    {
        bytes[count++]=(uint8_t)(value&0xFF);
        value>>=8;
    }
    out.push_back((uint8_t)(0x80|count));
    for(size_t i=count; i>0; i--)
    {
        out.push_back(bytes[i-1]);
    }
    return out;
}

static std::vector<uint8_t> der_tlv(uint8_t tag,const std::vector<uint8_t> &value)
{
    std::vector<uint8_t> out;
    out.push_back(tag);
    std::vector<uint8_t> length=der_length(value.size());
    out.insert(out.end(),length.begin(),length.end());
    out.insert(out.end(),value.begin(),value.end());
    return out;
}

static bool build_spki(const Tlv &spki,const std::vector<uint8_t> &public_key,bool wrap_octet_string,std::vector<uint8_t> &out)
{
    size_t offset=0;
    Tlv sequence;
    if(!tlv_next_safe(spki.raw,spki.raw_length,offset,sequence) || (sequence.tag!=0x30) || (offset!=spki.raw_length))
    {
        return false;
    }
    size_t inner=0;
    Tlv algorithm;
    Tlv bit_string;
    if(!tlv_next_safe(sequence.value,sequence.value_length,inner,algorithm) || (algorithm.tag!=0x30))
    {
        return false;
    }
    if(!tlv_next_safe(sequence.value,sequence.value_length,inner,bit_string) || (bit_string.tag!=0x03) || (inner!=sequence.value_length))
    {
        return false;
    }
    std::vector<uint8_t> bits;
    bits.push_back(0);
    if(wrap_octet_string)
    {
        std::vector<uint8_t> wrapped=der_tlv(0x04,public_key);
        bits.insert(bits.end(),wrapped.begin(),wrapped.end());
    }
    else
    {
        bits.insert(bits.end(),public_key.begin(),public_key.end());
    }
    std::vector<uint8_t> sequence_value(algorithm.raw,algorithm.raw+algorithm.raw_length);
    std::vector<uint8_t> bit_tlv=der_tlv(0x03,bits);
    sequence_value.insert(sequence_value.end(),bit_tlv.begin(),bit_tlv.end());
    out=der_tlv(0x30,sequence_value);
    return true;
}

static int hx509_gost_test(void)
{
    auto c256=ph("308201253081d3a00302010202010a300a06082a8503070101030230123110300e060355040313074578616d706c653020170d3031303130313030303030305a180f32303530313233313030303030305a30123110300e060355040313074578616d706c65305e301706082a85030701010101300b06092a85030701020101010343000440742795d4bee884ddf2850fec03ea3faf1844e01d9da60b645093a55e26dfc39978f596cf4d4d0c6cf1d18943d94493d16b9ec0a16d512d2e127cc4691a6318e2a3133011300f0603551d130101ff040530030101ff300a06082a85030701010302034100140b4da9124b09cb0d5ce928ee874273a310129492ec0e29369e3b791248578c1d0e1da5be347c6f1b5256c7aeac200ad64ac77a6f5b3a0e097318e7ae6ee769");
    auto c512=ph("308201aa30820116a00302010202010b300a06082a8503070101030330123110300e060355040313074578616d706c653020170d3031303130313030303030305a180f32303530313233313030303030305a30123110300e060355040313074578616d706c653081a0301706082a85030701010102300b06092a850307010201020003818400048180e1ef30d52c6133ddd99d1d5c41455cf7df4d8b4c925bbc69af1433d15658515add2146850c325c5b81c133be655aa8c4d440e7b98a8d59487b0c7696bcc55d11ecbe7736a9ec357ff2fd39931f4e114cb8cda359270ac7f0e7ff43d9419419ea61fd2ab77f5d9f63523d3b50a04f63e2a0cf51b7c13adc21560f0bd40cc9c737a3133011300f0603551d130101ff040530030101ff300a06082a8503070101030303818100415703d892f1a5f3f68c4353189a7ee207b80b5631ef9d49529a4d6b542c2cfa15aa2eacf11f470fde7d954856903c35fd8f955ef300d95c77534a724a0eee702f86fa60a081091a23dd795e1e3c689ee512a3c82ee0dcc2643c78eea8fcacd35492558486b20f1c9ec197c90699850260c93bcbcd9c5c3317e19344e173ae36");
    auto d256=ph("3A929ADE789BB9BE10ED359DD39A72C10B87C83F80BE18B85C041F4325B62EC1");
    auto d512=ph("0BA6048AADAE241BA40936D47756D7C93091A0E8514669700EE7508E508B102072E8123B2200A0563322DAD2827E2714A2636B7BFD18AADFC62967821FA18DD4");
    expect("alg256",hx509_signature_algorithm_get(c256.data(),c256.size())==HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_256);
    expect("alg512",hx509_signature_algorithm_get(c512.data(),c512.size())==HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512);
    expect("dig256",hx509_signature_digest_get(c256.data(),c256.size())==HX509_DIGEST_ALGORITHM_STREEBOG_256);
    expect("dig512",hx509_signature_digest_get(c512.data(),c512.size())==HX509_DIGEST_ALGORITHM_STREEBOG_512);
    expect("self256",hx509_certificate_verify_self(c256.data(),c256.size()));
    expect("self512",hx509_certificate_verify_self(c512.data(),c512.size()));

    auto tampered=c256;
    tampered[tampered.size()-10]^=1;
    expect("self tamper",!hx509_certificate_verify_self(tampered.data(),tampered.size()));
    tampered=c256;
    tampered[20]^=1;
    expect("tbs tamper",!hx509_certificate_verify_self(tampered.data(),tampered.size()));

    CertParts p256{},p512{};
    expect("parse certs",parse_cert(c256,p256)&&parse_cert(c512,p512));

    static const uint8_t alg256_der[]={0x30,0x0a,0x06,0x08,0x2a,0x85,0x03,0x07,0x01,0x01,0x03,0x02};
    static const uint8_t alg512_der[]={0x30,0x0a,0x06,0x08,0x2a,0x85,0x03,0x07,0x01,0x01,0x03,0x03};
    // DER signature algorithm length is 12 for both
    for(int which=0;which<2;which++)
    {
        const auto &cert=which?c512:c256;
        const auto &priv=which?d512:d256;
        CertParts parts;
        parse_cert(cert,parts);
        hx509_private_key_t key;
        memset(&key,0,sizeof(key));
        key.gost_curve=which?HGOST_CURVE_GC512_TEST:HGOST_CURVE_GC256A;
        key.gost_private_key=priv.data();
        key.gost_private_key_length=priv.size();
        uint8_t sig[128];
        size_t siglen=sizeof(sig);
        hx509_signature_algorithm_t alg=which?HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512:HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_256;
        expect("tbs sign",hx509_tbs_sign(alg,parts.tbs.raw,parts.tbs.raw_length,&key,sig,&siglen));
        expect("sig len",siglen==(which?128u:64u));
        const uint8_t *alg_der=which?alg512_der:alg256_der;
        size_t alg_der_len=sizeof(alg256_der);
        expect("verify signed tbs",hx509_public_key_verify(parts.spki.raw,parts.spki.raw_length,alg_der,alg_der_len,sig,siglen,parts.tbs.raw,parts.tbs.raw_length));
        sig[0]^=1;
        expect("verify tampered sig",!hx509_public_key_verify(parts.spki.raw,parts.spki.raw_length,alg_der,alg_der_len,sig,siglen,parts.tbs.raw,parts.tbs.raw_length));
    }
    // 原始GOST公钥(首字节04且恰为04 3E/04 7E)不得误判为OCTET STRING,正常OCTET STRING包装仍兼容。
    {
        auto priv256=ph("7a36000000000000000000000000000000000000000000000000000000000000");
        auto pub256=ph("043ea4979272e761b571adf383666761389828996a29c19a85db9e5afa38e985083be622980abf6aa38964727812734871b2b87eadc604738c770b03ed36049a");
        auto priv512=ph("4be20400000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000");
        auto pub512=ph("047e1849092f824bc728be17530e5794c7497eef4e056846eb2dd4d61a9ae57f441335cac9e267c1ac450c25d4f7ce448830abd3d7ac6c657691b9bd7945f81ab4b364d86ab27cb79964c58cdf3b10fda905b298ac06833fd349f695efeb3d9a0ef44f1a1f0ec8cd6bf8f362a12092f8cf116e4edbeb9cf14e9ea5b0cd198329");
        static const uint8_t alg256_der[]={0x30,0x0a,0x06,0x08,0x2a,0x85,0x03,0x07,0x01,0x01,0x03,0x02};
        static const uint8_t alg512_der[]={0x30,0x0a,0x06,0x08,0x2a,0x85,0x03,0x07,0x01,0x01,0x03,0x03};
        const uint8_t message[]="raw gost public key";
        for(int which=0; which<2; which++)
        {
            const auto &priv=which?priv512:priv256;
            const auto &pub=which?pub512:pub256;
            const auto &cert=which?c512:c256;
            expect("raw key prefix",(pub.size()==(which?128u:64u)) && (pub[0]==0x04) && (pub[1]==(which?0x7e:0x3e)));
            CertParts parts{};
            expect("raw cert parse",parse_cert(cert,parts));
            std::vector<uint8_t> priv_be(priv.rbegin(),priv.rend());
            hx509_private_key_t key;
            memset(&key,0,sizeof(key));
            key.gost_curve=which?HGOST_CURVE_GC512_TEST:HGOST_CURVE_GC256A;
            key.gost_private_key=priv_be.data();
            key.gost_private_key_length=priv_be.size();
            hx509_signature_algorithm_t alg=which?HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_512:HX509_SIGNATURE_ALGORITHM_GOST_R3410_2012_256;
            const uint8_t *alg_der=which?alg512_der:alg256_der;
            size_t alg_der_len=sizeof(alg256_der);
            for(int wrap=0; wrap<2; wrap++)
            {
                std::vector<uint8_t> spki;
                expect("raw spki build",build_spki(parts.spki,pub,wrap!=0,spki));
                uint8_t sig[128];
                size_t siglen=sizeof(sig);
                expect("raw key sign",hx509_tbs_sign(alg,message,sizeof(message)-1,&key,sig,&siglen));
                expect("raw key verify",hx509_public_key_verify(spki.data(),spki.size(),alg_der,alg_der_len,sig,siglen,message,sizeof(message)-1));
            }
        }
    }
    // unknown/corrupt OID checks
    auto bad=c256;
    bad[17]^=1;
    expect("unknown alg",hx509_signature_algorithm_get(bad.data(),bad.size())==HX509_SIGNATURE_ALGORITHM_UNKNOWN || !hx509_certificate_verify_self(bad.data(),bad.size()));
    return g_fails==0?0:1;
}
int main(void)
{
    int ret=hx509_gost_test();
    printf("hx509_gost_test: %s\n",ret==0?"ok":"failed");
    return ret;
}
