/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hbox.h"

static bool hdsa_test_hex(const char *hex,uint8_t *value,size_t value_length)
{
    if(strlen(hex) != value_length*2)
    {
        return false;
    }
    for(size_t i=0; i<value_length; i++)
    {
        unsigned int byte=0;
        if(sscanf(&hex[i*2],"%02x",&byte)!=1)
        {
            return false;
        }
        value[i]=(uint8_t)byte;
    }
    return true;
}

static const char hdsa_test_p[]="f67b6b95561a7c540142d5cb087d7fba3c0db33904e475129631a558d9e2347303cb11df8d8515ebcdb09f355f45591ea65be3ec568a38847496738b50a3369bbcc1eae7604b018538bef6febc3363137c429b4aa31c437cdcee99685a204e32ed026d119723079d7dcc77181ce13e5b555716fc220282a1272f929ea578bbd64ffa7a8378ac2988f7bb007f8a67bac94392c6e440ee7c35eec2b835933412c482e6e930e11d0a7381feb0cc93970d13c7b2b330de6d7290ca99963b4cbe5db6121556e8a95d09ec91658f4f318ea28dc5551b0baf8f4abc9de004ee870ccede3b5a3098cfef16a8d7ba6f1fcfed977306c6f0c0947a5358b27418c7868eb85b";
static const char hdsa_test_q[]="c505414cda99bb4c897f5d1ce23ee295a32f0dd0cedd5e98e1bd8777";
static const char hdsa_test_g[]="4fdba16907fa6ed9f8f86a9702795af99d61ff9e424c2b02bf2f005450b8d33d535d5670016884145c2c7bc5344f5ffa2de55d90f030bc4621424b80ecfa72fe673c37817dd08dfd016797dda117f9b0422bb2784888ea84870ced25e0e00c7a7a912413e3269832533969a6b0139c92c5439fd14d8ead71a1039025be89af2fa63278ab3d32497c7a709f8509b77e1a49e879ed9a84d35a2fb4826205ef2515a34d956e83679f1f9ad86fd36f33d08a8dd19c8bb8e064abedc8aa75fd0c23edf59dcb2188e8635de7f0b1254a62e2e34cb48163b42b94f0201e048de43c1364864d66bd61d8359483032a0f9b3c551295c980735396de2c054c489341444333";
static const char hdsa_test_y[]="54fe0e53890c4ebc23a63afaf7e16060224a48ed1603981cd13a1486b194c8258f5be7c8ab5006e9e1360a73656f5c55f347a3f9ee42f6fc502071f0b1edfc544da9cb95faa8d24d9153443a48737f6ab314ce5fecad3893dfe9269a49cfd71cee2cb9ffdfe6f90fa7c79373c923d67784ab4b37146d5d203715f45ff33a3e5ca2b45ebab49c606a4110f77e224e190f21645d0ae7672420ea8e5c9c21cf9afff0a65d5c65ac6189822f3bd9c44ecb3d1ce84ee0b47acb0ed6c60404d258e560abf6fc7b8c519bbdd3e18c5868a98ba604e7c1bb4e38504fad3422c5531c278cbc591eedc5681312eb4f9e79ae8681d71521c45d9cacb43d500ed517e7aa1f65";
static const char hdsa_test_x[]="b607b46a908be7b63367c455f5ac49ff17bbe05d27e862006d394b0a";

int hdsa_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    static hdsa_context_t ctx;
    static const uint8_t message[]= {'a','b','c'};
    hdsa_key_t key;
    memset(&key,0,sizeof(key));
    size_t p_length=strlen(hdsa_test_p)/2;
    size_t q_length=strlen(hdsa_test_q)/2;
    size_t g_length=strlen(hdsa_test_g)/2;
    size_t y_length=strlen(hdsa_test_y)/2;
    size_t x_length=strlen(hdsa_test_x)/2;
    if(!hdsa_test_hex(hdsa_test_p,key.p,p_length)
            || !hdsa_test_hex(hdsa_test_q,key.q,q_length)
            || !hdsa_test_hex(hdsa_test_g,key.g,g_length)
            || !hdsa_test_hex(hdsa_test_y,key.y,y_length)
            || !hdsa_test_hex(hdsa_test_x,key.x,x_length))
    {
        printf("hcrypto dsa: key load failed!\r\n");
        return 1;
    }
    key.p_length=p_length;
    key.q_length=q_length;
    key.g_length=g_length;
    key.y_length=y_length;
    key.x_length=x_length;

    {
        printf("hcrypto dsa: verify openssl signature start!\r\n");
        uint8_t signature[HDSA_SIGNATURE_SIZE];
        const char *r="036d7606918f620aa99e49c7cc3e904b50b14aedf3f0e26dc3fa2bae";
        const char *s="1c4d8639125f884b4e5e88faa42774af06ee3f3ab807aa2316cbb371";
        if(!hdsa_test_hex(r,signature,q_length) || !hdsa_test_hex(s,&signature[q_length],q_length))
        {
            printf("hcrypto dsa: signature load failed!\r\n");
            ok=false;
        }
        else if(!hdsa_verify_message(&ctx,HDSA_HASH_SHA256,&key,message,sizeof(message),signature,q_length*2))
        {
            printf("hcrypto dsa: verify openssl signature failed!\r\n");
            ok=false;
        }
        else if(hdsa_verify_message(&ctx,HDSA_HASH_SHA256,&key,(const uint8_t *)"abd",3,signature,q_length*2))
        {
            printf("hcrypto dsa: verify changed message should fail!\r\n");
            ok=false;
        }
        else
        {
            printf("hcrypto dsa: verify openssl signature ok!\r\n");
        }
    }
    {
        printf("hcrypto dsa: sign/verify start!\r\n");
        uint8_t signature[HDSA_SIGNATURE_SIZE];
        uint8_t der[128];
        uint8_t raw[HDSA_SIGNATURE_SIZE];
        size_t signature_length=0;
        size_t der_length=sizeof(der);
        size_t raw_length=q_length*2;
        if(!hdsa_sign_message(&ctx,HDSA_HASH_SHA256,&key,message,sizeof(message),signature,&signature_length))
        {
            printf("hcrypto dsa: sign failed!\r\n");
            ok=false;
        }
        else if(!hdsa_verify_message(&ctx,HDSA_HASH_SHA256,&key,message,sizeof(message),signature,signature_length))
        {
            printf("hcrypto dsa: verify own signature failed!\r\n");
            ok=false;
        }
        else if(hdsa_verify_message(&ctx,HDSA_HASH_SHA256,&key,(const uint8_t *)"abd",3,signature,signature_length))
        {
            printf("hcrypto dsa: verify own signature changed message should fail!\r\n");
            ok=false;
        }
        else if(!hdsa_signature_to_der(signature,signature_length,der,&der_length))
        {
            printf("hcrypto dsa: signature to der failed!\r\n");
            ok=false;
        }
        else if(!hdsa_signature_from_der(der,der_length,raw,&raw_length))
        {
            printf("hcrypto dsa: signature from der failed!\r\n");
            ok=false;
        }
        else if(raw_length!=signature_length || memcmp(raw,signature,signature_length)!=0)
        {
            printf("hcrypto dsa: der roundtrip failed!\r\n");
            ok=false;
        }
        else
        {
            printf("hcrypto dsa: sign/verify ok!\r\n");
        }
    }
    {
        printf("hcrypto dsa: private key boundary start!\r\n");
        uint8_t signature[HDSA_SIGNATURE_SIZE];
        size_t signature_length=0;
        uint8_t saved_x[HDSA_MAX_Q_BYTES];
        memcpy(saved_x,key.x,sizeof(saved_x));
        memset(key.x,0,key.x_length);
        bool zero_rejected=(hdsa_sign_message(&ctx,HDSA_HASH_SHA256,&key,message,sizeof(message),signature,&signature_length)==0);
        memcpy(key.x,key.q,key.q_length);
        signature_length=0;
        bool q_rejected=(hdsa_sign_message(&ctx,HDSA_HASH_SHA256,&key,message,sizeof(message),signature,&signature_length)==0);
        memset(key.x,0xFF,key.x_length);
        signature_length=0;
        bool large_rejected=(hdsa_sign_message(&ctx,HDSA_HASH_SHA256,&key,message,sizeof(message),signature,&signature_length)==0);
        memcpy(key.x,saved_x,sizeof(saved_x));
        bool pass=zero_rejected && q_rejected && large_rejected;
        printf("hcrypto dsa: private key boundary %s!\r\n",pass?"ok":"failed");
        ok=ok && pass;
    }
    {
        printf("hcrypto dsa: der trailing data start!\r\n");
        uint8_t signature[HDSA_SIGNATURE_SIZE];
        uint8_t der[160];
        uint8_t raw[HDSA_SIGNATURE_SIZE];
        size_t signature_length=0;
        size_t der_length=sizeof(der);
        bool pass=hdsa_sign_message(&ctx,HDSA_HASH_SHA256,&key,message,sizeof(message),signature,&signature_length)
                  && hdsa_signature_to_der(signature,signature_length,der,&der_length);
        if(pass)
        {
            size_t raw_length=q_length*2;
            der[der_length]=0x00;
            pass=!hdsa_signature_from_der(der,der_length+1,raw,&raw_length);
            raw_length=q_length*2;
            pass=pass && hdsa_signature_from_der(der,der_length,raw,&raw_length)
                 && (raw_length==signature_length)
                 && (memcmp(raw,signature,signature_length)==0);
        }
        printf("hcrypto dsa: der trailing data %s!\r\n",pass?"ok":"failed");
        ok=ok && pass;
    }
    {
        printf("hcrypto dsa: signature capacity start!\r\n");
        uint8_t signature[HDSA_SIGNATURE_SIZE];
        size_t signature_length=sizeof(signature);
        bool pass=hdsa_sign_message_ex(&ctx,HDSA_HASH_SHA256,&key,message,sizeof(message),signature,&signature_length)
                  && (signature_length==q_length*2);
        size_t tiny_length=(q_length*2)-1;
        uint8_t tiny[HDSA_SIGNATURE_SIZE];
        bool tiny_rejected=!hdsa_sign_message_ex(&ctx,HDSA_HASH_SHA256,&key,message,sizeof(message),tiny,&tiny_length)
                            && (tiny_length==0);
        size_t digest_length=32;
        uint8_t digest[32];
        memset(digest,0x5A,sizeof(digest));
        signature_length=q_length*2;
        bool exact_ok=hdsa_sign_ex(&ctx,&key,digest,digest_length,signature,&signature_length)
                      && (signature_length==q_length*2);
        size_t limited_capacities[]={0,1,(q_length*2)-1};
        bool limited_ok=true;
        for(size_t ci=0; ci<sizeof(limited_capacities)/sizeof(limited_capacities[0]); ci++)
        {
            size_t capacity=limited_capacities[ci];
            uint8_t guarded[HDSA_SIGNATURE_SIZE+16];
            memset(guarded,0xAA,sizeof(guarded));
            size_t guarded_length=capacity;
            bool guarded_rejected=!hdsa_sign_ex(&ctx,&key,digest,digest_length,guarded,&guarded_length)
                                  && (guarded_length==0);
            for(size_t i=0; guarded_rejected && (i<capacity); i++)
            {
                if(guarded[i]!=0)
                {
                    guarded_rejected=false;
                }
            }
            for(size_t i=capacity; guarded_rejected && (i<sizeof(guarded)); i++)
            {
                if(guarded[i]!=0xAA)
                {
                    guarded_rejected=false;
                }
            }
            memset(guarded,0xAA,sizeof(guarded));
            guarded_length=capacity;
            bool message_rejected=!hdsa_sign_message_ex(&ctx,HDSA_HASH_SHA256,&key,message,sizeof(message),guarded,&guarded_length)
                                  && (guarded_length==0);
            for(size_t i=0; message_rejected && (i<capacity); i++)
            {
                if(guarded[i]!=0)
                {
                    message_rejected=false;
                }
            }
            for(size_t i=capacity; message_rejected && (i<sizeof(guarded)); i++)
            {
                if(guarded[i]!=0xAA)
                {
                    message_rejected=false;
                }
            }
            size_t heap_size=(capacity==0)?1:capacity;
            uint8_t *exact=(uint8_t *)hmalloc(heap_size);
            bool heap_rejected=(exact!=NULL);
            if(exact!=NULL)
            {
                memset(exact,0xAA,heap_size);
                size_t exact_length=capacity;
                heap_rejected=!hdsa_sign_ex(&ctx,&key,digest,digest_length,exact,&exact_length)
                              && (exact_length==0)
                              && ((capacity!=0) || (exact[0]==0xAA));
                hfree(exact);
            }
            limited_ok=limited_ok && guarded_rejected && message_rejected && heap_rejected;
        }
        pass=pass && tiny_rejected && exact_ok && limited_ok;
        printf("hcrypto dsa: signature capacity %s!\r\n",pass?"ok":"failed");
        ok=ok && pass;
    }
    {
        printf("hcrypto dsa: digest boundary start!\r\n");
        uint8_t empty[1]={0};
        uint8_t digest64[HDSA_MAX_DIGEST_BYTES];
        memset(digest64,0x5A,sizeof(digest64));
        uint8_t signature[HDSA_SIGNATURE_SIZE];
        size_t signature_length=sizeof(signature);
        memset(signature,0xAA,sizeof(signature));
        bool empty_sign_rejected=!hdsa_sign(&ctx,&key,empty,0,signature,&signature_length)
                                 && (signature_length==0);
        bool empty_sig_clean=true;
        for(size_t i=0; i<q_length*2; i++)
        {
            if(signature[i]!=0)
            {
                empty_sig_clean=false;
            }
        }
        signature_length=sizeof(signature);
        memset(signature,0xAA,sizeof(signature));
        bool empty_sign_ex_rejected=!hdsa_sign_ex(&ctx,&key,empty,0,signature,&signature_length)
                                    && (signature_length==0);
        uint8_t large_digest[HDSA_MAX_DIGEST_BYTES+1];
        memset(large_digest,0x33,sizeof(large_digest));
        signature_length=sizeof(signature);
        bool large_sign_rejected=!hdsa_sign_ex(&ctx,&key,large_digest,sizeof(large_digest),signature,&signature_length)
                                 && (signature_length==0);
        signature_length=sizeof(signature);
        bool max_digest_ok=hdsa_sign_ex(&ctx,&key,digest64,sizeof(digest64),signature,&signature_length)
                           && (signature_length==q_length*2);
        bool empty_verify_rejected=max_digest_ok && !hdsa_verify(&ctx,&key,empty,0,signature,signature_length);
        bool large_verify_rejected=max_digest_ok && !hdsa_verify(&ctx,&key,large_digest,sizeof(large_digest),signature,signature_length);
        max_digest_ok=max_digest_ok && hdsa_verify(&ctx,&key,digest64,sizeof(digest64),signature,signature_length);
        bool pass=empty_sign_rejected && empty_sig_clean && empty_sign_ex_rejected
                  && empty_verify_rejected && large_sign_rejected && large_verify_rejected
                  && max_digest_ok;
        printf("hcrypto dsa: digest boundary %s!\r\n",pass?"ok":"failed");
        ok=ok && pass;
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hdsa_test(argc,argv);
}
