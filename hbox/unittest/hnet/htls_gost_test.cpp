#define HTLS_ENABLE_INTERNAL_TEST_API 1
#include "../../hnet/tls/htls_tls.h"
#include "../../hnet/tls/htls_quic.h"
#include "../../hnet/tls/htls_internal.h"
#include <cstdio>
#include <cstring>
#include <vector>
#include <algorithm>
#include <cstdint>

struct gost_test_link {
    std::vector<uint8_t> c2s;
    std::vector<uint8_t> s2c;
};
struct gost_test_endpoint {
    gost_test_link *link;
    bool client;
};
static int gost_test_read(htls_net_t *net,uint8_t *buf,size_t len)
{
    gost_test_endpoint *ep=(gost_test_endpoint *)htls_net_get_user(net);
    std::vector<uint8_t> &q=ep->client?ep->link->s2c:ep->link->c2s;
    if(q.empty()) return 0;
    size_t n=(std::min)(len,q.size());
    n=(std::min)(n,(size_t)1200);
    memcpy(buf,q.data(),n);
    q.erase(q.begin(),q.begin()+(std::ptrdiff_t)n);
    return (int)n;
}
static int gost_test_write(htls_net_t *net,const uint8_t *buf,size_t len)
{
    gost_test_endpoint *ep=(gost_test_endpoint *)htls_net_get_user(net);
    std::vector<uint8_t> &q=ep->client?ep->link->c2s:ep->link->s2c;
    if(q.size()>200000) return 0;
    size_t n=(std::min)(len,(size_t)1200);
    q.insert(q.end(),buf,buf+n);
    return (int)n;
}
static int gost_test_dummy_read(htls_net_t *net,uint8_t *buf,size_t len)
{
    (void)net;
    (void)buf;
    (void)len;
    return 0;
}
static int gost_test_dummy_write(htls_net_t *net,const uint8_t *buf,size_t len)
{
    (void)net;
    (void)buf;
    return (int)len;
}
static bool test_default_off(void)
{
    static const uint16_t gost_suites[]={
        HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC,
        HTLS_CIPHER_GOSTR341112_256_WITH_MAGMA_CTR_OMAC,
        HTLS_CIPHER_GOSTR341112_256_WITH_28147_CNT_IMIT,
        HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_L,
        HTLS_CIPHER_GOSTR341112_256_WITH_MAGMA_MGM_L,
        HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_S,
        HTLS_CIPHER_GOSTR341112_256_WITH_MAGMA_MGM_S
    };
    htls_tls_config_t config;
    htls_tls_config_init(&config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_FULL);
    config.net.read_callback=gost_test_dummy_read;
    config.net.write_callback=gost_test_dummy_write;
    config.min_version=HTLS_VERSION_TLS12;
    config.max_version=HTLS_VERSION_TLS13;
    config.verify_mode=HTLS_VERIFY_NONE;
    htls_context_t *context=htls_context_create(&config);
    if(context==NULL)
    {
        return false;
    }
    bool ok=true;
    for(size_t i=0;i<sizeof(gost_suites)/sizeof(gost_suites[0]);i++)
    {
        if(htls_internal_test_cipher_suite_allowed(context,gost_suites[i]))
        {
            ok=false;
        }
    }
    htls_context_free(context);
    return ok;
}
static std::vector<uint8_t> parse_hex(const char *s)
{
    std::vector<uint8_t> out;
    while(*s)
    {
        unsigned v=0;
        sscanf(s,"%2x",&v);
        out.push_back((uint8_t)v);
        s+=2;
    }
    return out;
}
static bool run_one(uint16_t suite,uint16_t minver,uint16_t maxver,const char *cert_hex,const char *priv_hex,htls_gost_curve_t curve,bool client_auth=false)
{
    std::vector<uint8_t> cert=parse_hex(cert_hex);
    std::vector<uint8_t> priv=parse_hex(priv_hex);
    gost_test_link link;
    gost_test_endpoint cep={&link,true};
    gost_test_endpoint sep={&link,false};
    htls_tls_config_t cc,sc;
    htls_tls_config_init(&cc,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_FULL);
    htls_tls_config_init(&sc,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_FULL);
    htls_tls_config_set_io(&cc,gost_test_read,gost_test_write,&cep);
    htls_tls_config_set_io(&sc,gost_test_read,gost_test_write,&sep);
    cc.cipher_suites=&suite; cc.cipher_suite_count=1;
    sc.cipher_suites=&suite; sc.cipher_suite_count=1;
    cc.min_version=minver; cc.max_version=maxver;
    sc.min_version=minver; sc.max_version=maxver;
    htls_tls_config_set_verify(&cc,HTLS_VERIFY_PEER,cert.data(),cert.size(),NULL,false);
    htls_tls_config_set_certificate(&sc,cert.data(),cert.size(),NULL,0);
    htls_tls_config_set_gost_private_key(&sc,curve,priv.data(),priv.size());
    htls_certificate_t anchor;
    if(client_auth)
    {
        anchor.der=cert.data();
        anchor.length=cert.size();
        htls_tls_config_set_certificate(&cc,cert.data(),cert.size(),NULL,0);
        htls_tls_config_set_gost_private_key(&cc,curve,priv.data(),priv.size());
        htls_tls_config_set_client_auth(&sc,true,true,&anchor,1);
    }
    if(!htls_tls_config_check(&sc)) { printf("config check server failed suite %04x\n",suite); return false; }
    if(!htls_tls_config_check(&cc)) { printf("config check client failed suite %04x\n",suite); return false; }
    htls_context_t *client=htls_context_create(&cc);
    htls_context_t *server=htls_context_create(&sc);
    if(!client||!server) { printf("ctx create failed suite %04x\n",suite); return false; }
    bool cok=false,sok=false,ok=true;
    for(int i=0;i<200000 && ok && !(cok&&sok);i++)
    {
        htls_result_t r=htls_connect(client);
        if(r==HTLS_OK) cok=true; else if(r!=HTLS_WANT_READ&&r!=HTLS_WANT_WRITE) { htls_error_t hist[8]; size_t hn=htls_get_error_history(client,hist,8); printf("client fail suite %04x err %d hist",suite,htls_get_error(client)); for(size_t hi=0;hi<hn;hi++) printf(" %d",hist[hi]); printf("\n"); ok=false; }
        r=htls_connect(server);
        if(r==HTLS_OK) sok=true; else if(r!=HTLS_WANT_READ&&r!=HTLS_WANT_WRITE) { printf("server fail suite %04x err %d\n",suite,htls_get_error(server)); ok=false; }
    }
    bool connected=ok&&cok&&sok;
    if(connected)
    {
        uint8_t msg[77];
        for(size_t i=0;i<sizeof(msg);i++) msg[i]=(uint8_t)(i*7+3);
        size_t written=0,got=0;
        htls_result_t wr=htls_write(client,msg,sizeof(msg),&written);
        uint8_t recv[77]={0};
        htls_result_t rr=HTLS_WANT_READ;
        for(int i=0;i<10000 && rr==HTLS_WANT_READ;i++)
        {
            rr=htls_read(server,recv,sizeof(recv),&got);
        }
        if(wr!=HTLS_OK || rr!=HTLS_OK || written!=sizeof(msg) || got!=sizeof(msg) || memcmp(recv,msg,sizeof(msg))!=0)
        {
            printf("data fail suite %04x wr=%d rr=%d w=%zu g=%zu err=%d\n",suite,wr,rr,written,got,htls_get_error(server));
            connected=false;
        }
    }
    printf("suite %04x version %04x connected=%d\n",suite,client?htls_get_version(client):0,connected);
    htls_context_free(client);
    htls_context_free(server);
    return connected;
}
int main(void)
{
    const char *c256="308201253081d3a00302010202010a300a06082a8503070101030230123110300e060355040313074578616d706c653020170d3031303130313030303030305a180f32303530313233313030303030305a30123110300e060355040313074578616d706c65305e301706082a85030701010101300b06092a85030701020101010343000440742795d4bee884ddf2850fec03ea3faf1844e01d9da60b645093a55e26dfc39978f596cf4d4d0c6cf1d18943d94493d16b9ec0a16d512d2e127cc4691a6318e2a3133011300f0603551d130101ff040530030101ff300a06082a85030701010302034100140b4da9124b09cb0d5ce928ee874273a310129492ec0e29369e3b791248578c1d0e1da5be347c6f1b5256c7aeac200ad64ac77a6f5b3a0e097318e7ae6ee769";
    const char *d256="3A929ADE789BB9BE10ED359DD39A72C10B87C83F80BE18B85C041F4325B62EC1";
    const char *c512="308201aa30820116a00302010202010b300a06082a8503070101030330123110300e060355040313074578616d706c653020170d3031303130313030303030305a180f32303530313233313030303030305a30123110300e060355040313074578616d706c653081a0301706082a85030701010102300b06092a850307010201020003818400048180e1ef30d52c6133ddd99d1d5c41455cf7df4d8b4c925bbc69af1433d15658515add2146850c325c5b81c133be655aa8c4d440e7b98a8d59487b0c7696bcc55d11ecbe7736a9ec357ff2fd39931f4e114cb8cda359270ac7f0e7ff43d9419419ea61fd2ab77f5d9f63523d3b50a04f63e2a0cf51b7c13adc21560f0bd40cc9c737a3133011300f0603551d130101ff040530030101ff300a06082a8503070101030303818100415703d892f1a5f3f68c4353189a7ee207b80b5631ef9d49529a4d6b542c2cfa15aa2eacf11f470fde7d954856903c35fd8f955ef300d95c77534a724a0eee702f86fa60a081091a23dd795e1e3c689ee512a3c82ee0dcc2643c78eea8fcacd35492558486b20f1c9ec197c90699850260c93bcbcd9c5c3317e19344e173ae36";
    const char *d512="0BA6048AADAE241BA40936D47756D7C93091A0E8514669700EE7508E508B102072E8123B2200A0563322DAD2827E2714A2636B7BFD18AADFC62967821FA18DD4";
    bool ok=test_default_off();
    ok=run_one(HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC,HTLS_VERSION_TLS12,HTLS_VERSION_TLS12,c256,d256,HTLS_GOST_CURVE_GC256A)&&ok;
    ok=run_one(HTLS_CIPHER_GOSTR341112_256_WITH_MAGMA_CTR_OMAC,HTLS_VERSION_TLS12,HTLS_VERSION_TLS12,c256,d256,HTLS_GOST_CURVE_GC256A)&&ok;
    ok=run_one(HTLS_CIPHER_GOSTR341112_256_WITH_28147_CNT_IMIT,HTLS_VERSION_TLS12,HTLS_VERSION_TLS12,c256,d256,HTLS_GOST_CURVE_GC256A)&&ok;
    ok=run_one(HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC,HTLS_VERSION_TLS12,HTLS_VERSION_TLS12,c512,d512,HTLS_GOST_CURVE_GC512_TEST)&&ok;
    ok=run_one(HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_L,HTLS_VERSION_TLS13,HTLS_VERSION_TLS13,c256,d256,HTLS_GOST_CURVE_GC256A)&&ok;
    ok=run_one(HTLS_CIPHER_GOSTR341112_256_WITH_MAGMA_MGM_L,HTLS_VERSION_TLS13,HTLS_VERSION_TLS13,c256,d256,HTLS_GOST_CURVE_GC256A)&&ok;
    ok=run_one(HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_S,HTLS_VERSION_TLS13,HTLS_VERSION_TLS13,c256,d256,HTLS_GOST_CURVE_GC256A)&&ok;
    ok=run_one(HTLS_CIPHER_GOSTR341112_256_WITH_MAGMA_MGM_S,HTLS_VERSION_TLS13,HTLS_VERSION_TLS13,c256,d256,HTLS_GOST_CURVE_GC256A)&&ok;
    ok=run_one(HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC,HTLS_VERSION_TLS12,HTLS_VERSION_TLS12,c256,d256,HTLS_GOST_CURVE_GC256A,true)&&ok;
    ok=run_one(HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC,HTLS_VERSION_TLS12,HTLS_VERSION_TLS12,c512,d512,HTLS_GOST_CURVE_GC512_TEST,true)&&ok;
    ok=run_one(HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_L,HTLS_VERSION_TLS13,HTLS_VERSION_TLS13,c256,d256,HTLS_GOST_CURVE_GC256A,true)&&ok;
    return ok?0:1;
}
