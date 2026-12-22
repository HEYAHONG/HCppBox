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
static bool gost_test_connect_pair(htls_context_t *client,htls_context_t *server,uint16_t suite)
{
    bool cok=false,sok=false,ok=true;
    for(int i=0; i<200000 && ok && !(cok&&sok); i++)
    {
        htls_result_t r=htls_connect(client);
        if(r==HTLS_OK)
        {
            cok=true;
        }
        else if((r!=HTLS_WANT_READ) && (r!=HTLS_WANT_WRITE))
        {
            printf("client fail suite %04x err %d\n",suite,htls_get_error(client));
            ok=false;
        }
        r=htls_connect(server);
        if(r==HTLS_OK)
        {
            sok=true;
        }
        else if((r!=HTLS_WANT_READ) && (r!=HTLS_WANT_WRITE))
        {
            printf("server fail suite %04x err %d\n",suite,htls_get_error(server));
            ok=false;
        }
    }
    return ok&&cok&&sok;
}

static bool gost_test_pair_ping(htls_context_t *client,htls_context_t *server,uint16_t suite)
{
    uint8_t msg[77];
    for(size_t i=0; i<sizeof(msg); i++)
    {
        msg[i]=(uint8_t)(i*7+3);
    }
    size_t written=0,got=0;
    htls_result_t wr=htls_write(client,msg,sizeof(msg),&written);
    uint8_t recv[77]={0};
    htls_result_t rr=HTLS_WANT_READ;
    for(int i=0; i<10000 && rr==HTLS_WANT_READ; i++)
    {
        rr=htls_read(server,recv,sizeof(recv),&got);
    }
    bool ok=(wr==HTLS_OK)&&(rr==HTLS_OK)&&(written==sizeof(msg))&&(got==sizeof(msg))&&(memcmp(recv,msg,sizeof(msg))==0);
    if(!ok)
    {
        printf("data fail suite %04x wr=%d rr=%d w=%zu g=%zu err=%d\n",suite,wr,rr,written,got,htls_get_error(server));
    }
    return ok;
}

static htls_server_certificate_t gost_test_make_store_entry(const char *server_name,const std::vector<uint8_t> &cert,const std::vector<uint8_t> &priv,htls_gost_curve_t curve)
{
    htls_server_certificate_t entry;
    memset(&entry,0,sizeof(entry));
    entry.server_name=server_name;
    entry.certificate=cert.data();
    entry.certificate_length=cert.size();
    entry.gost_curve=curve;
    entry.gost_private_key=priv.data();
    entry.gost_private_key_length=priv.size();
    return entry;
}

static void gost_test_append_u16(std::vector<uint8_t> &output,uint16_t value)
{
    output.push_back((uint8_t)(value>>8));
    output.push_back((uint8_t)value);
}

static std::vector<uint8_t> gost_test_build_tls13_client_hello(uint16_t suite,const std::vector<uint16_t> &groups)
{
    std::vector<uint8_t> key_share_data;
    std::vector<uint8_t> shares;
    for(size_t i=0; i<groups.size(); i++)
    {
        const hgost_curve_t *curve=hgost_curve_get((hgost_curve_id_t)(groups[i]-HTLS_NAMED_CURVE_GC256A));
        if(curve==NULL)
        {
            return std::vector<uint8_t>();
        }
        uint8_t public_key[128];
        uint8_t private_key[64];
        if(!hgost_keygen(curve,public_key,private_key))
        {
            return std::vector<uint8_t>();
        }
        gost_test_append_u16(shares,groups[i]);
        gost_test_append_u16(shares,(uint16_t)(2*curve->bytes));
        shares.insert(shares.end(),public_key,public_key+2*curve->bytes);
    }
    gost_test_append_u16(key_share_data,(uint16_t)shares.size());
    key_share_data.insert(key_share_data.end(),shares.begin(),shares.end());

    std::vector<uint8_t> extensions;
    auto append_extension=[&](uint16_t type,const std::vector<uint8_t> &data)
    {
        gost_test_append_u16(extensions,type);
        gost_test_append_u16(extensions,(uint16_t)data.size());
        extensions.insert(extensions.end(),data.begin(),data.end());
    };
    static const uint8_t supported_versions[]={2,0x03,0x04};
    append_extension(HTLS_EXTENSION_SUPPORTED_VERSIONS,std::vector<uint8_t>(supported_versions,supported_versions+sizeof(supported_versions)));
    std::vector<uint8_t> supported_groups;
    gost_test_append_u16(supported_groups,(uint16_t)(groups.size()*2));
    for(size_t i=0; i<groups.size(); i++)
    {
        gost_test_append_u16(supported_groups,groups[i]);
    }
    append_extension(HTLS_EXTENSION_SUPPORTED_GROUPS,supported_groups);
    static const uint8_t signature_algorithms[]={0x00,0x02,0x07,0x09};
    append_extension(HTLS_EXTENSION_SIGNATURE_ALGORITHMS,std::vector<uint8_t>(signature_algorithms,signature_algorithms+sizeof(signature_algorithms)));
    append_extension(HTLS_EXTENSION_KEY_SHARE,key_share_data);

    std::vector<uint8_t> body;
    gost_test_append_u16(body,0x0303);
    for(size_t i=0; i<32; i++)
    {
        body.push_back((uint8_t)(0x40+i));
    }
    body.push_back(0);
    gost_test_append_u16(body,2);
    gost_test_append_u16(body,suite);
    body.push_back(1);
    body.push_back(0);
    gost_test_append_u16(body,(uint16_t)extensions.size());
    body.insert(body.end(),extensions.begin(),extensions.end());
    return body;
}

static bool test_gost_tls13_key_share_preference(const char *cert_hex,const char *priv_hex)
{
    std::vector<uint8_t> cert=parse_hex(cert_hex),priv=parse_hex(priv_hex);
    uint16_t suite=HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_L;
    std::vector<uint16_t> groups;
    groups.push_back(HTLS_NAMED_CURVE_GC256B);
    groups.push_back(HTLS_NAMED_CURVE_GC256A);
    std::vector<uint8_t> body=gost_test_build_tls13_client_hello(suite,groups);
    if(body.empty())
    {
        return false;
    }
    htls_tls_config_t config;
    htls_tls_config_init(&config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_FULL);
    config.net.read_callback=gost_test_dummy_read;
    config.net.write_callback=gost_test_dummy_write;
    config.cipher_suites=&suite;
    config.cipher_suite_count=1;
    config.min_version=HTLS_VERSION_TLS13;
    config.max_version=HTLS_VERSION_TLS13;
    htls_tls_config_set_certificate(&config,cert.data(),cert.size(),NULL,0);
    htls_tls_config_set_gost_private_key(&config,HTLS_GOST_CURVE_GC256A,priv.data(),priv.size());
    if(!htls_tls_config_check(&config))
    {
        printf("gost key_share preference config check failed\n");
        return false;
    }
    htls_context_t *server=htls_context_create(&config);
    if(server==NULL)
    {
        return false;
    }
    bool ok=htls_internal_test_parse_tls13_client_hello(server,body.data(),body.size())
            && (server->tls13_peer_group==HTLS_NAMED_CURVE_GC256A)
            && (server->tls13_peer_public_key_length==64);
    if(!ok)
    {
        printf("gost key_share preference failed group=%u length=%zu\n",
               (unsigned)server->tls13_peer_group,server->tls13_peer_public_key_length);
    }
    htls_context_free(server);
    return ok;
}

static bool test_gost_cert_store_sni_tls12(const char *c256_hex,const char *d256_hex,const char *c512_hex,const char *d512_hex)
{
    std::vector<uint8_t> c256=parse_hex(c256_hex),d256=parse_hex(d256_hex);
    std::vector<uint8_t> c512=parse_hex(c512_hex),d512=parse_hex(d512_hex);
    htls_certificate_store_t *store=htls_certificate_store_create(4);
    if(store==NULL)
    {
        return false;
    }
    htls_server_certificate_t default_entry=gost_test_make_store_entry(NULL,c256,d256,HTLS_GOST_CURVE_GC256A);
    htls_server_certificate_t named_entry=gost_test_make_store_entry("gost.example",c512,d512,HTLS_GOST_CURVE_GC512_TEST);
    bool ok=htls_certificate_store_add_server_certificate(store,&default_entry)
            && htls_certificate_store_add_server_certificate(store,&named_entry)
            && htls_certificate_store_build_chains(store)
            && (htls_certificate_store_count(store)==2);
    const htls_server_certificate_t *selected=htls_certificate_store_select(store,"gost.example");
    ok=ok && (selected!=NULL) && (selected->certificate==c512.data());
    selected=htls_certificate_store_select(store,"other.example");
    ok=ok && (selected!=NULL) && (selected->certificate==c256.data());
    selected=htls_certificate_store_select_ex(store,"gost.example",HTLS_CERTIFICATE_KEY_MASK_GOST);
    ok=ok && (selected!=NULL) && (selected->certificate==c512.data());
    selected=htls_certificate_store_select_ex(store,"gost.example",HTLS_CERTIFICATE_KEY_MASK_RSA);
    ok=ok && (selected==NULL);

    uint16_t suite=HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC;
    for(int which=0; (which<2) && ok; which++)
    {
        const char *server_name=which?"other.example":"gost.example";
        const std::vector<uint8_t> &anchor=which?c256:c512;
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
        cc.min_version=HTLS_VERSION_TLS12; cc.max_version=HTLS_VERSION_TLS12;
        sc.min_version=HTLS_VERSION_TLS12; sc.max_version=HTLS_VERSION_TLS12;
        htls_tls_config_set_verify(&cc,HTLS_VERIFY_PEER,anchor.data(),anchor.size(),server_name,false);
        htls_tls_config_set_certificate_store(&sc,store);
        if(!htls_tls_config_check(&sc) || !htls_tls_config_check(&cc))
        {
            printf("gost certstore tls12 config check failed mode %d\n",which);
            ok=false;
            break;
        }
        htls_context_t *client=htls_context_create(&cc);
        htls_context_t *server=htls_context_create(&sc);
        if((client==NULL) || (server==NULL))
        {
            printf("gost certstore tls12 create failed mode %d\n",which);
            ok=false;
        }
        else
        {
            ok=gost_test_connect_pair(client,server,suite) && gost_test_pair_ping(client,server,suite);
            printf("gost certstore tls12 SNI=%s ok=%d\n",server_name,ok?1:0);
        }
        if(client!=NULL) htls_context_free(client);
        if(server!=NULL) htls_context_free(server);
    }
    htls_certificate_store_free(store);
    return ok;
}

static bool test_gost_cert_store_sni_tls13(const char *c256_hex,const char *d256_hex,const char *c512_hex,const char *d512_hex)
{
    std::vector<uint8_t> c256=parse_hex(c256_hex),d256=parse_hex(d256_hex);
    std::vector<uint8_t> c512=parse_hex(c512_hex),d512=parse_hex(d512_hex);
    htls_certificate_store_t *store=htls_certificate_store_create(4);
    if(store==NULL)
    {
        return false;
    }
    htls_server_certificate_t default_entry=gost_test_make_store_entry(NULL,c512,d512,HTLS_GOST_CURVE_GC512_TEST);
    htls_server_certificate_t named_entry=gost_test_make_store_entry("tls13.example",c256,d256,HTLS_GOST_CURVE_GC256A);
    bool ok=htls_certificate_store_add_server_certificate(store,&default_entry)
            && htls_certificate_store_add_server_certificate(store,&named_entry)
            && htls_certificate_store_build_chains(store)
            && (htls_certificate_store_count(store)==2);
    uint16_t suite=HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_L;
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
    cc.min_version=HTLS_VERSION_TLS13; cc.max_version=HTLS_VERSION_TLS13;
    sc.min_version=HTLS_VERSION_TLS13; sc.max_version=HTLS_VERSION_TLS13;
    htls_tls_config_set_verify(&cc,HTLS_VERIFY_PEER,c256.data(),c256.size(),"tls13.example",false);
    htls_tls_config_set_certificate_store(&sc,store);
    ok=ok && htls_tls_config_check(&sc) && htls_tls_config_check(&cc);
    htls_context_t *client=htls_context_create(&cc);
    htls_context_t *server=htls_context_create(&sc);
    if((client==NULL) || (server==NULL))
    {
        ok=false;
    }
    else
    {
        ok=ok && gost_test_connect_pair(client,server,suite) && gost_test_pair_ping(client,server,suite);
    }
    printf("gost certstore tls13 SNI ok=%d\n",ok?1:0);
    if(client!=NULL) htls_context_free(client);
    if(server!=NULL) htls_context_free(server);
    htls_certificate_store_free(store);
    return ok;
}

static bool test_gost_binder_prefix_hash(void)
{
    static const uint8_t expected[32]=
    {
        0xCC,0x9C,0xA9,0xFC,0x18,0xDF,0x7A,0x2F,0x5F,0x63,0x27,0xD7,0x7B,0xEA,0xDC,0xF1,
        0xA7,0x3D,0x80,0x97,0x7F,0xEB,0xEA,0xB4,0xF0,0xD3,0x83,0x39,0x30,0x00,0x2B,0x8D
    };
    std::vector<uint8_t> truncated=parse_hex("0100007B03030101010101010101010101010101010101010101010101010101010101010101000002C10401000050000A0006000400230028002B0003020304002D000201010033000200000029002F000A00046550534B00000000");
    htls_tls_config_t config;
    htls_tls_config_init(&config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_FULL);
    config.net.read_callback=gost_test_dummy_read;
    config.net.write_callback=gost_test_dummy_write;
    config.verify_mode=HTLS_VERIFY_NONE;
    config.min_version=HTLS_VERSION_TLS12;
    config.max_version=HTLS_VERSION_TLS13;
    htls_context_t *context=htls_context_create(&config);
    if(context==NULL)
    {
        return false;
    }
    uint8_t hash[64];
    size_t hash_length=0;
    bool ok=htls_internal_test_tls13_client_hello_prefix_hash(context,HTLS_PRF_GOST,truncated.data()+4,0x7B,truncated.size()-4,hash,&hash_length)
            && (hash_length==32)
            && (memcmp(hash,expected,32)==0);
    if(!ok)
    {
        printf("gost binder prefix hash failed\n");
    }
    htls_context_free(context);
    return ok;
}

static bool test_gost_ech_transcript_snapshot(void)
{
    htls_tls_config_t config;
    htls_tls_config_init(&config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_FULL);
    config.net.read_callback=gost_test_dummy_read;
    config.net.write_callback=gost_test_dummy_write;
    config.min_version=HTLS_VERSION_TLS13;
    config.max_version=HTLS_VERSION_TLS13;
    config.verify_mode=HTLS_VERIFY_NONE;
    htls_context_t *context=htls_context_create(&config);
    if(context==NULL)
    {
        return false;
    }
    context->prf_hash=HTLS_PRF_GOST;
    bool ok=htls_internal_test_ech_transcript_snapshot_roundtrip(context);
    if(!ok)
    {
        printf("gost ech transcript snapshot failed\n");
    }
    htls_context_free(context);
    return ok;
}

static bool test_gost_tls13_resumption(const char *cert_hex,const char *priv_hex)
{
    static const uint8_t ticket_key[16]={0x10,0x21,0x32,0x43,0x54,0x65,0x76,0x87,0x98,0xa9,0xba,0xcb,0xdc,0xed,0xfe,0x0f};
    std::vector<uint8_t> cert=parse_hex(cert_hex),priv=parse_hex(priv_hex);
    htls_session_cache_t *cache=htls_session_cache_create(4);
    if(cache==NULL)
    {
        return false;
    }
    uint16_t suite=HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_L;
    bool ok=true;
    for(int round=0; (round<2) && ok; round++)
    {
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
        cc.min_version=HTLS_VERSION_TLS13; cc.max_version=HTLS_VERSION_TLS13;
        sc.min_version=HTLS_VERSION_TLS13; sc.max_version=HTLS_VERSION_TLS13;
        htls_tls_config_set_verify(&cc,HTLS_VERIFY_PEER,cert.data(),cert.size(),"localhost",false);
        htls_tls_config_set_session_cache(&cc,cache);
        htls_tls_config_set_session_ticket(&cc,true,NULL,0);
        htls_tls_config_set_certificate(&sc,cert.data(),cert.size(),NULL,0);
        htls_tls_config_set_gost_private_key(&sc,HTLS_GOST_CURVE_GC256A,priv.data(),priv.size());
        htls_tls_config_set_session_ticket(&sc,false,ticket_key,sizeof(ticket_key));
        if(!htls_tls_config_check(&cc) || !htls_tls_config_check(&sc))
        {
            ok=false;
            break;
        }
        htls_context_t *client=htls_context_create(&cc);
        htls_context_t *server=htls_context_create(&sc);
        if((client==NULL) || (server==NULL))
        {
            ok=false;
        }
        else
        {
            ok=gost_test_connect_pair(client,server,suite);
            if(ok && (round==0))
            {
                for(size_t i=0; (i<200000) && ok && (htls_session_cache_count(cache)==0); i++)
                {
                    uint8_t buffer[16];
                    size_t read_length=0;
                    htls_result_t r=htls_read(client,buffer,sizeof(buffer),&read_length);
                    htls_result_t sr=htls_connect(server);
                    if(((r!=HTLS_OK)&&(r!=HTLS_WANT_READ)&&(r!=HTLS_WANT_WRITE))
                            || ((sr!=HTLS_OK)&&(sr!=HTLS_WANT_READ)&&(sr!=HTLS_WANT_WRITE)))
                    {
                        ok=false;
                    }
                }
                ok=ok && (htls_session_cache_count(cache)>0);
                if(ok)
                {
                    ok=gost_test_pair_ping(client,server,suite);
                }
                ok=ok && !htls_is_session_reused(client) && !htls_is_session_reused(server);
            }
            else if(ok)
            {
                ok=htls_is_session_reused(client) && htls_is_session_reused(server);
                if(ok)
                {
                    ok=gost_test_pair_ping(client,server,suite);
                }
            }
        }
        if(client!=NULL) htls_context_free(client);
        if(server!=NULL) htls_context_free(server);
    }
    printf("gost tls13 resumption ok=%d\n",ok?1:0);
    htls_session_cache_free(cache);
    return ok;
}

static bool gost_test_hkdf_expand_label(const uint8_t *secret,size_t secret_length,const char *label,
                                        const uint8_t *context_data,size_t context_length,
                                        uint8_t *output,size_t output_length)
{
    static const char prefix[]="tls13 ";
    size_t prefix_length=sizeof(prefix)-1;
    size_t label_length=strlen(label);
    if((secret==NULL) || (secret_length==0) || (label==NULL) || (context_data==NULL)
            || (context_length>255) || (output==NULL) || (output_length==0)
            || ((prefix_length+label_length)>255) || (output_length>0xFFFF))
    {
        return false;
    }
    uint8_t info[64+512];
    size_t info_length=0;
    info[info_length++]=(uint8_t)(output_length>>8);
    info[info_length++]=(uint8_t)output_length;
    info[info_length++]=(uint8_t)(prefix_length+label_length);
    memcpy(info+info_length,prefix,prefix_length);
    info_length+=prefix_length;
    memcpy(info+info_length,label,label_length);
    info_length+=label_length;
    info[info_length++]=(uint8_t)context_length;
    if(context_length>0)
    {
        memcpy(info+info_length,context_data,context_length);
        info_length+=context_length;
    }
    uint8_t previous[32];
    size_t previous_length=0;
    size_t offset=0;
    uint8_t counter=1;
    while(offset<output_length)
    {
        uint8_t input[32+sizeof(info)+1];
        memcpy(input,previous,previous_length);
        memcpy(input+previous_length,info,info_length);
        input[previous_length+info_length]=counter;
        hhmac_gost3411_2012_256_context_t hmac;
        if((hhmac_gost3411_2012_256_starts(&hmac,secret,secret_length)!=0)
                || (hhmac_gost3411_2012_256_update(&hmac,input,previous_length+info_length+1)!=0)
                || (hhmac_gost3411_2012_256_finish(&hmac)!=0))
        {
            return false;
        }
        memcpy(previous,hmac.hash_result,32);
        previous_length=32;
        size_t copy_length=output_length-offset;
        if(copy_length>32)
        {
            copy_length=32;
        }
        memcpy(output+offset,previous,copy_length);
        offset+=copy_length;
        counter++;
    }
    return true;
}

static bool test_gost_exporter(void)
{
    static const uint8_t secret[32]=
    {
        0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xAA,0xBB,0xCC,0xDD,0xEE,0xFF,
        0x10,0x21,0x32,0x43,0x54,0x65,0x76,0x87,0x98,0xA9,0xBA,0xCB,0xDC,0xED,0xFE,0x0F
    };
    static const uint8_t context_value[17]=
    {
        0x47,0x4F,0x53,0x54,0x2D,0x45,0x58,0x50,0x4F,0x52,0x54,0x45,0x52,0x2D,0x56,0x31,0x7F
    };
    static const char label[]="gost exporter";
    htls_tls_config_t config;
    htls_tls_config_init(&config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_FULL);
    config.net.read_callback=gost_test_dummy_read;
    config.net.write_callback=gost_test_dummy_write;
    config.min_version=HTLS_VERSION_TLS13;
    config.max_version=HTLS_VERSION_TLS13;
    config.verify_mode=HTLS_VERIFY_NONE;
    htls_context_t *context=htls_context_create(&config);
    if(context==NULL)
    {
        return false;
    }
    context->flags.tls13=true;
    context->prf_hash=HTLS_PRF_GOST;
    context->tls13_hash_length=32;
    memcpy(context->tls13_exporter_master_secret,secret,sizeof(secret));
    uint8_t output[32];
    memset(output,0,sizeof(output));
    bool ok=htls_export_keying_material(context,label,context_value,sizeof(context_value),output,sizeof(output));
    uint8_t empty_hash[32];
    uint8_t context_hash[32];
    uint8_t derived[32];
    uint8_t expected[32];
    static const uint8_t empty[1]={0};
    memset(expected,0,sizeof(expected));
    ok=ok && (hstreebog256(empty,0,empty_hash)==0)
       && (hstreebog256(context_value,sizeof(context_value),context_hash)==0)
       && gost_test_hkdf_expand_label(secret,sizeof(secret),label,empty_hash,sizeof(empty_hash),derived,sizeof(derived))
       && gost_test_hkdf_expand_label(derived,sizeof(derived),"exporter",context_hash,sizeof(context_hash),expected,sizeof(expected))
       && (memcmp(output,expected,sizeof(expected))==0);
    if(!ok)
    {
        printf("gost exporter failed\n");
    }
    htls_context_free(context);
    return ok;
}

static bool gost_test_early_replay_cb(htls_context_t *context,const uint8_t *ticket_nonce,size_t ticket_nonce_length,void *usr)
{
    (void)context;
    (void)ticket_nonce;
    (void)ticket_nonce_length;
    (void)usr;
    return true;
}

static bool test_gost_tls13_early_data(uint16_t suite,const char *cert_hex,const char *priv_hex)
{
    static const uint8_t ticket_key[16]={0x10,0x21,0x32,0x43,0x54,0x65,0x76,0x87,0x98,0xA9,0xBA,0xCB,0xDC,0xED,0xFE,0x0F};
    static const uint8_t early_data[]={'g','o','s','t','-','0','r','t','t','-','d','a','t','a'};
    std::vector<uint8_t> cert=parse_hex(cert_hex),priv=parse_hex(priv_hex);
    htls_session_cache_t *cache=htls_session_cache_create(4);
    if(cache==NULL)
    {
        return false;
    }
    bool ok=true;
    for(int round=0; (round<2) && ok; round++)
    {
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
        cc.min_version=HTLS_VERSION_TLS13; cc.max_version=HTLS_VERSION_TLS13;
        sc.min_version=HTLS_VERSION_TLS13; sc.max_version=HTLS_VERSION_TLS13;
        htls_tls_config_set_verify(&cc,HTLS_VERIFY_PEER,cert.data(),cert.size(),"localhost",false);
        htls_tls_config_set_session_cache(&cc,cache);
        htls_tls_config_set_session_ticket(&cc,true,NULL,0);
        cc.flags.early_data=true;
        htls_tls_config_set_certificate(&sc,cert.data(),cert.size(),NULL,0);
        htls_tls_config_set_gost_private_key(&sc,HTLS_GOST_CURVE_GC256A,priv.data(),priv.size());
        sc.max_early_data_size=16384;
        htls_tls_config_set_early_data_replay_check(&sc,gost_test_early_replay_cb,NULL);
        htls_tls_config_set_session_ticket(&sc,false,ticket_key,sizeof(ticket_key));
        if(!htls_tls_config_check(&cc) || !htls_tls_config_check(&sc))
        {
            ok=false;
            break;
        }
        htls_context_t *client=htls_context_create(&cc);
        htls_context_t *server=htls_context_create(&sc);
        if((client==NULL) || (server==NULL))
        {
            ok=false;
        }
        else if(round==0)
        {
            ok=gost_test_connect_pair(client,server,suite);
            for(size_t i=0; (i<200000) && ok && (htls_session_cache_count(cache)==0); i++)
            {
                uint8_t buffer[16];
                size_t read_length=0;
                htls_result_t r=htls_read(client,buffer,sizeof(buffer),&read_length);
                htls_result_t sr=htls_connect(server);
                if(((r!=HTLS_OK)&&(r!=HTLS_WANT_READ)&&(r!=HTLS_WANT_WRITE))
                        || ((sr!=HTLS_OK)&&(sr!=HTLS_WANT_READ)&&(sr!=HTLS_WANT_WRITE)))
                {
                    ok=false;
                }
            }
            ok=ok && (htls_session_cache_count(cache)>0);
            ok=ok && gost_test_pair_ping(client,server,suite);
        }
        else
        {
            htls_result_t result=htls_connect(client);
            ok=ok && ((result==HTLS_WANT_READ) || (result==HTLS_OK));
            size_t written=0;
            htls_result_t early_result=htls_write_early_data(client,early_data,sizeof(early_data),&written);
            ok=ok && (early_result==HTLS_OK) && (written==sizeof(early_data));
            if(ok)
            {
                bool cok=false,sok=false;
                for(int i=0; (i<200000) && ok && !(cok&&sok); i++)
                {
                    htls_result_t cr=htls_connect(client);
                    if(cr==HTLS_OK)
                    {
                        cok=true;
                    }
                    else if((cr!=HTLS_WANT_READ) && (cr!=HTLS_WANT_WRITE))
                    {
                        ok=false;
                    }
                    htls_result_t sr=htls_connect(server);
                    if(sr==HTLS_OK)
                    {
                        sok=true;
                    }
                    else if((sr!=HTLS_WANT_READ) && (sr!=HTLS_WANT_WRITE))
                    {
                        ok=false;
                    }
                }
                ok=ok && cok && sok;
            }
            ok=ok && htls_is_session_reused(client) && htls_is_session_reused(server);
            if(ok)
            {
                uint8_t received[32];
                size_t received_length=0;
                for(int i=0; (i<200000) && ok && (received_length<sizeof(early_data)); i++)
                {
                    size_t read_length=0;
                    htls_result_t rr=htls_read(server,received+received_length,sizeof(received)-received_length,&read_length);
                    received_length+=read_length;
                    if((rr!=HTLS_OK) && (rr!=HTLS_WANT_READ) && (rr!=HTLS_WANT_WRITE))
                    {
                        ok=false;
                        break;
                    }
                }
                ok=ok && htls_is_early_data_accepted(client) && htls_is_early_data_accepted(server)
                   && (received_length==sizeof(early_data))
                   && (memcmp(received,early_data,sizeof(early_data))==0);
            }
            if(ok)
            {
                ok=gost_test_pair_ping(client,server,suite);
            }
        }
        if(client!=NULL)
        {
            htls_context_free(client);
        }
        if(server!=NULL)
        {
            htls_context_free(server);
        }
    }
    printf("gost tls13 early data suite %04x ok=%d\n",suite,ok?1:0);
    htls_session_cache_free(cache);
    return ok;
}

struct gost_cr_capture
{
    std::vector<uint8_t> handshake;
};

static void gost_cr_msg_callback(void *usr,bool write,uint8_t content_type,const uint8_t *data,size_t length)
{
    gost_cr_capture *capture=(gost_cr_capture *)usr;
    if((capture==NULL) || !write || (content_type!=HTLS_CONTENT_HANDSHAKE) || (data==NULL) || (length==0))
    {
        return;
    }
    capture->handshake.insert(capture->handshake.end(),data,data+length);
}

static bool gost_cr_find_message(const gost_cr_capture &capture,uint8_t type,const uint8_t **body,size_t *body_length)
{
    size_t offset=0;
    while((offset+4)<=capture.handshake.size())
    {
        uint8_t message_type=capture.handshake[offset];
        size_t message_length=((size_t)capture.handshake[offset+1]<<16)
                              |((size_t)capture.handshake[offset+2]<<8)
                              |(size_t)capture.handshake[offset+3];
        if((offset+4+message_length)>capture.handshake.size())
        {
            return false;
        }
        if(message_type==type)
        {
            *body=capture.handshake.data()+offset+4;
            *body_length=message_length;
            return true;
        }
        offset+=4+message_length;
    }
    return false;
}

static bool gost_cr_check_sigalgs(const uint8_t *data,size_t length,bool tls13,bool check_headers)
{
    size_t offset=0;
    if(check_headers)
    {
        if(length<2)
        {
            return false;
        }
        uint16_t list_length=(uint16_t)(((uint16_t)data[0]<<8)|data[1]);
        if((size_t)(2+list_length)!=length)
        {
            return false;
        }
        offset=2;
    }
    if((length-offset)%2!=0)
    {
        return false;
    }
    size_t count=(length-offset)/2;
    if(count!=(tls13?7u:2u))
    {
        return false;
    }
    for(size_t i=0; i<count; i++)
    {
        uint16_t scheme=(uint16_t)(((uint16_t)data[offset+2*i]<<8)|data[offset+2*i+1]);
        uint16_t expected=(uint16_t)((tls13?HTLS_SIGNATURE_SCHEME_GOST_2012_256A:HTLS_SIGNATURE_ALGORITHM_GOST_2012_256)+i);
        if(scheme!=expected)
        {
            return false;
        }
    }
    return true;
}

static bool test_gost_certificate_request(const char *cert_hex,const char *priv_hex)
{
    std::vector<uint8_t> cert=parse_hex(cert_hex),priv=parse_hex(priv_hex);
    static const uint16_t suites[2]=
    {
        HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_CTR_OMAC,
        HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_L
    };
    bool ok=true;
    for(size_t index=0; (index<2) && ok; index++)
    {
        uint16_t suite=suites[index];
        bool tls13=(index==1);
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
        cc.min_version=tls13?HTLS_VERSION_TLS13:HTLS_VERSION_TLS12;
        cc.max_version=tls13?HTLS_VERSION_TLS13:HTLS_VERSION_TLS12;
        sc.min_version=tls13?HTLS_VERSION_TLS13:HTLS_VERSION_TLS12;
        sc.max_version=tls13?HTLS_VERSION_TLS13:HTLS_VERSION_TLS12;
        htls_tls_config_set_verify(&cc,HTLS_VERIFY_PEER,cert.data(),cert.size(),"localhost",false);
        htls_tls_config_set_certificate(&sc,cert.data(),cert.size(),NULL,0);
        htls_tls_config_set_gost_private_key(&sc,HTLS_GOST_CURVE_GC256A,priv.data(),priv.size());
        htls_certificate_t anchor;
        memset(&anchor,0,sizeof(anchor));
        anchor.der=cert.data();
        anchor.length=cert.size();
        htls_tls_config_set_certificate(&cc,cert.data(),cert.size(),NULL,0);
        htls_tls_config_set_gost_private_key(&cc,HTLS_GOST_CURVE_GC256A,priv.data(),priv.size());
        htls_tls_config_set_client_auth(&sc,true,true,&anchor,1);
        gost_cr_capture capture;
        sc.msg_callback=gost_cr_msg_callback;
        sc.msg_usr=&capture;
        if(!htls_tls_config_check(&cc) || !htls_tls_config_check(&sc))
        {
            ok=false;
            break;
        }
        htls_context_t *client=htls_context_create(&cc);
        htls_context_t *server=htls_context_create(&sc);
        if((client==NULL) || (server==NULL))
        {
            ok=false;
        }
        else
        {
            ok=gost_test_connect_pair(client,server,suite) && gost_test_pair_ping(client,server,suite);
        }
        const uint8_t *body=NULL;
        size_t body_length=0;
        if(ok && !gost_cr_find_message(capture,HTLS_HANDSHAKE_CERTIFICATE_REQUEST,&body,&body_length))
        {
            ok=false;
        }
        if(ok && !tls13)
        {
            if(body_length<4)
            {
                ok=false;
            }
            else
            {
                size_t cert_types_length=body[0];
                if((cert_types_length!=2) || (body[1]!=67) || (body[2]!=68)
                        || ((3+cert_types_length+2)>body_length))
                {
                    ok=false;
                }
                else
                {
                    size_t offset=1+cert_types_length;
                    uint16_t sig_length=(uint16_t)(((uint16_t)body[offset]<<8)|body[offset+1]);
                    ok=(sig_length==4) && ((offset+2+sig_length)<=body_length)
                       && gost_cr_check_sigalgs(body+offset,sig_length+2,false,true);
                }
            }
        }
        else if(ok)
        {
            if((body_length<3) || (body[0]!=0))
            {
                ok=false;
            }
            else
            {
                uint16_t extensions_length=(uint16_t)(((uint16_t)body[1]<<8)|body[2]);
                if((size_t)(3+extensions_length)!=body_length)
                {
                    ok=false;
                }
                bool sig_algs_seen=false;
                bool sig_algs_cert_seen=false;
                size_t offset=3;
                size_t end=3+extensions_length;
                while(ok && (offset+4<=end))
                {
                    uint16_t ext_type=(uint16_t)(((uint16_t)body[offset]<<8)|body[offset+1]);
                    uint16_t ext_length=(uint16_t)(((uint16_t)body[offset+2]<<8)|body[offset+3]);
                    if((offset+4+ext_length)>end)
                    {
                        ok=false;
                        break;
                    }
                    const uint8_t *ext_data=body+offset+4;
                    if(ext_type==HTLS_EXTENSION_SIGNATURE_ALGORITHMS)
                    {
                        sig_algs_seen=gost_cr_check_sigalgs(ext_data,ext_length,true,true);
                        ok=ok && sig_algs_seen;
                    }
                    else if(ext_type==HTLS_EXTENSION_SIGNATURE_ALGORITHMS_CERT)
                    {
                        sig_algs_cert_seen=gost_cr_check_sigalgs(ext_data,ext_length,true,true);
                        ok=ok && sig_algs_cert_seen;
                    }
                    offset+=4+ext_length;
                }
                ok=ok && (offset==end) && sig_algs_seen && sig_algs_cert_seen;
            }
        }
        if(!ok)
        {
            printf("gost certificate request failed suite %04x\n",suite);
        }
        if(client!=NULL)
        {
            htls_context_free(client);
        }
        if(server!=NULL)
        {
            htls_context_free(server);
        }
    }
    return ok;
}

int main(void)
{
    const char *c256="308201253081d3a00302010202010a300a06082a8503070101030230123110300e060355040313074578616d706c653020170d3031303130313030303030305a180f32303530313233313030303030305a30123110300e060355040313074578616d706c65305e301706082a85030701010101300b06092a85030701020101010343000440742795d4bee884ddf2850fec03ea3faf1844e01d9da60b645093a55e26dfc39978f596cf4d4d0c6cf1d18943d94493d16b9ec0a16d512d2e127cc4691a6318e2a3133011300f0603551d130101ff040530030101ff300a06082a85030701010302034100140b4da9124b09cb0d5ce928ee874273a310129492ec0e29369e3b791248578c1d0e1da5be347c6f1b5256c7aeac200ad64ac77a6f5b3a0e097318e7ae6ee769";
    const char *d256="3A929ADE789BB9BE10ED359DD39A72C10B87C83F80BE18B85C041F4325B62EC1";
    const char *c512="308201aa30820116a00302010202010b300a06082a8503070101030330123110300e060355040313074578616d706c653020170d3031303130313030303030305a180f32303530313233313030303030305a30123110300e060355040313074578616d706c653081a0301706082a85030701010102300b06092a850307010201020003818400048180e1ef30d52c6133ddd99d1d5c41455cf7df4d8b4c925bbc69af1433d15658515add2146850c325c5b81c133be655aa8c4d440e7b98a8d59487b0c7696bcc55d11ecbe7736a9ec357ff2fd39931f4e114cb8cda359270ac7f0e7ff43d9419419ea61fd2ab77f5d9f63523d3b50a04f63e2a0cf51b7c13adc21560f0bd40cc9c737a3133011300f0603551d130101ff040530030101ff300a06082a8503070101030303818100415703d892f1a5f3f68c4353189a7ee207b80b5631ef9d49529a4d6b542c2cfa15aa2eacf11f470fde7d954856903c35fd8f955ef300d95c77534a724a0eee702f86fa60a081091a23dd795e1e3c689ee512a3c82ee0dcc2643c78eea8fcacd35492558486b20f1c9ec197c90699850260c93bcbcd9c5c3317e19344e173ae36";
    const char *d512="0BA6048AADAE241BA40936D47756D7C93091A0E8514669700EE7508E508B102072E8123B2200A0563322DAD2827E2714A2636B7BFD18AADFC62967821FA18DD4";
    bool ok=test_default_off();
    ok=test_gost_binder_prefix_hash()&&ok;
    ok=test_gost_ech_transcript_snapshot()&&ok;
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
    ok=test_gost_tls13_key_share_preference(c256,d256)&&ok;
    ok=test_gost_cert_store_sni_tls12(c256,d256,c512,d512)&&ok;
    ok=test_gost_cert_store_sni_tls13(c256,d256,c512,d512)&&ok;
    ok=test_gost_tls13_resumption(c256,d256)&&ok;
    ok=test_gost_exporter()&&ok;
    ok=test_gost_tls13_early_data(HTLS_CIPHER_GOSTR341112_256_WITH_KUZNYECHIK_MGM_L,c256,d256)&&ok;
    ok=test_gost_tls13_early_data(HTLS_CIPHER_GOSTR341112_256_WITH_MAGMA_MGM_S,c256,d256)&&ok;
    ok=test_gost_certificate_request(c256,d256)&&ok;
    return ok?0:1;
}
