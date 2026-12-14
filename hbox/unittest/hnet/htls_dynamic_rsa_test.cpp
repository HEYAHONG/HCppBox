/*
 * hbox 单元测试
 * htls 动态RSA路径测试(固定向量,无网络/无外部openssl可执行文件依赖)。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <vector>
#include <string>
#include <chrono>
#include <thread>
#include <algorithm>

#include "hbox.h"
#include "../../hnet/tls/htls_dtls.h"
#include "../../hnet/tls/htls_internal.h"
#include "htls_dynamic_rsa_vectors.h"

static int htls_dyn_hex_nibble(char c)
{
    if((c>='0')&&(c<='9')) return c-'0';
    if((c>='a')&&(c<='f')) return c-'a'+10;
    if((c>='A')&&(c<='F')) return c-'A'+10;
    return -1;
}

static bool htls_dyn_hex(const char *hex,std::vector<uint8_t> &out)
{
    if(hex==NULL) return false;
    size_t length=strlen(hex);
    if((length%2)!=0) return false;
    out.resize(length/2);
    for(size_t i=0; i<out.size(); i++)
    {
        int hi=htls_dyn_hex_nibble(hex[i*2]);
        int lo=htls_dyn_hex_nibble(hex[i*2+1]);
        if((hi<0)||(lo<0)) return false;
        out[i]=(uint8_t)((hi<<4)|lo);
    }
    return true;
}

static std::vector<uint8_t> htls_dyn_prefix_zero(const std::vector<uint8_t> &source,size_t count=1)
{
    std::vector<uint8_t> result(count,0);
    result.insert(result.end(),source.begin(),source.end());
    return result;
}

struct htls_dyn_rsa_key
{
    std::vector<uint8_t> n;
    std::vector<uint8_t> e;
    std::vector<uint8_t> d;
    std::vector<uint8_t> p;
    std::vector<uint8_t> q;
    std::vector<uint8_t> dp;
    std::vector<uint8_t> dq;
    std::vector<uint8_t> qinv;

    bool load(size_t bits)
    {
        const char *n_hex=NULL,*d_hex=NULL,*p_hex=NULL,*q_hex=NULL,*dp_hex=NULL,*dq_hex=NULL,*qinv_hex=NULL;
        switch(bits)
        {
        case 1024:
            n_hex=hx509_dyn_key1024_n; d_hex=hx509_dyn_key1024_d;
            p_hex=hx509_dyn_key1024_p; q_hex=hx509_dyn_key1024_q;
            dp_hex=hx509_dyn_key1024_dp; dq_hex=hx509_dyn_key1024_dq; qinv_hex=hx509_dyn_key1024_qinv;
            break;
        case 2048:
            n_hex=hx509_dyn_key2048_n; d_hex=hx509_dyn_key2048_d;
            p_hex=hx509_dyn_key2048_p; q_hex=hx509_dyn_key2048_q;
            dp_hex=hx509_dyn_key2048_dp; dq_hex=hx509_dyn_key2048_dq; qinv_hex=hx509_dyn_key2048_qinv;
            break;
        case 4096:
            n_hex=hx509_dyn_key4096_n; d_hex=hx509_dyn_key4096_d;
            p_hex=hx509_dyn_key4096_p; q_hex=hx509_dyn_key4096_q;
            dp_hex=hx509_dyn_key4096_dp; dq_hex=hx509_dyn_key4096_dq; qinv_hex=hx509_dyn_key4096_qinv;
            break;
        default:
            return false;
        }
        return htls_dyn_hex(n_hex,n)
               && htls_dyn_hex("010001",e)
               && htls_dyn_hex(d_hex,d)
               && htls_dyn_hex(p_hex,p)
               && htls_dyn_hex(q_hex,q)
               && htls_dyn_hex(dp_hex,dp)
               && htls_dyn_hex(dq_hex,dq)
               && htls_dyn_hex(qinv_hex,qinv);
    }
};

struct htls_dyn_cert_material
{
    std::vector<uint8_t> der;
    std::vector<uint8_t> n;
    std::vector<uint8_t> e;
    std::vector<uint8_t> tbs;
    std::vector<uint8_t> signature;

    bool load(const char *cert_hex)
    {
        if(!htls_dyn_hex(cert_hex,der)) return false;
        hasn1_file_pem_object_t object;
        memset(&object,0,sizeof(object));
        if(!hasn1_file_pem_parse_object(der.data(),der.size(),"CERTIFICATE",&object,NULL,NULL)
                || (object.type!=HASN1_FILE_PEM_OBJECT_TYPE_CERTIFICATE))
        {
            return false;
        }
        hasn1_file_pem_slice_t spki=object.data.certificate.subject_public_key_info;
        hasn1_file_pem_object_t key_object;
        memset(&key_object,0,sizeof(key_object));
        if(!hasn1_file_pem_parse_object(spki.data,spki.length,"PUBLIC KEY",&key_object,NULL,NULL)
                || (key_object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PUBLIC_KEY))
        {
            return false;
        }
        const struct
        {
            const hasn1_file_pem_slice_t *slice;
            std::vector<uint8_t> *out;
        } fields[2]=
        {
            {&key_object.data.rsa_public_key.modulus,&n},
            {&key_object.data.rsa_public_key.public_exponent,&e},
        };
        for(size_t i=0; i<2; i++)
        {
            hasn1_file_pem_slice_t value=*fields[i].slice;
            if((value.data==NULL) || (value.length==0)) return false;
            if(value.data[0]==0x02)
            {
                hasn1_ber_type_t type;
                hasn1_ber_length_t ber_length;
                size_t type_length=hasn1_ber_type_get(&type,value.data,value.length);
                size_t length_length=hasn1_ber_length_get(&ber_length,value.data,value.length);
                size_t header_length=type_length+length_length;
                if((type_length>0) && (length_length>0) && (header_length<=value.length)
                        && (ber_length.length==(uint64_t)(value.length-header_length)))
                {
                    value.data+=header_length;
                    value.length=(size_t)ber_length.length;
                }
            }
            size_t offset=0;
            while((offset<value.length) && (value.data[offset]==0)) offset++;
            if(offset>=value.length) return false;
            fields[i].out->assign(value.data+offset,value.data+value.length);
        }
        hasn1_file_pem_slice_t tbs=object.data.certificate.tbs_certificate;
        if((tbs.data==NULL) || (tbs.length==0)) return false;
        this->tbs.assign(tbs.data,tbs.data+tbs.length);
        hasn1_file_pem_slice_t bit_string;
        if(!hasn1_file_pem_slice_value(&object.data.certificate.signature,&bit_string)
                || (bit_string.length<2) || (bit_string.data[0]!=0))
        {
            return false;
        }
        signature.assign(bit_string.data+1,bit_string.data+bit_string.length);
        return true;
    }
};

static bool htls_dyn_sign_cert_verify(const char *name,const char *cert_hex,bool pss,size_t expected_key_bytes)
{
    htls_dyn_cert_material cert;
    bool ok=cert.load(cert_hex)
           && (cert.n.size()==expected_key_bytes)
           && (cert.signature.size()==expected_key_bytes);
    if(ok)
    {
        uint8_t hash[32];
        ok=(hsha2_sha256(cert.tbs.data(),cert.tbs.size(),hash)==0);
        if(ok)
        {
            if(pss)
            {
                ok=htls_internal_test_rsa_pss_verify_message(cert.n.data(),cert.n.size(),cert.e.data(),cert.e.size(),
                                                              HPSS_HASH_SHA256,HPSS_HASH_SHA256,
                                                              cert.tbs.data(),cert.tbs.size(),
                                                              cert.signature.data(),cert.signature.size(),
                                                              32,true);
                /* 错误盐长与MGF1摘要必须拒绝。 */
                ok=ok && !htls_internal_test_rsa_pss_verify_message(cert.n.data(),cert.n.size(),cert.e.data(),cert.e.size(),
                                                                    HPSS_HASH_SHA256,HPSS_HASH_SHA256,
                                                                    cert.tbs.data(),cert.tbs.size(),
                                                                    cert.signature.data(),cert.signature.size(),
                                                                    20,true);
                ok=ok && !htls_internal_test_rsa_pss_verify_message(cert.n.data(),cert.n.size(),cert.e.data(),cert.e.size(),
                                                                    HPSS_HASH_SHA256,HPSS_HASH_SHA384,
                                                                    cert.tbs.data(),cert.tbs.size(),
                                                                    cert.signature.data(),cert.signature.size(),
                                                                    32,true);
            }
            else
            {
                ok=htls_internal_test_rsa_verify_hash(4,cert.n.data(),cert.n.size(),cert.e.data(),cert.e.size(),
                                                      hash,sizeof(hash),cert.signature.data(),cert.signature.size());
                ok=ok && !htls_internal_test_rsa_verify_hash(4,cert.n.data(),cert.n.size(),cert.e.data(),cert.e.size(),
                                                             hash,sizeof(hash),cert.signature.data(),cert.signature.size()-1);
            }
            std::vector<uint8_t> tampered=cert.signature;
            tampered[tampered.size()-1]^=0x01;
            if(pss)
            {
                ok=ok && !htls_internal_test_rsa_pss_verify_message(cert.n.data(),cert.n.size(),cert.e.data(),cert.e.size(),
                                                                    HPSS_HASH_SHA256,HPSS_HASH_SHA256,
                                                                    cert.tbs.data(),cert.tbs.size(),
                                                                    tampered.data(),tampered.size(),32,true);
                std::vector<uint8_t> extended=cert.signature;
                extended.push_back(0);
                ok=ok && !htls_internal_test_rsa_pss_verify_message(cert.n.data(),cert.n.size(),cert.e.data(),cert.e.size(),
                                                                    HPSS_HASH_SHA256,HPSS_HASH_SHA256,
                                                                    cert.tbs.data(),cert.tbs.size(),
                                                                    extended.data(),extended.size(),32,true);
            }
            else
            {
                ok=ok && !htls_internal_test_rsa_verify_hash(4,cert.n.data(),cert.n.size(),cert.e.data(),cert.e.size(),
                                                             hash,sizeof(hash),tampered.data(),tampered.size());
                std::vector<uint8_t> extended=cert.signature;
                extended.push_back(0);
                ok=ok && !htls_internal_test_rsa_verify_hash(4,cert.n.data(),cert.n.size(),cert.e.data(),cert.e.size(),
                                                             hash,sizeof(hash),extended.data(),extended.size());
            }
            /* 证书链验证使用与htls相同hx509动态RSA路径。 */
            ok=ok && hx509_certificate_verify_self(cert.der.data(),cert.der.size());
        }
    }
    printf("htls dynamic rsa: cert verify %s %s\r\n",name,ok?"ok":"failed");
    return ok;
}

static bool htls_dyn_rsa_public_encrypt_cert(const char *name,const char *cert_hex,size_t expected_key_bytes,
                                             const uint8_t premaster[48],std::vector<uint8_t> &cipher_out)
{
    htls_dyn_cert_material cert;
    bool ok=cert.load(cert_hex) && (cert.n.size()==expected_key_bytes);
    if(ok)
    {
        cipher_out.assign(expected_key_bytes+8,0xA5);
        size_t cipher_length=0;
        ok=htls_internal_test_rsa_encrypt_premaster(cert.n.data(),cert.n.size(),cert.e.data(),cert.e.size(),
                                                    premaster,cipher_out.data(),&cipher_length)
           && (cipher_length==expected_key_bytes);
        for(size_t i=expected_key_bytes; ok && i<cipher_out.size(); i++)
        {
            ok=(cipher_out[i]==0xA5);
        }
    }
    printf("htls dynamic rsa: public premaster encrypt %s %s\r\n",name,ok?"ok":"failed");
    return ok;
}

static bool htls_dyn_rsa_sign_tests()
{
    const uint8_t message[]={'h','t','l','s','-','d','y','n','-','r','s','a','-','s','i','g','n'};
    uint8_t hash[32];
    if(hsha2_sha256(message,sizeof(message),hash)!=0)
    {
        return false;
    }
    bool ok=true;
    htls_dyn_rsa_key key1024,key2048,key4096;
    ok=ok && key1024.load(1024) && key2048.load(2048) && key4096.load(4096);
    if(!ok)
    {
        printf("htls dynamic rsa: load keys failed\r\n");
        return false;
    }

    /* 1024 CRT/非CRT路径与字段/签名长度负样本。 */
    for(int mode=0; mode<2; mode++)
    {
        bool use_crt=(mode==0);
        std::vector<uint8_t> signature(128+8,0xA5);
        size_t signature_length=128;
        auto start=std::chrono::steady_clock::now();
        bool sign_ok=htls_internal_test_rsa_sign_hash_ex(4,key1024.n.data(),key1024.n.size(),
                                                        key1024.d.data(),key1024.d.size(),
                                                        use_crt?key1024.p.data():NULL,use_crt?key1024.p.size():0,
                                                        use_crt?key1024.q.data():NULL,use_crt?key1024.q.size():0,
                                                        use_crt?key1024.dp.data():NULL,use_crt?key1024.dp.size():0,
                                                        use_crt?key1024.dq.data():NULL,use_crt?key1024.dq.size():0,
                                                        use_crt?key1024.qinv.data():NULL,use_crt?key1024.qinv.size():0,
                                                        hash,sizeof(hash),signature.data(),&signature_length);
        auto end=std::chrono::steady_clock::now();
        double elapsed_ms=std::chrono::duration<double,std::milli>(end-start).count();
        ok=ok && sign_ok && (signature_length==128);
        ok=ok && htls_internal_test_rsa_verify_hash(4,key1024.n.data(),key1024.n.size(),
                                                    key1024.e.data(),key1024.e.size(),
                                                    hash,sizeof(hash),signature.data(),signature_length);
        ok=ok && !htls_internal_test_rsa_verify_hash(4,key1024.n.data(),key1024.n.size(),
                                                     key1024.e.data(),key1024.e.size(),
                                                     hash,sizeof(hash),signature.data(),signature_length-1);
        ok=ok && !htls_internal_test_rsa_verify_hash(4,key1024.n.data(),key1024.n.size(),
                                                     key1024.e.data(),key1024.e.size(),
                                                     hash,sizeof(hash),signature.data(),signature_length+1);
        for(size_t i=signature_length; ok && i<signature.size(); i++)
        {
            ok=(signature[i]==0xA5);
        }
        /* 容量不足。 */
        std::vector<uint8_t> small(128+8,0xA5);
        size_t small_length=127;
        ok=ok && !htls_internal_test_rsa_sign_hash_ex(4,key1024.n.data(),key1024.n.size(),
                                                      key1024.d.data(),key1024.d.size(),
                                                      use_crt?key1024.p.data():NULL,use_crt?key1024.p.size():0,
                                                      use_crt?key1024.q.data():NULL,use_crt?key1024.q.size():0,
                                                      use_crt?key1024.dp.data():NULL,use_crt?key1024.dp.size():0,
                                                      use_crt?key1024.dq.data():NULL,use_crt?key1024.dq.size():0,
                                                      use_crt?key1024.qinv.data():NULL,use_crt?key1024.qinv.size():0,
                                                      hash,sizeof(hash),small.data(),&small_length);
        ok=ok && (small_length==0);
        for(size_t i=0; ok && i<small.size(); i++)
        {
            ok=(small[i]==0xA5);
        }
        printf("htls dynamic rsa: sign1024-%s %s (%.1f ms)\r\n",use_crt?"crt":"plain",ok?"ok":"failed",elapsed_ms);
    }
    {
        /* 私钥字段超长必须拒绝且失败后签名长度置0。 */
        std::vector<uint8_t> signature(128,0);
        size_t signature_length=signature.size();
        std::vector<uint8_t> oversized_d=key1024.d;
        oversized_d.insert(oversized_d.begin(),0x01);
        ok=ok && !htls_internal_test_rsa_sign_hash_ex(4,key1024.n.data(),key1024.n.size(),
                                                      oversized_d.data(),oversized_d.size(),
                                                      key1024.p.data(),key1024.p.size(),key1024.q.data(),key1024.q.size(),
                                                      key1024.dp.data(),key1024.dp.size(),key1024.dq.data(),key1024.dq.size(),
                                                      key1024.qinv.data(),key1024.qinv.size(),
                                                      hash,sizeof(hash),signature.data(),&signature_length)
                && (signature_length==0);
        signature_length=signature.size();
        std::vector<uint8_t> oversized_p=key1024.p;
        oversized_p.push_back(0x01);
        ok=ok && !htls_internal_test_rsa_sign_hash_ex(4,key1024.n.data(),key1024.n.size(),
                                                      key1024.d.data(),key1024.d.size(),
                                                      oversized_p.data(),oversized_p.size(),key1024.q.data(),key1024.q.size(),
                                                      key1024.dp.data(),key1024.dp.size(),key1024.dq.data(),key1024.dq.size(),
                                                      key1024.qinv.data(),key1024.qinv.size(),
                                                      hash,sizeof(hash),signature.data(),&signature_length)
                && (signature_length==0);
        /* n/d/p/e字段带前导0必须与规范化字段等价。 */
        std::vector<uint8_t> lz_n=htls_dyn_prefix_zero(key1024.n);
        std::vector<uint8_t> lz_d=htls_dyn_prefix_zero(key1024.d);
        std::vector<uint8_t> lz_p=htls_dyn_prefix_zero(key1024.p);
        std::vector<uint8_t> lz_e=htls_dyn_prefix_zero(key1024.e);
        signature.assign(128,0);
        signature_length=signature.size();
        bool lz_ok=htls_internal_test_rsa_sign_hash_ex(4,lz_n.data(),lz_n.size(),
                                                      lz_d.data(),lz_d.size(),
                                                      lz_p.data(),lz_p.size(),key1024.q.data(),key1024.q.size(),
                                                      key1024.dp.data(),key1024.dp.size(),key1024.dq.data(),key1024.dq.size(),
                                                      key1024.qinv.data(),key1024.qinv.size(),
                                                      hash,sizeof(hash),signature.data(),&signature_length)
                  && (signature_length==128)
                  && htls_internal_test_rsa_verify_hash(4,lz_n.data(),lz_n.size(),
                                                        lz_e.data(),lz_e.size(),
                                                        hash,sizeof(hash),signature.data(),signature_length);
        ok=ok && lz_ok;
        printf("htls dynamic rsa: sign field negative %s\r\n",ok?"ok":"failed");
    }
    {
        /* 2048 CRT签名往返(动态位宽与耗时测量)。 */
        std::vector<uint8_t> signature(256,0);
        size_t signature_length=signature.size();
        auto start=std::chrono::steady_clock::now();
        bool sign_ok=htls_internal_test_rsa_sign_hash_ex(4,key2048.n.data(),key2048.n.size(),
                                                         key2048.d.data(),key2048.d.size(),
                                                         key2048.p.data(),key2048.p.size(),key2048.q.data(),key2048.q.size(),
                                                         key2048.dp.data(),key2048.dp.size(),key2048.dq.data(),key2048.dq.size(),
                                                         key2048.qinv.data(),key2048.qinv.size(),
                                                         hash,sizeof(hash),signature.data(),&signature_length);
        auto end=std::chrono::steady_clock::now();
        double elapsed_ms=std::chrono::duration<double,std::milli>(end-start).count();
        ok=ok && sign_ok && (signature_length==256)
           && htls_internal_test_rsa_verify_hash(4,key2048.n.data(),key2048.n.size(),key2048.e.data(),key2048.e.size(),
                                                 hash,sizeof(hash),signature.data(),signature.size());
        printf("htls dynamic rsa: sign2048-crt %s (%.1f ms)\r\n",ok?"ok":"failed",elapsed_ms);
    }
    {
        /* PSS动态签名/验签以及盐长/MGF1语义。 */
        hpss_dynamic_key_t private_key;
        memset(&private_key,0,sizeof(private_key));
        private_key.n=key1024.n.data(); private_key.n_length=key1024.n.size();
        private_key.e=key1024.e.data(); private_key.e_length=key1024.e.size();
        private_key.d=key1024.d.data(); private_key.d_length=key1024.d.size();
        private_key.p=key1024.p.data(); private_key.p_length=key1024.p.size();
        private_key.q=key1024.q.data(); private_key.q_length=key1024.q.size();
        private_key.dp=key1024.dp.data(); private_key.dp_length=key1024.dp.size();
        private_key.dq=key1024.dq.data(); private_key.dq_length=key1024.dq.size();
        private_key.qinv=key1024.qinv.data(); private_key.qinv_length=key1024.qinv.size();
        hpss_dynamic_context_t *ctx=hpss_dynamic_context_create(128);
        ok=ok && (ctx!=NULL);
        if(ctx!=NULL)
        {
            std::vector<uint8_t> signature(128+8,0xA5);
            size_t signature_length=128;
            uint8_t salt[32];
            for(size_t i=0; i<sizeof(salt); i++) salt[i]=(uint8_t)(i+1);
            bool sign_ok=hpss_dynamic_sign_with_salt_ex(ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,
                                                        message,sizeof(message),&private_key,salt,sizeof(salt),
                                                        signature.data(),&signature_length)
                         && (signature_length==128);
            bool c1=sign_ok;
            bool c2=htls_internal_test_rsa_pss_verify_message(key1024.n.data(),key1024.n.size(),
                                                               key1024.e.data(),key1024.e.size(),
                                                               HPSS_HASH_SHA256,HPSS_HASH_SHA256,
                                                               message,sizeof(message),signature.data(),signature_length,
                                                               sizeof(salt),true);
            bool c3=!htls_internal_test_rsa_pss_verify_message(key1024.n.data(),key1024.n.size(),
                                                                key1024.e.data(),key1024.e.size(),
                                                                HPSS_HASH_SHA256,HPSS_HASH_SHA256,
                                                                message,sizeof(message),signature.data(),signature_length,
                                                                sizeof(salt)-1,true);
            bool c4=!htls_internal_test_rsa_pss_verify_message(key1024.n.data(),key1024.n.size(),
                                                                key1024.e.data(),key1024.e.size(),
                                                                HPSS_HASH_SHA256,HPSS_HASH_SHA1,
                                                                message,sizeof(message),signature.data(),signature_length,
                                                                sizeof(salt),true);
            bool c5=!htls_internal_test_rsa_pss_verify_message(key1024.n.data(),key1024.n.size(),
                                                                key1024.e.data(),key1024.e.size(),
                                                                HPSS_HASH_SHA256,HPSS_HASH_SHA256,
                                                                message,sizeof(message),signature.data(),signature_length-1,
                                                                sizeof(salt),false);
            /* TLS1.3/TLS1.2盐长语义。 */
            signature_length=128;
            uint8_t salt20[20];
            for(size_t i=0; i<sizeof(salt20); i++) salt20[i]=(uint8_t)(0x30+i);
            sign_ok=hpss_dynamic_sign_with_salt_ex(ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,
                                                   message,sizeof(message),&private_key,salt20,sizeof(salt20),
                                                   signature.data(),&signature_length);
            bool c6=sign_ok && htls_internal_test_rsa_pss_verify_message(key1024.n.data(),key1024.n.size(),
                                                            key1024.e.data(),key1024.e.size(),
                                                            HPSS_HASH_SHA256,HPSS_HASH_SHA256,
                                                            message,sizeof(message),signature.data(),signature_length,
                                                            20,false);
            bool c7=sign_ok && htls_internal_test_rsa_pss_verify_message(key1024.n.data(),key1024.n.size(),
                                                             key1024.e.data(),key1024.e.size(),
                                                             HPSS_HASH_SHA256,HPSS_HASH_SHA256,
                                                             message,sizeof(message),signature.data(),signature_length,
                                                             20,true)
                    && !htls_internal_test_rsa_pss_verify_message(key1024.n.data(),key1024.n.size(),
                                                             key1024.e.data(),key1024.e.size(),
                                                             HPSS_HASH_SHA256,HPSS_HASH_SHA256,
                                                             message,sizeof(message),signature.data(),signature_length,
                                                             32,true);
            ok=ok && c1 && c2 && c3 && c4 && c5 && c6 && c7;
            hpss_dynamic_context_destroy(ctx);
        }
        printf("htls dynamic rsa: pss sign/verify semantics %s\r\n",ok?"ok":"failed");
    }
    return ok;
}

static bool htls_dyn_rsa_premaster_tests()
{
    bool ok=true;
    const uint8_t premaster[48]={
        0x03,0x03,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,
        0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,0x0a,0x0b,0x0c,0x0d,0x0e,0x0f,0x10,
        0x20,0x21,0x22,0x23,0x24,0x25,0x26,0x27,0x28,0x29,0x2a,0x2b,0x2c,0x2d,0x2e,0x2f
    };
    htls_dyn_rsa_key key1024,key2048,key4096;
    ok=ok && key1024.load(1024) && key2048.load(2048) && key4096.load(4096);
    if(!ok) return false;
    const size_t bit_list[3]={1024,2048,4096};
    htls_dyn_rsa_key *keys[3]={&key1024,&key2048,&key4096};
    for(size_t i=0; i<3; i++)
    {
        size_t key_bytes=bit_list[i]/8;
        std::vector<uint8_t> cipher(key_bytes+8,0xA5);
        size_t cipher_length=0;
        auto encrypt_start=std::chrono::steady_clock::now();
        bool encrypt_ok=htls_internal_test_rsa_encrypt_premaster(keys[i]->n.data(),keys[i]->n.size(),
                                                                 keys[i]->e.data(),keys[i]->e.size(),
                                                                 premaster,cipher.data(),&cipher_length)
                        && (cipher_length==key_bytes);
        auto encrypt_end=std::chrono::steady_clock::now();
        for(size_t j=key_bytes; encrypt_ok && j<cipher.size(); j++)
        {
            encrypt_ok=(cipher[j]==0xA5);
        }
        std::vector<uint8_t> decrypted(48,0);
        auto decrypt_start=std::chrono::steady_clock::now();
        bool decrypt_ok=encrypt_ok
                        && htls_internal_test_rsa_decrypt_premaster_ex(keys[i]->n.data(),keys[i]->n.size(),
                                                                        keys[i]->d.data(),keys[i]->d.size(),
                                                                        keys[i]->p.data(),keys[i]->p.size(),
                                                                        keys[i]->q.data(),keys[i]->q.size(),
                                                                        keys[i]->dp.data(),keys[i]->dp.size(),
                                                                        keys[i]->dq.data(),keys[i]->dq.size(),
                                                                        keys[i]->qinv.data(),keys[i]->qinv.size(),
                                                                        cipher.data(),cipher_length,decrypted.data())
                        && (memcmp(decrypted.data(),premaster,sizeof(premaster))==0);
        auto decrypt_end=std::chrono::steady_clock::now();
        double encrypt_ms=std::chrono::duration<double,std::milli>(encrypt_end-encrypt_start).count();
        double decrypt_ms=std::chrono::duration<double,std::milli>(decrypt_end-decrypt_start).count();
        ok=ok && encrypt_ok && decrypt_ok;
        if(decrypt_ok)
        {
            std::vector<uint8_t> tampered=cipher;
            tampered[tampered.size()-1]^=0x01;
            std::vector<uint8_t> bad(48,0);
            ok=ok && !htls_internal_test_rsa_decrypt_premaster_ex(keys[i]->n.data(),keys[i]->n.size(),
                                                                  keys[i]->d.data(),keys[i]->d.size(),
                                                                  keys[i]->p.data(),keys[i]->p.size(),
                                                                  keys[i]->q.data(),keys[i]->q.size(),
                                                                  keys[i]->dp.data(),keys[i]->dp.size(),
                                                                  keys[i]->dq.data(),keys[i]->dq.size(),
                                                                  keys[i]->qinv.data(),keys[i]->qinv.size(),
                                                                  tampered.data(),tampered.size(),bad.data());
        }
        printf("htls dynamic rsa: premaster %zu encrypt %s (%.1f ms) decrypt %s (%.1f ms)\r\n",
               bit_list[i],encrypt_ok?"ok":"failed",encrypt_ms,decrypt_ok?"ok":"failed",decrypt_ms);
    }
    {
        /* 过短模数与超长密文必须拒绝。 */
        std::vector<uint8_t> short_n(50,0x11);
        std::vector<uint8_t> e={0x01,0x00,0x01};
        std::vector<uint8_t> cipher(128,0);
        size_t cipher_length=0;
        ok=ok && !htls_internal_test_rsa_encrypt_premaster(short_n.data(),short_n.size(),e.data(),e.size(),
                                                           premaster,cipher.data(),&cipher_length);
        std::vector<uint8_t> oversized(129,0);
        std::vector<uint8_t> premaster_out(48,0);
        ok=ok && !htls_internal_test_rsa_decrypt_premaster_ex(key1024.n.data(),key1024.n.size(),
                                                              key1024.d.data(),key1024.d.size(),
                                                              key1024.p.data(),key1024.p.size(),
                                                              key1024.q.data(),key1024.q.size(),
                                                              key1024.dp.data(),key1024.dp.size(),
                                                              key1024.dq.data(),key1024.dq.size(),
                                                              key1024.qinv.data(),key1024.qinv.size(),
                                                              oversized.data(),oversized.size(),premaster_out.data());
        printf("htls dynamic rsa: premaster negative %s\r\n",ok?"ok":"failed");
    }
    return ok;
}

struct htls_dyn_stream_link
{
    std::vector<uint8_t> a_to_b;
    std::vector<uint8_t> b_to_a;
};

struct htls_dyn_stream_endpoint
{
    htls_dyn_stream_link *link;
    bool from_a;
};

static int htls_dyn_stream_read(htls_net_t *net,uint8_t *buffer,size_t length)
{
    htls_dyn_stream_endpoint *endpoint=(htls_dyn_stream_endpoint *)htls_net_get_user(net);
    if((endpoint==NULL) || (endpoint->link==NULL)) return -1;
    std::vector<uint8_t> &queue=endpoint->from_a?endpoint->link->b_to_a:endpoint->link->a_to_b;
    if(queue.empty()) return 0;
    size_t read_length=length;
    if(read_length>queue.size()) read_length=queue.size();
    if(read_length>0)
    {
        memcpy(buffer,queue.data(),read_length);
        queue.erase(queue.begin(),queue.begin()+(std::ptrdiff_t)read_length);
    }
    return (int)read_length;
}

static int htls_dyn_stream_write(htls_net_t *net,const uint8_t *buffer,size_t length)
{
    htls_dyn_stream_endpoint *endpoint=(htls_dyn_stream_endpoint *)htls_net_get_user(net);
    if((endpoint==NULL) || (endpoint->link==NULL)) return -1;
    std::vector<uint8_t> &queue=endpoint->from_a?endpoint->link->a_to_b:endpoint->link->b_to_a;
    if(queue.size()>262144) return 0;
    queue.insert(queue.end(),buffer,buffer+length);
    return (int)length;
}

static void htls_dyn_config_set_rsa(htls_tls_config_t *config,const htls_dyn_rsa_key *key)
{
    config->rsa_n=key->n.empty()?NULL:key->n.data(); config->rsa_n_length=key->n.size();
    config->rsa_e=key->e.empty()?NULL:key->e.data(); config->rsa_e_length=key->e.size();
    config->rsa_d=key->d.empty()?NULL:key->d.data(); config->rsa_d_length=key->d.size();
    config->rsa_p=key->p.empty()?NULL:key->p.data(); config->rsa_p_length=key->p.size();
    config->rsa_q=key->q.empty()?NULL:key->q.data(); config->rsa_q_length=key->q.size();
    config->rsa_dp=key->dp.empty()?NULL:key->dp.data(); config->rsa_dp_length=key->dp.size();
    config->rsa_dq=key->dq.empty()?NULL:key->dq.data(); config->rsa_dq_length=key->dq.size();
    config->rsa_qinv=key->qinv.empty()?NULL:key->qinv.data(); config->rsa_qinv_length=key->qinv.size();
}

static bool htls_dyn_exchange_data(htls_context_t *client,htls_context_t *server,const uint8_t *client_data,size_t client_len,
                                   const uint8_t *server_data,size_t server_len)
{
    uint8_t buffer[64];
    size_t written=0,read_length=0;
    bool ok=htls_write(client,client_data,client_len,&written)==HTLS_OK && (written==client_len);
    for(size_t i=0; ok && (i<1000) && (read_length<client_len); i++)
    {
        size_t current=0;
        htls_result_t result=htls_read(server,buffer+read_length,std::min(sizeof(buffer)-read_length,client_len-read_length),&current);
        read_length+=current;
        if((result!=HTLS_OK) && (result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE)) ok=false;
        if((result==HTLS_WANT_READ) && (current==0))
        {
            (void)htls_connect(server);
        }
    }
    ok=ok && (read_length==client_len) && (memcmp(buffer,client_data,client_len)==0);
    written=0;
    read_length=0;
    ok=ok && htls_write(server,server_data,server_len,&written)==HTLS_OK && (written==server_len);
    for(size_t i=0; ok && (i<1000) && (read_length<server_len); i++)
    {
        size_t current=0;
        htls_result_t result=htls_read(client,buffer+read_length,std::min(sizeof(buffer)-read_length,server_len-read_length),&current);
        read_length+=current;
        if((result!=HTLS_OK) && (result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE)) ok=false;
        if((result==HTLS_WANT_READ) && (current==0))
        {
            (void)htls_connect(client);
        }
    }
    ok=ok && (read_length==server_len) && (memcmp(buffer,server_data,server_len)==0);
    return ok;
}

static bool htls_dyn_tls_handshake(const char *name,uint16_t min_version,uint16_t max_version,uint16_t suite,
                                   bool mtls,bool expect_peer_key)
{
    htls_dyn_rsa_key key;
    htls_dyn_cert_material cert;
    bool ok=key.load(1024) && cert.load(hx509_dyn_cert1024);
    if(!ok) return false;
    htls_dyn_stream_link link;
    htls_dyn_stream_endpoint client_endpoint={&link,true};
    htls_dyn_stream_endpoint server_endpoint={&link,false};
    htls_tls_config_t client_config;
    htls_tls_config_t server_config;
    htls_tls_config_init(&client_config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_DEFAULT);
    htls_tls_config_set_io(&client_config,htls_dyn_stream_read,htls_dyn_stream_write,&client_endpoint);
    client_config.trust_anchor=cert.der.data();
    client_config.trust_anchor_length=cert.der.size();
    client_config.server_name="localhost";
    client_config.verify_mode=HTLS_VERIFY_PEER;
    client_config.cipher_suites=&suite;
    client_config.cipher_suite_count=1;
    client_config.min_version=min_version;
    client_config.max_version=max_version;
    if(mtls)
    {
        client_config.certificate=cert.der.data();
        client_config.certificate_length=cert.der.size();
        htls_dyn_config_set_rsa(&client_config,&key);
    }
    htls_certificate_t client_anchor;
    memset(&client_anchor,0,sizeof(client_anchor));
    client_anchor.der=cert.der.data();
    client_anchor.length=cert.der.size();
    htls_tls_config_init(&server_config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
    htls_tls_config_set_io(&server_config,htls_dyn_stream_read,htls_dyn_stream_write,&server_endpoint);
    server_config.certificate=cert.der.data();
    server_config.certificate_length=cert.der.size();
    htls_dyn_config_set_rsa(&server_config,&key);
    server_config.cipher_suites=&suite;
    server_config.cipher_suite_count=1;
    server_config.min_version=min_version;
    server_config.max_version=max_version;
    if(mtls)
    {
        server_config.flags.request_client_certificate=true;
        server_config.flags.require_client_certificate=true;
        server_config.client_trust_anchors=&client_anchor;
        server_config.client_trust_anchor_count=1;
    }
    htls_context_t *client=htls_context_create(&client_config);
    htls_context_t *server=htls_context_create(&server_config);
    ok=(client!=NULL) && (server!=NULL);
    if(!ok)
    {
        if(client!=NULL) htls_context_free(client);
        if(server!=NULL) htls_context_free(server);
        printf("htls dynamic rsa: %s context create failed\r\n",name);
        return false;
    }
    bool client_connected=false;
    bool server_connected=false;
    for(int i=0; ok && (i<200000) && !(client_connected && server_connected); i++)
    {
        htls_result_t result=htls_connect(client);
        if(result==HTLS_OK) client_connected=true;
        else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE)) ok=false;
        result=htls_connect(server);
        if(result==HTLS_OK) server_connected=true;
        else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE)) ok=false;
    }
    ok=ok && client_connected && server_connected;
    if(ok && expect_peer_key)
    {
        ok=(client->peer_key_type==HTLS_CERTIFICATE_KEY_RSA || client->peer_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS)
           && (client->peer_key.rsa.n!=NULL) && (client->peer_key.rsa.n_length==128)
           && (client->peer_key.rsa.e!=NULL) && (client->peer_key.rsa.e_length>0);
    }
    if(ok && mtls)
    {
        ok=(server->peer_client_key_type==HTLS_CERTIFICATE_KEY_RSA || server->peer_client_key_type==HTLS_CERTIFICATE_KEY_RSA_PSS)
           && (server->peer_client_key.rsa.n!=NULL) && (server->peer_client_key.rsa.n_length==128)
           && (server->peer_client_key.rsa.e!=NULL) && (server->peer_client_key.rsa.e_length>0);
    }
    if(ok)
    {
        const uint8_t from_client[]="dynamic-rsa-client-data";
        const uint8_t from_server[]="dynamic-rsa-server-data";
        ok=htls_dyn_exchange_data(client,server,from_client,sizeof(from_client),from_server,sizeof(from_server));
    }
    if(!ok)
    {
        printf("htls dynamic rsa: handshake %s detail client_state=%d server_state=%d client_err=%s server_err=%s\r\n",
               name,(int)client->htls_tls_state,(int)server->htls_tls_state,
               htls_error_string(htls_get_error(client)),htls_error_string(htls_get_error(server)));
    }
    printf("htls dynamic rsa: handshake %s %s\r\n",name,ok?"ok":"failed");
    htls_shutdown(client);
    htls_shutdown(server);
    htls_context_free(client);
    htls_context_free(server);
    return ok;
}

struct htls_dyn_packet_link
{
    std::vector<std::vector<uint8_t> > a_to_b;
    std::vector<std::vector<uint8_t> > b_to_a;
};

struct htls_dyn_packet_endpoint
{
    htls_dyn_packet_link *link;
    bool from_a;
};

static int htls_dyn_packet_read(htls_net_t *net,uint8_t *buffer,size_t length)
{
    htls_dyn_packet_endpoint *endpoint=(htls_dyn_packet_endpoint *)htls_net_get_user(net);
    if((endpoint==NULL) || (endpoint->link==NULL)) return -1;
    std::vector<std::vector<uint8_t> > &queue=endpoint->from_a?endpoint->link->b_to_a:endpoint->link->a_to_b;
    if(queue.empty()) return 0;
    std::vector<uint8_t> &packet=queue.front();
    if(packet.size()>length)
    {
        return -1;
    }
    if(packet.size()>0) memcpy(buffer,packet.data(),packet.size());
    size_t read_length=packet.size();
    queue.erase(queue.begin());
    return (int)read_length;
}

static int htls_dyn_packet_write(htls_net_t *net,const uint8_t *buffer,size_t length)
{
    htls_dyn_packet_endpoint *endpoint=(htls_dyn_packet_endpoint *)htls_net_get_user(net);
    if((endpoint==NULL) || (endpoint->link==NULL)) return -1;
    std::vector<std::vector<uint8_t> > &queue=endpoint->from_a?endpoint->link->a_to_b:endpoint->link->b_to_a;
    if(queue.size()>1024) return 0;
    queue.push_back(std::vector<uint8_t>(buffer,buffer+length));
    return (int)length;
}

static bool htls_dyn_dtls_handshake()
{
    htls_dyn_rsa_key key;
    htls_dyn_cert_material cert;
    bool ok=key.load(1024) && cert.load(hx509_dyn_cert1024);
    if(!ok) return false;
    htls_dyn_packet_link link;
    htls_dyn_packet_endpoint client_endpoint={&link,true};
    htls_dyn_packet_endpoint server_endpoint={&link,false};
    const uint16_t suite=HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256;
    htls_dtls_config_t client_config;
    htls_dtls_config_t server_config;
    htls_dtls_config_init(&client_config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_DEFAULT);
    client_config.tls.net.read_callback=htls_dyn_packet_read;
    client_config.tls.net.write_callback=htls_dyn_packet_write;
    client_config.tls.net.user=&client_endpoint;
    client_config.tls.trust_anchor=cert.der.data();
    client_config.tls.trust_anchor_length=cert.der.size();
    client_config.tls.server_name="localhost";
    client_config.tls.verify_mode=HTLS_VERIFY_PEER;
    client_config.tls.cipher_suites=&suite;
    client_config.tls.cipher_suite_count=1;
    client_config.tls.min_version=HTLS_VERSION_TLS12;
    client_config.tls.max_version=HTLS_VERSION_TLS12;
    htls_dtls_config_set_retransmit(&client_config,1000,20);
    htls_dtls_config_init(&server_config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
    server_config.tls.net.read_callback=htls_dyn_packet_read;
    server_config.tls.net.write_callback=htls_dyn_packet_write;
    server_config.tls.net.user=&server_endpoint;
    server_config.tls.certificate=cert.der.data();
    server_config.tls.certificate_length=cert.der.size();
    htls_dyn_config_set_rsa(&server_config.tls,&key);
    server_config.tls.cipher_suites=&suite;
    server_config.tls.cipher_suite_count=1;
    server_config.tls.min_version=HTLS_VERSION_TLS12;
    server_config.tls.max_version=HTLS_VERSION_TLS12;
    htls_dtls_config_set_retransmit(&server_config,1000,20);
    htls_dtls_context_t *client=htls_dtls_context_create(&client_config);
    htls_dtls_context_t *server=htls_dtls_context_create(&server_config);
    ok=(client!=NULL) && (server!=NULL);
    if(ok)
    {
        bool client_connected=false;
        bool server_connected=false;
        for(int i=0; ok && (i<200000) && !(client_connected && server_connected); i++)
        {
            htls_result_t result=htls_dtls_connect(client);
            if(result==HTLS_OK) client_connected=true;
            else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE)) ok=false;
            result=htls_dtls_connect(server);
            if(result==HTLS_OK) server_connected=true;
            else if((result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE)) ok=false;
            if((i%64)==63) std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
        ok=ok && client_connected && server_connected;
        if(ok)
        {
            const uint8_t client_data[]="dtls-dynamic-rsa";
            const uint8_t server_data[]="dtls-dynamic-rsa-ok";
            size_t written=0;
            ok=htls_dtls_write(client,client_data,sizeof(client_data),&written)==HTLS_OK && (written==sizeof(client_data));
            uint8_t buffer[64];
            size_t read_length=0;
            for(int i=0; ok && (i<1000) && (read_length<sizeof(client_data)); i++)
            {
                size_t current=0;
                htls_result_t result=htls_dtls_read(server,buffer+read_length,sizeof(client_data)-read_length,&current);
                read_length+=current;
                if((result!=HTLS_OK) && (result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE)) ok=false;
                (void)htls_dtls_connect(server);
                if((i%64)==63) std::this_thread::sleep_for(std::chrono::microseconds(100));
            }
            ok=ok && (read_length==sizeof(client_data)) && (memcmp(buffer,client_data,sizeof(client_data))==0);
            written=0;
            ok=ok && htls_dtls_write(server,server_data,sizeof(server_data),&written)==HTLS_OK && (written==sizeof(server_data));
            read_length=0;
            for(int i=0; ok && (i<1000) && (read_length<sizeof(server_data)); i++)
            {
                size_t current=0;
                htls_result_t result=htls_dtls_read(client,buffer+read_length,sizeof(server_data)-read_length,&current);
                read_length+=current;
                if((result!=HTLS_OK) && (result!=HTLS_WANT_READ) && (result!=HTLS_WANT_WRITE)) ok=false;
                (void)htls_dtls_connect(client);
                if((i%64)==63) std::this_thread::sleep_for(std::chrono::microseconds(100));
            }
            ok=ok && (read_length==sizeof(server_data)) && (memcmp(buffer,server_data,sizeof(server_data))==0);
        }
        if(ok)
        {
            htls_context_t *tls_client=htls_dtls_get_tls_context(client);
            ok=ok && (tls_client!=NULL) && (tls_client->peer_key.rsa.n!=NULL) && (tls_client->peer_key.rsa.n_length==128);
        }
    }
    printf("htls dynamic rsa: dtls1.2 handshake %s\r\n",ok?"ok":"failed");
    if(client!=NULL) htls_dtls_context_free(client);
    if(server!=NULL) htls_dtls_context_free(server);
    return ok;
}

struct htls_dyn_pair_result
{
    bool client_connected=false;
    bool server_connected=false;
    bool client_failed=false;
    bool server_failed=false;
    htls_error_t client_error=HTLS_ERROR_NONE;
    htls_error_t server_error=HTLS_ERROR_NONE;
    bool data_ok=false;
};

static bool htls_dyn_run_pair(htls_context_t *client,htls_context_t *server,bool expect_data,htls_dyn_pair_result &result)
{
    bool completed=false;
    for(int i=0; i<50000 && !completed; i++)
    {
        htls_result_t client_result=htls_connect(client);
        if(client_result==HTLS_OK)
        {
            result.client_connected=true;
        }
        else if(client_result==HTLS_ERROR)
        {
            result.client_failed=true;
            result.client_error=htls_get_error(client);
            completed=true;
            break;
        }
        else if((client_result!=HTLS_WANT_READ) && (client_result!=HTLS_WANT_WRITE))
        {
            return false;
        }
        htls_result_t server_result=htls_connect(server);
        if(server_result==HTLS_OK)
        {
            result.server_connected=true;
        }
        else if(server_result==HTLS_ERROR)
        {
            result.server_failed=true;
            result.server_error=htls_get_error(server);
            completed=true;
            break;
        }
        else if((server_result!=HTLS_WANT_READ) && (server_result!=HTLS_WANT_WRITE))
        {
            return false;
        }
        if(result.client_connected && result.server_connected)
        {
            completed=true;
        }
    }
    if(!completed)
    {
        return false;
    }
    if(result.client_failed || result.server_failed)
    {
        return (!result.client_connected) && (!result.server_connected);
    }
    if(!result.client_connected || !result.server_connected)
    {
        return false;
    }
    if(expect_data)
    {
        static const uint8_t from_client[]="dynamic-rsa-client-data";
        static const uint8_t from_server[]="dynamic-rsa-server-data";
        if(!htls_dyn_exchange_data(client,server,from_client,sizeof(from_client),from_server,sizeof(from_server)))
        {
            return false;
        }
        result.data_ok=true;
    }
    return true;
}

static bool htls_dyn_create_pair(const uint8_t *cert_der,size_t cert_der_length,const htls_dyn_rsa_key *key,
                                 uint16_t min_version,uint16_t max_version,const uint16_t *suite,
                                 htls_verify_mode_t verify_mode,
                                 htls_dyn_stream_link &link,htls_dyn_stream_endpoint &client_endpoint,htls_dyn_stream_endpoint &server_endpoint,
                                 htls_tls_config_t &client_config,htls_tls_config_t &server_config,
                                 htls_context_t **client_out,htls_context_t **server_out)
{
    *client_out=NULL;
    *server_out=NULL;
    client_endpoint.link=&link; client_endpoint.from_a=true;
    server_endpoint.link=&link; server_endpoint.from_a=false;
    htls_tls_config_init(&client_config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_DEFAULT);
    htls_tls_config_set_io(&client_config,htls_dyn_stream_read,htls_dyn_stream_write,&client_endpoint);
    if(verify_mode!=HTLS_VERIFY_NONE)
    {
        client_config.trust_anchor=cert_der;
        client_config.trust_anchor_length=cert_der_length;
    }
    client_config.server_name="localhost";
    client_config.verify_mode=verify_mode;
    client_config.cipher_suites=suite;
    client_config.cipher_suite_count=1;
    client_config.min_version=min_version;
    client_config.max_version=max_version;
    htls_tls_config_init(&server_config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
    htls_tls_config_set_io(&server_config,htls_dyn_stream_read,htls_dyn_stream_write,&server_endpoint);
    server_config.certificate=cert_der;
    server_config.certificate_length=cert_der_length;
    htls_dyn_config_set_rsa(&server_config,key);
    server_config.cipher_suites=suite;
    server_config.cipher_suite_count=1;
    server_config.min_version=min_version;
    server_config.max_version=max_version;
    htls_context_t *client=htls_context_create(&client_config);
    htls_context_t *server=htls_context_create(&server_config);
    if((client==NULL) || (server==NULL))
    {
        if(client!=NULL) htls_context_free(client);
        if(server!=NULL) htls_context_free(server);
        return false;
    }
    *client_out=client;
    *server_out=server;
    return true;
}

static std::vector<std::vector<uint8_t> > htls_dyn_credentials_freed_buffers;

static void htls_dyn_credentials_free_capture(const uint8_t *data,size_t length)
{
    htls_dyn_credentials_freed_buffers.emplace_back(data,data+length);
}

static bool htls_dyn_credentials_freed_all_zero(void)
{
    for(size_t i=0; i<htls_dyn_credentials_freed_buffers.size(); i++)
    {
        const std::vector<uint8_t> &buffer=htls_dyn_credentials_freed_buffers[i];
        for(size_t j=0; j<buffer.size(); j++)
        {
            if(buffer[j]!=0)
            {
                return false;
            }
        }
    }
    return true;
}

static std::vector<uint8_t> htls_dyn_cv_content;
static std::vector<uint8_t> htls_dyn_cv_signature;
static size_t htls_dyn_cv_count=0;

static void htls_dyn_cv_capture(void *usr,const uint8_t *content,size_t content_length,const uint8_t *signature,size_t signature_length)
{
    (void)usr;
    htls_dyn_cv_content.assign(content,content+content_length);
    htls_dyn_cv_signature.assign(signature,signature+signature_length);
    htls_dyn_cv_count++;
}

static bool htls_dyn_leading_zero_tests()
{
    htls_dyn_rsa_key key;
    htls_dyn_cert_material cert;
    bool ok=key.load(1024) && cert.load(hx509_dyn_cert1024);
    if(!ok) return false;
    htls_dyn_rsa_key lzkey=key;
    lzkey.n=htls_dyn_prefix_zero(key.n);
    lzkey.d=htls_dyn_prefix_zero(key.d);
    lzkey.p=htls_dyn_prefix_zero(key.p);
    lzkey.e=htls_dyn_prefix_zero(key.e);
    {
        htls_dyn_stream_link link;
        htls_dyn_stream_endpoint endpoint={&link,true};
        htls_tls_config_t config;
        htls_tls_config_init(&config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
        htls_tls_config_set_io(&config,htls_dyn_stream_read,htls_dyn_stream_write,&endpoint);
        config.certificate=cert.der.data();
        config.certificate_length=cert.der.size();
        htls_dyn_config_set_rsa(&config,&lzkey);
        ok=ok && htls_tls_config_check(&config);
        htls_context_t *context=htls_tls_config_check(&config)?htls_context_create(&config):NULL;
        ok=ok && (context!=NULL);
        if(context!=NULL) htls_context_free(context);
    }
    {
        const uint16_t suite=HTLS_CIPHER_RSA_AES128_GCM_SHA256;
        htls_dyn_stream_link link;
        htls_dyn_stream_endpoint client_endpoint;
        htls_dyn_stream_endpoint server_endpoint;
        htls_tls_config_t client_config,server_config;
        htls_context_t *client=NULL,*server=NULL;
        bool created=htls_dyn_create_pair(cert.der.data(),cert.der.size(),&lzkey,
                                          HTLS_VERSION_TLS12,HTLS_VERSION_TLS12,&suite,HTLS_VERIFY_PEER,
                                          link,client_endpoint,server_endpoint,client_config,server_config,&client,&server);
        htls_dyn_pair_result result;
        bool run_ok=created && htls_dyn_run_pair(client,server,true,result);
        ok=ok && run_ok && result.client_connected && result.server_connected && result.data_ok;
        if(client!=NULL) htls_context_free(client);
        if(server!=NULL) htls_context_free(server);
    }
    {
        const uint16_t suite=HTLS_CIPHER_AES_128_GCM_SHA256;
        htls_dyn_stream_link link;
        htls_dyn_stream_endpoint client_endpoint;
        htls_dyn_stream_endpoint server_endpoint;
        htls_tls_config_t client_config,server_config;
        htls_context_t *client=NULL,*server=NULL;
        bool created=htls_dyn_create_pair(cert.der.data(),cert.der.size(),&lzkey,
                                          HTLS_VERSION_TLS13,HTLS_VERSION_TLS13,&suite,HTLS_VERIFY_PEER,
                                          link,client_endpoint,server_endpoint,client_config,server_config,&client,&server);
        htls_dyn_pair_result result;
        bool run_ok=created && htls_dyn_run_pair(client,server,true,result);
        ok=ok && run_ok && result.client_connected && result.server_connected && result.data_ok;
        if(client!=NULL) htls_context_free(client);
        if(server!=NULL) htls_context_free(server);
    }
    printf("htls dynamic rsa: leading-zero fields %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool htls_dyn_pss_rsa_suite_cleanup_test()
{
    htls_dyn_rsa_key key;
    htls_dyn_cert_material cert;
    bool ok=key.load(2048) && cert.load(hx509_dyn_certpss_salt32);
    if(!ok) return false;
    const uint16_t suite=HTLS_CIPHER_RSA_AES128_GCM_SHA256;
    htls_dyn_stream_link link;
    htls_dyn_stream_endpoint endpoint={&link,true};
    htls_tls_config_t config;
    htls_tls_config_init(&config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_DEFAULT);
    htls_tls_config_set_io(&config,htls_dyn_stream_read,htls_dyn_stream_write,&endpoint);
    config.verify_mode=HTLS_VERIFY_NONE;
    config.cipher_suites=&suite;
    config.cipher_suite_count=1;
    config.min_version=HTLS_VERSION_TLS12;
    config.max_version=HTLS_VERSION_TLS12;
    htls_context_t *context=htls_context_create(&config);
    ok=ok && (context!=NULL);
    if(context!=NULL)
    {
        bool parsed=htls_internal_test_parse_server_certificate_suite(context,suite,cert.der.data(),cert.der.size());
        ok=ok && !parsed && (htls_get_error(context)==HTLS_ERROR_BAD_CERTIFICATE)
           && (context->peer_key_type==HTLS_CERTIFICATE_KEY_NONE)
           && (context->peer_key.rsa.n==NULL) && (context->peer_key.rsa.e==NULL);
        htls_context_free(context);
    }
    printf("htls dynamic rsa: pss cert rsa suite cleanup %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool htls_dyn_credentials_zero_tests()
{
    htls_credentials_t *credentials=htls_credentials_create();
    if(credentials==NULL) return false;
    bool ok=true;
    htls_dyn_credentials_freed_buffers.clear();
    htls_internal_test_set_credentials_free_hook(htls_dyn_credentials_free_capture);
    ok=ok && htls_credentials_load_rsa_private_key_pem(credentials,(const uint8_t *)htls_dyn_rsa_key1024_valid_pem,strlen(htls_dyn_rsa_key1024_valid_pem));
    ok=ok && (htls_dyn_credentials_freed_buffers.empty());
    htls_dyn_credentials_freed_buffers.clear();
    ok=ok && htls_credentials_load_rsa_private_key_pem(credentials,(const uint8_t *)htls_dyn_rsa_key1024_valid_pem,strlen(htls_dyn_rsa_key1024_valid_pem));
    ok=ok && (htls_dyn_credentials_freed_buffers.size()>=8) && htls_dyn_credentials_freed_all_zero();
    htls_dyn_credentials_freed_buffers.clear();
    ok=ok && !htls_credentials_load_rsa_private_key_pem(credentials,(const uint8_t *)htls_dyn_rsa_key1024_bad_basic_pem,strlen(htls_dyn_rsa_key1024_bad_basic_pem));
    ok=ok && (htls_dyn_credentials_freed_buffers.size()>=2) && htls_dyn_credentials_freed_all_zero();
    htls_dyn_credentials_freed_buffers.clear();
    ok=ok && htls_credentials_load_rsa_private_key_pem(credentials,(const uint8_t *)htls_dyn_rsa_key1024_bad_crt_pem,strlen(htls_dyn_rsa_key1024_bad_crt_pem));
    ok=ok && (htls_dyn_credentials_freed_buffers.size()>=1) && htls_dyn_credentials_freed_all_zero();
    htls_dyn_credentials_freed_buffers.clear();
    ok=ok && !htls_credentials_load_rsa_private_key_pem(credentials,(const uint8_t *)htls_dyn_rsa_key1024_bad_crt_math_pem,strlen(htls_dyn_rsa_key1024_bad_crt_math_pem));
    ok=ok && (htls_dyn_credentials_freed_buffers.size()>=8) && htls_dyn_credentials_freed_all_zero();
    htls_dyn_credentials_freed_buffers.clear();
    htls_credentials_free(credentials);
    ok=ok && (htls_dyn_credentials_freed_buffers.size()>=3) && htls_dyn_credentials_freed_all_zero();
    htls_internal_test_set_credentials_free_hook(NULL);
    printf("htls dynamic rsa: credentials zeroization %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool htls_dyn_rsa_policy_tests()
{
    bool ok=true;
    ok=ok && (hpss_rsa_min_modulus_bits()==512) && (hpss_rsa_max_modulus_bits()==16384) && (hpss_rsa_max_exponent_bits()==256);
    std::vector<uint8_t> mod512(64,0);
    mod512[0]=0x80;
    std::vector<uint8_t> mod511(64,0);
    mod511[0]=0x40;
    std::vector<uint8_t> mod16384(2048,0);
    mod16384[0]=0x80;
    std::vector<uint8_t> mod16385(2049,0);
    mod16385[0]=0x01;
    mod16385[2048]=0x01;
    std::vector<uint8_t> mod32768(4096,0);
    mod32768[0]=0x80;
    mod32768[4095]=0x01;
    std::vector<uint8_t> mod_zero(128,0);
    std::vector<uint8_t> mod512_lz=htls_dyn_prefix_zero(mod512);
    size_t normalized_length=0;
    size_t modulus_bits=0;
    ok=ok && hpss_rsa_modulus_policy_check(mod512.data(),mod512.size(),&normalized_length,&modulus_bits)
       && (normalized_length==64) && (modulus_bits==512);
    ok=ok && hpss_rsa_modulus_policy_check(mod512_lz.data(),mod512_lz.size(),&normalized_length,&modulus_bits)
       && (normalized_length==64) && (modulus_bits==512);
    ok=ok && hpss_rsa_modulus_policy_check(mod16384.data(),mod16384.size(),&normalized_length,&modulus_bits)
       && (normalized_length==2048) && (modulus_bits==16384);
    ok=ok && !hpss_rsa_modulus_policy_check(mod511.data(),mod511.size(),NULL,NULL);
    ok=ok && !hpss_rsa_modulus_policy_check(mod16385.data(),mod16385.size(),NULL,NULL);
    ok=ok && !hpss_rsa_modulus_policy_check(mod32768.data(),mod32768.size(),NULL,NULL);
    ok=ok && !hpss_rsa_modulus_policy_check(mod_zero.data(),mod_zero.size(),NULL,NULL);
    ok=ok && !hpss_rsa_modulus_policy_check(NULL,0,NULL,NULL);
    std::vector<uint8_t> e65537={0x01,0x00,0x01};
    std::vector<uint8_t> e65537_lz=htls_dyn_prefix_zero(e65537);
    std::vector<uint8_t> e3={0x03};
    std::vector<uint8_t> e2={0x02};
    std::vector<uint8_t> e1={0x01};
    std::vector<uint8_t> e0={0x00};
    std::vector<uint8_t> e_even={0x01,0x00,0x00};
    std::vector<uint8_t> e256(32,0);
    e256[0]=0x80; e256[31]=0x01;
    std::vector<uint8_t> e257(33,0);
    e257[0]=0x01; e257[32]=0x01;
    std::vector<uint8_t> e2048(256,0);
    e2048[0]=0x80; e2048[255]=0x01;
    std::vector<uint8_t> e4096(512,0);
    e4096[0]=0x80; e4096[511]=0x01;
    ok=ok && hpss_rsa_public_exponent_policy_check(e65537.data(),e65537.size(),128);
    ok=ok && hpss_rsa_public_exponent_policy_check(e65537_lz.data(),e65537_lz.size(),128);
    ok=ok && hpss_rsa_public_exponent_policy_check(e3.data(),e3.size(),128);
    ok=ok && hpss_rsa_public_exponent_policy_check(e256.data(),e256.size(),128);
    ok=ok && !hpss_rsa_public_exponent_policy_check(e257.data(),e257.size(),128);
    ok=ok && !hpss_rsa_public_exponent_policy_check(e2048.data(),e2048.size(),128);
    ok=ok && !hpss_rsa_public_exponent_policy_check(e4096.data(),e4096.size(),128);
    ok=ok && !hpss_rsa_public_exponent_policy_check(e_even.data(),e_even.size(),128);
    ok=ok && !hpss_rsa_public_exponent_policy_check(e2.data(),e2.size(),128);
    ok=ok && !hpss_rsa_public_exponent_policy_check(e1.data(),e1.size(),128);
    ok=ok && !hpss_rsa_public_exponent_policy_check(e0.data(),e0.size(),128);
    ok=ok && !hpss_rsa_public_exponent_policy_check(NULL,0,128);
    ok=ok && !hpss_rsa_public_exponent_policy_check(e65537.data(),e65537.size(),0);
    std::vector<uint8_t> e_long_short_mod={0x01,0x00,0x00,0x00,0x01};
    ok=ok && !hpss_rsa_public_exponent_policy_check(e_long_short_mod.data(),e_long_short_mod.size(),4);

    htls_dyn_rsa_key key1024;
    ok=ok && key1024.load(1024);
    const uint8_t message[]={'p','o','l','i','c','y','-','t','e','s','t'};
    uint8_t hash[32];
    ok=ok && (hsha2_sha256(message,sizeof(message),hash)==0);
    std::vector<uint8_t> valid_signature(128,0);
    size_t valid_signature_length=valid_signature.size();
    bool sign_ok=htls_internal_test_rsa_sign_hash_ex(4,key1024.n.data(),key1024.n.size(),
                                                    key1024.d.data(),key1024.d.size(),
                                                    key1024.p.data(),key1024.p.size(),key1024.q.data(),key1024.q.size(),
                                                    key1024.dp.data(),key1024.dp.size(),key1024.dq.data(),key1024.dq.size(),
                                                    key1024.qinv.data(),key1024.qinv.size(),
                                                    hash,sizeof(hash),valid_signature.data(),&valid_signature_length);
    ok=ok && sign_ok && (valid_signature_length==128);
    htls_internal_test_rsa_modpow_reset();
    ok=ok && htls_internal_test_rsa_verify_hash(4,key1024.n.data(),key1024.n.size(),key1024.e.data(),key1024.e.size(),
                                                hash,sizeof(hash),valid_signature.data(),valid_signature.size());
    ok=ok && (htls_internal_test_rsa_modpow_count()==1);
    {
        std::vector<uint8_t> sig128(128,0);
        htls_internal_test_rsa_modpow_reset();
        bool rejected=!htls_internal_test_rsa_verify_hash(4,mod16385.data(),mod16385.size(),e65537.data(),e65537.size(),
                                                          hash,sizeof(hash),sig128.data(),sig128.size());
        rejected=rejected && !htls_internal_test_rsa_verify_hash(4,mod32768.data(),mod32768.size(),e65537.data(),e65537.size(),
                                                                 hash,sizeof(hash),sig128.data(),sig128.size());
        rejected=rejected && !htls_internal_test_rsa_verify_hash(4,key1024.n.data(),key1024.n.size(),e2048.data(),e2048.size(),
                                                                 hash,sizeof(hash),sig128.data(),sig128.size());
        rejected=rejected && !htls_internal_test_rsa_verify_hash(4,key1024.n.data(),key1024.n.size(),e4096.data(),e4096.size(),
                                                                 hash,sizeof(hash),sig128.data(),sig128.size());
        rejected=rejected && !htls_internal_test_rsa_verify_hash(4,key1024.n.data(),key1024.n.size(),e_even.data(),e_even.size(),
                                                                 hash,sizeof(hash),sig128.data(),sig128.size());
        rejected=rejected && !htls_internal_test_rsa_verify_hash(4,key1024.n.data(),key1024.n.size(),e1.data(),e1.size(),
                                                                 hash,sizeof(hash),sig128.data(),sig128.size());
        rejected=rejected && !htls_internal_test_rsa_verify_hash(4,key1024.n.data(),key1024.n.size(),e0.data(),e0.size(),
                                                                 hash,sizeof(hash),sig128.data(),sig128.size());
        ok=ok && rejected && (htls_internal_test_rsa_modpow_count()==0);
    }
    {
        std::vector<uint8_t> premaster(48,0x11);
        std::vector<uint8_t> cipher(128,0);
        size_t cipher_length=0;
        htls_internal_test_rsa_modpow_reset();
        bool rejected=!htls_internal_test_rsa_encrypt_premaster(mod32768.data(),mod32768.size(),e65537.data(),e65537.size(),
                                                                premaster.data(),cipher.data(),&cipher_length);
        rejected=rejected && !htls_internal_test_rsa_encrypt_premaster(key1024.n.data(),key1024.n.size(),e4096.data(),e4096.size(),
                                                                       premaster.data(),cipher.data(),&cipher_length);
        rejected=rejected && !htls_internal_test_rsa_encrypt_premaster(key1024.n.data(),key1024.n.size(),e_even.data(),e_even.size(),
                                                                       premaster.data(),cipher.data(),&cipher_length);
        rejected=rejected && !htls_internal_test_rsa_encrypt_premaster(key1024.n.data(),key1024.n.size(),e1.data(),e1.size(),
                                                                       premaster.data(),cipher.data(),&cipher_length);
        rejected=rejected && !htls_internal_test_rsa_encrypt_premaster(key1024.n.data(),key1024.n.size(),e0.data(),e0.size(),
                                                                       premaster.data(),cipher.data(),&cipher_length);
        ok=ok && rejected && (htls_internal_test_rsa_modpow_count()==0);
    }
    {
        std::vector<uint8_t> premaster_out(48,0);
        std::vector<uint8_t> cipher(128,0);
        std::vector<uint8_t> oversized_d=htls_dyn_prefix_zero(key1024.d);
        oversized_d[0]=0x01;
        std::vector<uint8_t> zero_d(key1024.d.size(),0);
        htls_internal_test_rsa_modpow_reset();
        bool rejected=!htls_internal_test_rsa_decrypt_premaster_ex(mod32768.data(),mod32768.size(),
                                                                   key1024.d.data(),key1024.d.size(),
                                                                   NULL,0,NULL,0,NULL,0,NULL,0,NULL,0,
                                                                   cipher.data(),cipher.size(),premaster_out.data());
        rejected=rejected && !htls_internal_test_rsa_decrypt_premaster_ex(key1024.n.data(),key1024.n.size(),
                                                                          oversized_d.data(),oversized_d.size(),
                                                                          NULL,0,NULL,0,NULL,0,NULL,0,NULL,0,
                                                                          cipher.data(),cipher.size(),premaster_out.data());
        rejected=rejected && !htls_internal_test_rsa_decrypt_premaster_ex(key1024.n.data(),key1024.n.size(),
                                                                          zero_d.data(),zero_d.size(),
                                                                          NULL,0,NULL,0,NULL,0,NULL,0,NULL,0,
                                                                          cipher.data(),cipher.size(),premaster_out.data());
        std::vector<uint8_t> sig(128,0);
        size_t sig_len=sig.size();
        rejected=rejected && !htls_internal_test_rsa_sign_hash_ex(4,mod32768.data(),mod32768.size(),
                                                                  key1024.d.data(),key1024.d.size(),
                                                                  NULL,0,NULL,0,NULL,0,NULL,0,NULL,0,
                                                                  hash,sizeof(hash),sig.data(),&sig_len) && (sig_len==0);
        sig_len=sig.size();
        rejected=rejected && !htls_internal_test_rsa_sign_hash_ex(4,key1024.n.data(),key1024.n.size(),
                                                                  oversized_d.data(),oversized_d.size(),
                                                                  key1024.p.data(),key1024.p.size(),key1024.q.data(),key1024.q.size(),
                                                                  key1024.dp.data(),key1024.dp.size(),key1024.dq.data(),key1024.dq.size(),
                                                                  key1024.qinv.data(),key1024.qinv.size(),
                                                                  hash,sizeof(hash),sig.data(),&sig_len) && (sig_len==0);
        ok=ok && rejected && (htls_internal_test_rsa_modpow_count()==0);
    }
    {
        auto start=std::chrono::steady_clock::now();
        std::vector<uint8_t> sig128(128,0);
        bool rejected=!htls_internal_test_rsa_pss_verify_message(mod32768.data(),mod32768.size(),e65537.data(),e65537.size(),
                                                                 HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),
                                                                 sig128.data(),sig128.size(),0,false);
        rejected=rejected && !htls_internal_test_rsa_pss_verify_message(key1024.n.data(),key1024.n.size(),e4096.data(),e4096.size(),
                                                                        HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),
                                                                        sig128.data(),sig128.size(),0,false);
        rejected=rejected && !htls_internal_test_rsa_pss_verify_message(key1024.n.data(),key1024.n.size(),e_even.data(),e_even.size(),
                                                                        HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),
                                                                        sig128.data(),sig128.size(),0,false);
        auto end=std::chrono::steady_clock::now();
        double elapsed_ms=std::chrono::duration<double,std::milli>(end-start).count();
        ok=ok && rejected && (elapsed_ms<200.0);
    }
    {
        ok=ok && (hpss_dynamic_context_create(2049)==NULL);
        ok=ok && (hpss_dynamic_context_create(4096)==NULL);
        ok=ok && (hpss_dynamic_context_create(63)==NULL);
        hpss_dynamic_context_t *ctx=hpss_dynamic_context_create(2048);
        ok=ok && (ctx!=NULL);
        if(ctx!=NULL)
        {
            hpss_dynamic_key_t dk;
            memset(&dk,0,sizeof(dk));
            dk.n=mod16384.data(); dk.n_length=mod16384.size();
            dk.e=e4096.data(); dk.e_length=e4096.size();
            std::vector<uint8_t> sig(2048,0);
            auto start=std::chrono::steady_clock::now();
            bool rejected=!hpss_dynamic_verify_ex(ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,message,sizeof(message),&dk,sig.data(),sig.size());
            auto end=std::chrono::steady_clock::now();
            double elapsed_ms=std::chrono::duration<double,std::milli>(end-start).count();
            ok=ok && rejected && (elapsed_ms<200.0);
            hpss_dynamic_context_destroy(ctx);
        }
    }
    {
        hpss_context_t *ctx=hpss_context_create();
        ok=ok && (ctx!=NULL);
        if(ctx!=NULL)
        {
            hpss_key_t fixed;
            memset(&fixed,0,sizeof(fixed));
            memcpy(fixed.n,key1024.n.data(),key1024.n.size()); fixed.n_length=key1024.n.size();
            memcpy(fixed.d,key1024.d.data(),key1024.d.size()); fixed.d_length=key1024.d.size();
            memcpy(fixed.p,key1024.p.data(),key1024.p.size()); fixed.p_length=key1024.p.size();
            memcpy(fixed.q,key1024.q.data(),key1024.q.size()); fixed.q_length=key1024.q.size();
            memcpy(fixed.dp,key1024.dp.data(),key1024.dp.size()); fixed.dp_length=key1024.dp.size();
            memcpy(fixed.dq,key1024.dq.data(),key1024.dq.size()); fixed.dq_length=key1024.dq.size();
            memcpy(fixed.qinv,key1024.qinv.data(),key1024.qinv.size()); fixed.qinv_length=key1024.qinv.size();
            std::vector<uint8_t> sig128(128,0);
            auto start=std::chrono::steady_clock::now();
            memcpy(fixed.e,e4096.data(),e4096.size()); fixed.e_length=e4096.size();
            bool rejected=!hpss_verify(ctx,HPSS_HASH_SHA256,message,sizeof(message),&fixed,sig128.data(),sig128.size());
            uint8_t signature[128];
            size_t signature_length=sizeof(signature);
            rejected=rejected && !hpss_sign_with_salt(ctx,HPSS_HASH_SHA256,message,sizeof(message),&fixed,sig128.data(),32,signature,&signature_length)
                               && (signature_length==0);
            auto end=std::chrono::steady_clock::now();
            double elapsed_ms=std::chrono::duration<double,std::milli>(end-start).count();
            ok=ok && rejected && (elapsed_ms<200.0);
            hpss_context_destroy(ctx);
        }
    }
    {
        std::vector<uint8_t> cert_huge_mod,cert_huge_exp,cert_huge_both;
        ok=ok && htls_dyn_hex(hx509_dyn_cert_huge_mod,cert_huge_mod)
           && htls_dyn_hex(hx509_dyn_cert_huge_exp,cert_huge_exp)
           && htls_dyn_hex(hx509_dyn_cert_huge_both,cert_huge_both);
        auto start=std::chrono::steady_clock::now();
        bool rejected=!hx509_certificate_verify_self(cert_huge_mod.data(),cert_huge_mod.size());
        rejected=rejected && !hx509_certificate_verify_self(cert_huge_exp.data(),cert_huge_exp.size());
        rejected=rejected && !hx509_certificate_verify_self(cert_huge_both.data(),cert_huge_both.size());
        auto end=std::chrono::steady_clock::now();
        double elapsed_ms=std::chrono::duration<double,std::milli>(end-start).count();
        ok=ok && rejected && (elapsed_ms<200.0);
    }
    {
        htls_tls_config_t config;
        htls_tls_config_init(&config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
        htls_dyn_config_set_rsa(&config,&key1024);
        const uint8_t data[]={1,2,3,4};
        uint8_t signature[128];
        size_t signature_length=sizeof(signature);
        ok=ok && htls_internal_test_rsa_sign_raw_config(&config,data,sizeof(data),signature,&signature_length)
           && (signature_length==128);
        signature_length=127;
        ok=ok && !htls_internal_test_rsa_sign_raw_config(&config,data,sizeof(data),signature,&signature_length)
           && (signature_length==0);
        signature_length=sizeof(signature);
        ok=ok && !htls_internal_test_rsa_sign_raw_config(NULL,data,sizeof(data),signature,&signature_length)
           && (signature_length==0);
        signature_length=sizeof(signature);
        ok=ok && !htls_internal_test_rsa_sign_raw_config(&config,NULL,0,signature,&signature_length)
           && (signature_length==0);
        std::vector<uint8_t> zero_d(key1024.d.size(),0);
        const uint8_t *saved_d=config.rsa_d;
        size_t saved_d_length=config.rsa_d_length;
        config.rsa_d=zero_d.data();
        config.rsa_d_length=zero_d.size();
        signature_length=sizeof(signature);
        ok=ok && !htls_internal_test_rsa_sign_raw_config(&config,data,sizeof(data),signature,&signature_length)
           && (signature_length==0);
        config.rsa_d=saved_d;
        config.rsa_d_length=saved_d_length;
    }
    printf("htls dynamic rsa: policy bounds %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool htls_dyn_pss_tls_case(const char *name,const char *cert_hex,
                                  uint16_t min_version,uint16_t max_version,const uint16_t *suite,
                                  bool expect_success,
                                  bool server_override,uint8_t hash_override,uint8_t mgf_override,
                                  int32_t salt_override,bool salt_override_set,
                                  uint16_t force_server_scheme,bool capture_salt_check)
{
    htls_dyn_rsa_key key;
    htls_dyn_cert_material cert;
    bool ok=key.load(2048) && cert.load(cert_hex);
    if(!ok) return false;
    htls_dyn_stream_link link;
    htls_dyn_stream_endpoint client_endpoint;
    htls_dyn_stream_endpoint server_endpoint;
    htls_tls_config_t client_config,server_config;
    htls_context_t *client=NULL,*server=NULL;
    bool created=htls_dyn_create_pair(cert.der.data(),cert.der.size(),&key,min_version,max_version,suite,HTLS_VERIFY_PEER,
                                      link,client_endpoint,server_endpoint,client_config,server_config,&client,&server);
    if(!created)
    {
        printf("htls dynamic rsa: pss tls %s create failed\r\n",name);
        return false;
    }
    if(server_override)
    {
        htls_internal_test_force_tls13_pss_parameters(server,hash_override,mgf_override,salt_override,salt_override_set);
    }
    if(force_server_scheme!=0)
    {
        htls_internal_test_force_signature_algorithm(server,force_server_scheme);
    }
    if(capture_salt_check)
    {
        htls_dyn_cv_content.clear();
        htls_dyn_cv_signature.clear();
        htls_dyn_cv_count=0;
        htls_internal_test_set_tls13_certificate_verify_capture(NULL,htls_dyn_cv_capture);
    }
    htls_dyn_pair_result result;
    bool run_ok=htls_dyn_run_pair(client,server,expect_success,result);
    ok=run_ok;
    if(expect_success)
    {
        ok=ok && result.client_connected && result.server_connected && result.data_ok;
    }
    else
    {
        ok=ok && !result.client_connected && !result.server_connected
           && (result.client_failed || result.server_failed)
           && ((result.client_failed && (result.client_error!=HTLS_ERROR_NONE))
               || (result.server_failed && (result.server_error!=HTLS_ERROR_NONE)));
    }
    if(expect_success && capture_salt_check)
    {
        ok=ok && (htls_dyn_cv_count>0);
        if(htls_dyn_cv_count>0)
        {
            hpss_dynamic_key_t public_key;
            memset(&public_key,0,sizeof(public_key));
            public_key.n=key.n.data(); public_key.n_length=key.n.size();
            public_key.e=key.e.data(); public_key.e_length=key.e.size();
            hpss_dynamic_context_t *ctx=hpss_dynamic_context_create(key.n.size());
            ok=ok && (ctx!=NULL);
            if(ctx!=NULL)
            {
                bool salt32=hpss_dynamic_verify_with_salt_length_ex(ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,
                                                                    htls_dyn_cv_content.data(),htls_dyn_cv_content.size(),
                                                                    &public_key,htls_dyn_cv_signature.data(),htls_dyn_cv_signature.size(),32);
                bool salt20=hpss_dynamic_verify_with_salt_length_ex(ctx,HPSS_HASH_SHA256,HPSS_HASH_SHA256,
                                                                    htls_dyn_cv_content.data(),htls_dyn_cv_content.size(),
                                                                    &public_key,htls_dyn_cv_signature.data(),htls_dyn_cv_signature.size(),20);
                ok=ok && salt32 && !salt20;
                hpss_dynamic_context_destroy(ctx);
            }
        }
        htls_internal_test_set_tls13_certificate_verify_capture(NULL,NULL);
    }
    printf("htls dynamic rsa: pss tls %s %s\r\n",name,ok?"ok":"failed");
    htls_context_free(client);
    htls_context_free(server);
    return ok;
}

static bool htls_dyn_pss_tls_tests()
{
    bool ok=true;
    const uint16_t suite13=HTLS_CIPHER_AES_128_GCM_SHA256;
    const uint16_t suite12=HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256;
    ok=ok && htls_dyn_pss_tls_case("tls1.3-salt0",hx509_dyn_certpss_salt0,HTLS_VERSION_TLS13,HTLS_VERSION_TLS13,&suite13,
                                   true,false,0,0,-1,false,0,true);
    ok=ok && htls_dyn_pss_tls_case("tls1.3-salt20",hx509_dyn_certpss_salt20,HTLS_VERSION_TLS13,HTLS_VERSION_TLS13,&suite13,
                                   true,false,0,0,-1,false,0,true);
    ok=ok && htls_dyn_pss_tls_case("tls1.3-salt32",hx509_dyn_certpss_salt32,HTLS_VERSION_TLS13,HTLS_VERSION_TLS13,&suite13,
                                   true,false,0,0,-1,false,0,true);
    ok=ok && htls_dyn_pss_tls_case("tls1.3-salt127",hx509_dyn_certpss_salt127,HTLS_VERSION_TLS13,HTLS_VERSION_TLS13,&suite13,
                                   true,false,0,0,-1,false,0,true);
    ok=ok && htls_dyn_pss_tls_case("tls1.3-sha384",hx509_dyn_certpss_sha384,HTLS_VERSION_TLS13,HTLS_VERSION_TLS13,&suite13,
                                   true,false,0,0,-1,false,0,false);
    ok=ok && htls_dyn_pss_tls_case("tls1.2-salt20",hx509_dyn_certpss_salt20,HTLS_VERSION_TLS12,HTLS_VERSION_TLS12,&suite12,
                                   true,false,0,0,-1,false,0,false);
    ok=ok && htls_dyn_pss_tls_case("tls1.3-bad-salt-verify",hx509_dyn_certpss_salt20,HTLS_VERSION_TLS13,HTLS_VERSION_TLS13,&suite13,
                                   false,true,0,0,20,true,0,false);
    ok=ok && htls_dyn_pss_tls_case("tls1.3-mgf-mismatch-verify",hx509_dyn_certpss_mgf_mismatch,HTLS_VERSION_TLS13,HTLS_VERSION_TLS13,&suite13,
                                   false,true,0,HPSS_HASH_SHA384,-1,false,0,false);
    ok=ok && htls_dyn_pss_tls_case("tls1.3-hash-mismatch-build",hx509_dyn_certpss_sha384,HTLS_VERSION_TLS13,HTLS_VERSION_TLS13,&suite13,
                                   false,false,0,0,-1,false,HTLS_SIGNATURE_ALGORITHM_RSA_PSS_PSS_SHA256,false);
    ok=ok && htls_dyn_pss_tls_case("tls1.3-mgf-mismatch-build",hx509_dyn_certpss_mgf_mismatch,HTLS_VERSION_TLS13,HTLS_VERSION_TLS13,&suite13,
                                   false,false,0,0,-1,false,0,false);
    return ok;
}

static bool htls_dyn_huge_cert_handshake_tests()
{
    bool ok=true;
    htls_dyn_rsa_key key;
    ok=ok && key.load(1024);
    const uint16_t suite=HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256;
    const char *certs[2]={hx509_dyn_cert_huge_mod,hx509_dyn_cert_huge_exp};
    const char *names[2]={"huge-modulus","huge-exponent"};
    for(size_t index=0; ok && index<2; index++)
    {
        std::vector<uint8_t> cert_der;
        ok=ok && htls_dyn_hex(certs[index],cert_der);
        if(!ok) break;
        htls_dyn_stream_link link;
        htls_dyn_stream_endpoint client_endpoint;
        htls_dyn_stream_endpoint server_endpoint;
        htls_tls_config_t client_config,server_config;
        htls_context_t *client=NULL,*server=NULL;
        htls_internal_test_rsa_modpow_reset();
        auto start=std::chrono::steady_clock::now();
        bool created=htls_dyn_create_pair(cert_der.data(),cert_der.size(),&key,
                                          HTLS_VERSION_TLS12,HTLS_VERSION_TLS12,&suite,HTLS_VERIFY_NONE,
                                          link,client_endpoint,server_endpoint,client_config,server_config,&client,&server);
        htls_dyn_pair_result result;
        bool run_ok=created && htls_dyn_run_pair(client,server,false,result);
        auto end=std::chrono::steady_clock::now();
        double elapsed_ms=std::chrono::duration<double,std::milli>(end-start).count();
        bool case_ok=run_ok && !result.client_connected && !result.server_connected
                     && result.client_failed && (result.client_error==HTLS_ERROR_BAD_CERTIFICATE)
                     && (htls_internal_test_rsa_modpow_count()==0) && (elapsed_ms<200.0);
        if(client!=NULL) htls_context_free(client);
        if(server!=NULL) htls_context_free(server);
        printf("htls dynamic rsa: handshake %s reject %s\r\n",names[index],case_ok?"ok":"failed");
        ok=ok && case_ok;
    }
    return ok;
}

static bool htls_dyn_config_negative_tests()
{
    htls_dyn_rsa_key key;
    htls_dyn_cert_material cert;
    bool ok=key.load(1024) && cert.load(hx509_dyn_cert1024);
    if(!ok) return false;
    htls_dyn_stream_link link;
    htls_dyn_stream_endpoint endpoint={&link,true};
    const uint16_t suite=HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256;
    htls_tls_config_t config;
    htls_tls_config_init(&config,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
    htls_tls_config_set_io(&config,htls_dyn_stream_read,htls_dyn_stream_write,&endpoint);
    config.certificate=cert.der.data();
    config.certificate_length=cert.der.size();
    htls_dyn_config_set_rsa(&config,&key);
    ok=ok && htls_tls_config_check(&config);
    {
        std::vector<uint8_t> oversized_d=key.d;
        oversized_d.push_back(0x01);
        config.rsa_d=oversized_d.data();
        config.rsa_d_length=oversized_d.size();
        ok=ok && !htls_tls_config_check(&config) && (htls_context_create(&config)==NULL);
        config.rsa_d=key.d.data();
        config.rsa_d_length=key.d.size();
    }
    {
        std::vector<uint8_t> oversized_p=key.p;
        oversized_p.push_back(0x01);
        config.rsa_p=oversized_p.data();
        config.rsa_p_length=oversized_p.size();
        ok=ok && !htls_tls_config_check(&config) && (htls_context_create(&config)==NULL);
        config.rsa_p=key.p.data();
        config.rsa_p_length=key.p.size();
    }
    {
        std::vector<uint8_t> bad_p=key.p;
        bad_p[bad_p.size()-1]^=0x01;
        config.rsa_p=bad_p.data();
        ok=ok && !htls_tls_config_check(&config) && (htls_context_create(&config)==NULL);
        config.rsa_p=key.p.data();
    }
    {
        /* 证书/私钥不匹配且无CRT时由签名阶段拒绝,配置本身允许;用错误证书做验证失败路径。 */
        htls_dyn_cert_material wrong_cert;
        ok=ok && wrong_cert.load(hx509_dyn_cert2048);
        htls_dyn_stream_endpoint client_endpoint={&link,false};
        htls_tls_config_t client_config;
        htls_tls_config_init(&client_config,HTLS_ROLE_CLIENT,HTLS_TLS_PROFILE_DEFAULT);
        htls_tls_config_set_io(&client_config,htls_dyn_stream_read,htls_dyn_stream_write,&client_endpoint);
        client_config.trust_anchor=wrong_cert.der.data();
        client_config.trust_anchor_length=wrong_cert.der.size();
        client_config.server_name="localhost";
        client_config.verify_mode=HTLS_VERIFY_PEER;
        client_config.cipher_suites=&suite;
        client_config.cipher_suite_count=1;
        client_config.min_version=HTLS_VERSION_TLS12;
        client_config.max_version=HTLS_VERSION_TLS12;
        config.cipher_suites=&suite;
        config.cipher_suite_count=1;
        config.min_version=HTLS_VERSION_TLS12;
        config.max_version=HTLS_VERSION_TLS12;
        htls_context_t *client=htls_context_create(&client_config);
        htls_context_t *server=htls_context_create(&config);
        ok=ok && (client!=NULL) && (server!=NULL);
        if(ok)
        {
            htls_dyn_pair_result result;
            bool run_ok=htls_dyn_run_pair(client,server,false,result);
            /* 握手必须明确报错(非循环耗尽),且两端均未连接。 */
            ok=run_ok && !result.client_connected && !result.server_connected
               && (result.client_failed || result.server_failed)
               && ((result.client_failed && (result.client_error!=HTLS_ERROR_NONE))
                   || (result.server_failed && (result.server_error!=HTLS_ERROR_NONE)));
        }
        if(client!=NULL) htls_context_free(client);
        if(server!=NULL) htls_context_free(server);
    }
    {
        /* 前导0配置允许创建上下文。 */
        htls_dyn_rsa_key lzkey=key;
        lzkey.n=htls_dyn_prefix_zero(key.n);
        lzkey.d=htls_dyn_prefix_zero(key.d);
        lzkey.p=htls_dyn_prefix_zero(key.p);
        lzkey.e=htls_dyn_prefix_zero(key.e);
        htls_tls_config_t lzconfig;
        htls_tls_config_init(&lzconfig,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
        htls_tls_config_set_io(&lzconfig,htls_dyn_stream_read,htls_dyn_stream_write,&endpoint);
        lzconfig.certificate=cert.der.data();
        lzconfig.certificate_length=cert.der.size();
        htls_dyn_config_set_rsa(&lzconfig,&lzkey);
        ok=ok && htls_tls_config_check(&lzconfig);
        htls_context_t *lzcontext=htls_tls_config_check(&lzconfig)?htls_context_create(&lzconfig):NULL;
        ok=ok && (lzcontext!=NULL);
        if(lzcontext!=NULL) htls_context_free(lzcontext);
    }
    {
        /* 非空全零字段必须拒绝。 */
        std::vector<uint8_t> zero_d(key.d.size(),0);
        config.rsa_d=zero_d.data();
        config.rsa_d_length=zero_d.size();
        ok=ok && !htls_tls_config_check(&config) && (htls_context_create(&config)==NULL);
        config.rsa_d=key.d.data();
        config.rsa_d_length=key.d.size();
        std::vector<uint8_t> zero_p(key.p.size(),0);
        config.rsa_p=zero_p.data();
        config.rsa_p_length=zero_p.size();
        ok=ok && !htls_tls_config_check(&config) && (htls_context_create(&config)==NULL);
        config.rsa_p=key.p.data();
        config.rsa_p_length=key.p.size();
        std::vector<uint8_t> zero_e(key.e.size(),0);
        config.rsa_e=zero_e.data();
        config.rsa_e_length=zero_e.size();
        ok=ok && !htls_tls_config_check(&config) && (htls_context_create(&config)==NULL);
        config.rsa_e=key.e.data();
        config.rsa_e_length=key.e.size();
    }
    {
        /* 模数真实位长最小512位。 */
        htls_dyn_rsa_key short_key=key;
        std::vector<uint8_t> n512(64,0);
        n512[0]=0x80;
        n512[63]=0x01;
        std::vector<uint8_t> d512(64,0);
        d512[63]=0x01;
        short_key.n=n512;
        short_key.d=d512;
        short_key.p.clear(); short_key.q.clear(); short_key.dp.clear(); short_key.dq.clear(); short_key.qinv.clear();
        htls_tls_config_t minconfig;
        htls_tls_config_init(&minconfig,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
        htls_tls_config_set_io(&minconfig,htls_dyn_stream_read,htls_dyn_stream_write,&endpoint);
        minconfig.certificate=cert.der.data();
        minconfig.certificate_length=cert.der.size();
        htls_dyn_config_set_rsa(&minconfig,&short_key);
        ok=ok && htls_tls_config_check(&minconfig);
        std::vector<uint8_t> n511(64,0);
        n511[0]=0x40;
        n511[63]=0x01;
        short_key.n=n511;
        htls_dyn_config_set_rsa(&minconfig,&short_key);
        ok=ok && !htls_tls_config_check(&minconfig) && (htls_context_create(&minconfig)==NULL);
    }
    {
        /* 超大模数/指数配置必须立即拒绝。 */
        std::vector<uint8_t> huge_n(2049,0);
        huge_n[0]=0x01;
        huge_n[2048]=0x01;
        htls_dyn_rsa_key no_crt=key;
        no_crt.n=huge_n;
        no_crt.p.clear(); no_crt.q.clear(); no_crt.dp.clear(); no_crt.dq.clear(); no_crt.qinv.clear();
        htls_tls_config_t hugeconfig;
        htls_tls_config_init(&hugeconfig,HTLS_ROLE_SERVER,HTLS_TLS_PROFILE_DEFAULT);
        htls_tls_config_set_io(&hugeconfig,htls_dyn_stream_read,htls_dyn_stream_write,&endpoint);
        hugeconfig.certificate=cert.der.data();
        hugeconfig.certificate_length=cert.der.size();
        htls_dyn_config_set_rsa(&hugeconfig,&no_crt);
        auto start=std::chrono::steady_clock::now();
        bool rejected=!htls_tls_config_check(&hugeconfig) && (htls_context_create(&hugeconfig)==NULL);
        htls_dyn_rsa_key huge_e_key=key;
        std::vector<uint8_t> huge_e(256,0);
        huge_e[0]=0x80;
        huge_e[255]=0x01;
        huge_e_key.e=huge_e;
        htls_dyn_config_set_rsa(&hugeconfig,&huge_e_key);
        rejected=rejected && !htls_tls_config_check(&hugeconfig) && (htls_context_create(&hugeconfig)==NULL);
        auto end=std::chrono::steady_clock::now();
        double elapsed_ms=std::chrono::duration<double,std::milli>(end-start).count();
        ok=ok && rejected && (elapsed_ms<200.0);
    }
    printf("htls dynamic rsa: config/failure cleanup %s\r\n",ok?"ok":"failed");
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    auto total_start=std::chrono::steady_clock::now();
    ok=ok && htls_dyn_sign_cert_verify("rsa-1024-pkcs1",hx509_dyn_cert1024,false,128);
    ok=ok && htls_dyn_sign_cert_verify("rsa-2048-pkcs1",hx509_dyn_cert2048,false,256);
    ok=ok && htls_dyn_sign_cert_verify("rsa-2048-pss",hx509_dyn_certpss2048,true,256);
    ok=ok && htls_dyn_sign_cert_verify("rsa-3072-pkcs1",hx509_dyn_cert3072,false,384);
    ok=ok && htls_dyn_sign_cert_verify("rsa-4096-pkcs1",hx509_dyn_cert4096,false,512);
    ok=ok && htls_dyn_sign_cert_verify("rsa-4096-pss",hx509_dyn_certpss4096,true,512);
    ok=ok && htls_dyn_sign_cert_verify("rsa-6144-pkcs1",hx509_dyn_cert6144,false,768);
    ok=ok && htls_dyn_sign_cert_verify("rsa-6144-pss",hx509_dyn_certpss6144,true,768);
    ok=ok && htls_dyn_sign_cert_verify("rsa-8192-pkcs1",hx509_dyn_cert8192,false,1024);
    ok=ok && htls_dyn_sign_cert_verify("rsa-8192-pss",hx509_dyn_certpss8192,true,1024);

    const uint8_t premaster[48]={
        0x03,0x03,0xaa,0xbb,0xcc,0xdd,0xee,0xff,0x10,0x20,0x30,0x40,0x50,0x60,0x70,0x80,
        0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,0x0a,0x0b,0x0c,0x0d,0x0e,0x0f,0x10,
        0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19,0x1a,0x1b,0x1c,0x1d,0x1e,0x1f,0x20
    };
    std::vector<uint8_t> cipher_4096,cipher_6144,cipher_8192;
    ok=ok && htls_dyn_rsa_public_encrypt_cert("rsa-4096",hx509_dyn_cert4096,512,premaster,cipher_4096);
    ok=ok && htls_dyn_rsa_public_encrypt_cert("rsa-6144",hx509_dyn_cert6144,768,premaster,cipher_6144);
    ok=ok && htls_dyn_rsa_public_encrypt_cert("rsa-8192",hx509_dyn_cert8192,1024,premaster,cipher_8192);

    ok=ok && htls_dyn_rsa_sign_tests();
    ok=ok && htls_dyn_rsa_premaster_tests();

    ok=ok && htls_dyn_tls_handshake("tls1.2-ecdhe-rsa",HTLS_VERSION_TLS12,HTLS_VERSION_TLS12,
                                    HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256,false,true);
    ok=ok && htls_dyn_tls_handshake("tls1.2-rsa-key-exchange",HTLS_VERSION_TLS12,HTLS_VERSION_TLS12,
                                    HTLS_CIPHER_RSA_AES128_GCM_SHA256,false,true);
    ok=ok && htls_dyn_tls_handshake("tls1.2-mtls",HTLS_VERSION_TLS12,HTLS_VERSION_TLS12,
                                    HTLS_CIPHER_ECDHE_RSA_AES128_GCM_SHA256,true,true);
    ok=ok && htls_dyn_tls_handshake("tls1.3",HTLS_VERSION_TLS13,HTLS_VERSION_TLS13,
                                    HTLS_CIPHER_AES_128_GCM_SHA256,false,true);
    ok=ok && htls_dyn_tls_handshake("tls1.3-mtls",HTLS_VERSION_TLS13,HTLS_VERSION_TLS13,
                                    HTLS_CIPHER_AES_128_GCM_SHA256,true,true);
    ok=ok && htls_dyn_dtls_handshake();
    ok=ok && htls_dyn_config_negative_tests();
    ok=ok && htls_dyn_leading_zero_tests();
    ok=ok && htls_dyn_pss_rsa_suite_cleanup_test();
    ok=ok && htls_dyn_credentials_zero_tests();
    ok=ok && htls_dyn_rsa_policy_tests();
    ok=ok && htls_dyn_pss_tls_tests();
    ok=ok && htls_dyn_huge_cert_handshake_tests();

    auto total_end=std::chrono::steady_clock::now();
    double total_ms=std::chrono::duration<double,std::milli>(total_end-total_start).count();
    printf("htls dynamic rsa: %s (%.1f ms)\r\n",ok?"ok":"failed",total_ms);
    return ok?0:1;
}
