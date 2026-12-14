/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "hbox.h"

static bool hdh_test_hex(const char *hex,uint8_t *value,size_t value_length)
{
    if(strlen(hex)!=value_length*2)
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

static bool hdh_test_bytes(const uint8_t *value,size_t value_length,const char *hex)
{
    uint8_t expected[512];
    if(value_length>sizeof(expected) || !hdh_test_hex(hex,expected,value_length))
    {
        return false;
    }
    return memcmp(value,expected,value_length)==0;
}

static void hdh_test_sub_one(uint8_t *value,size_t length)
{
    for(size_t i=length; i>0; i--)
    {
        if(value[i-1]!=0)
        {
            value[i-1]--;
            break;
        }
        value[i-1]=0xFF;
    }
}

/* OpenSSL evppkey_dh.txt中的2048位DH参数 */
static const char hdh_test_p[]="892ae219df69419e96d2c30757a8dd2587326f6926c0986f613f8025cd81359004a79b920e195f311852783cf3d3dfccda719838a797f1f85a8066a0cfe125ab09d8f12570a7a32009d8522d121c70e460a389328d16e47f1f1dc464f3ddef47492594efa13f47b51aeaf4d93b1d105ef06c83dcf9557fedb320f55c61421f7e1127988105e7fe7dcd4a789490ee5a0a3cb31b2e84c76ffd75cf9783a0b4f1824371eac8ebad1e9c47b435a239d0dd56eb96dbc5d97777abc74fd086b5e5d8888ba3d08e421bb0b09d4d96578db07bf530612abfe837d4f77cb92d2059b8e89ff222e91977e013b4c201e6371fe58102ee37fa05b3eb134ab5b17444c993d957";
static const char hdh_test_alice_x[]="7f87cac4a9ce7f789a5c8d79ebe16f6f52172bb7fe66844be251955b87be954e7070ab191e497db5d68969e7d3781e6f5842f4722d6ba97d60ac1619060b995bbfd1b45e7587aa0b525f804bf062b64c13d14ef80a90e02a57706fe6486b47a0c3ed72c51a929a6b371a21df1c08f8601f4832b5956fda03447f03b8cd095f7e9666090092fae4526f84100e0d27fb2547ad956be1c03067beb6a6ee344626d96fa62c2699f93e29be000356503081d39cf34d3cb261353b6a10b2a39378b7c7194b2e558911b17e640bac7833d9213b7032be1f86878a7a07b3fa5b9cbbaba8326ed67a4ec51b435ed2e9f2c1fb422d4ae643f2dba2a6aabe5bf73c015168bb";
static const char hdh_test_alice_y[]="53dcadfc8476b869629eadbdecb7c4bc272fda6c4c27de44672ed5a29ecef997d2b86039c828757dff34ced1aef94b186f0c342a4627a4c3df467a5d73931768d7f38939326cd8a27a22d79d9f76d4e29ee4db9f7dc6cb4bd363875b3beee09f4b4176743559e15f74738491ff64c640721215c788e8466698edf1825f0606b1faeaee5ae160ec2949200bbd37623492c69bc9d238f5d15a701aad325f0611ff037f0eb0163c6b76cc1c09718a06562adcd8f061483e1e8e5eeffee626acb68fda5222ba3ac85c7fbb7895add363a1806cfcfd4b23c44d5da3467dbeba3ae414e37c235c2ecfdb9df5de6223f71170a2abb4b7483c673bbaa1b2d95daa229def";
static const char hdh_test_bob_x[]="4dc0eaedb07b59b14b10cb9226a43ecdb366a7e16f67a33f64efb80e035fffa49eaac944aeec4ea281cfcd02bd1ed003908be2bff905626b9857adedc985e848783d713eb0db307af5760b5e9bb7301b1921b3491e6e6eeeafbf4e80875acfac7aeff948ef45ed9bc51fd9fcf6af6c8ef5690fa5a83906282fd4cabdeef8f14b470a2cd877ca9c45ffa9f9eaa3737762c3c5bcb89d91b4893a4aba09ac8b4f8c9c4d174fc5354a10b7da9d211e7a7289f6b29388f773df2d32732ca1d2400ab366c1562ab752555113791d3404379c2a5197d3b9da10ac03e04c9a7007116f33f3594466e80df57e2e2d5dd7b9f94cacac411b17e208454672f9e3a414d95dab";
static const char hdh_test_bob_y[]="09d4aa39fdd44ca68c1effb9354fed7564db3334c11b2ad5c6abd2ac640a92169ea1f289ff90215edff48ae76d01fdc0c88cb5745b8ab7de28a64a61bf4e3c0b1b48e9b082b0c5bcc87f18ece1ed58e293da29f6cab8270a041bbc4e1cf66eb853c68a14e023d50497ab5f79895fa85b00f025d1770849c64f7326181e4bed86366f3b4763127d738a7854437ec929cef8fb9eb0fe75038c3883159327c243c2b647732ec6d65be32ed58b1dd6a4326f55dc35f90ed1dfedad7d3401a1f062a33bb8ce2c952a998428b6c38cd5bf03f404f0ff4eb3c08c4158124d25d9e371041996e4c96cb3639dc2d3237daa2586d1bf6deaa602778fd7898210ce25c07e1a";
static const char hdh_test_shared[]="28f1f890a14899b5fb600dc43ef28cdc065535bc5ee2b3e08ebb53f7ee93618f3471c0696bce289c3839ae6ced374a799c61d76cb9c60ecdc3bd75ac4ed9f060fcfa972a5ce899ff17120ce70e35d720797a62d2b3d724b9d21b9dc0f4f4ec1cbf4730d57955dc1be53210e3d10ed3e78a96914e0a201e0cc0d75744e2d8f6ed8a301bca465d4d1a518a5cda8219bdf562796842bd6a839369b5cacc77e44a9ac8475d50df6d7bddfb661241c566acd025642bc6b1bbcecb1c1e5a1429c9df552ad6a39194074b21f4e890bd79e934150850561932fee3c44ccf0e8bcd22df2f9cafad2e2f19364344fe588523a9da8545081c2118fd6b8c0e12ede6b9f5f258";

typedef struct
{
    hdh_group_t group;
    size_t bits;
    const char *hash;
} hdh_test_group_item_t;

static bool hdh_test_group_check(const hdh_test_group_item_t *item)
{
    hdh_params_t params;
    if(!hdh_get_group_params(item->group,&params))
    {
        return false;
    }
    if(params.p_length!=item->bits/8 || params.g_length!=1 || params.g[0]!=2)
    {
        return false;
    }
    if(hdh_params_bits(&params)!=item->bits || !hdh_params_is_ok(&params))
    {
        return false;
    }
    hsha2_sha256_t digest;
    if(hsha2_sha256(params.p,params.p_length,digest)!=0)
    {
        return false;
    }
    return hdh_test_bytes(digest,sizeof(digest),item->hash);
}

int hdh_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    /*
     * RFC 7919组参数。
     */
    {
        static const hdh_test_group_item_t groups[]=
        {
            {HDH_GROUP_FFDHE2048,2048,"9cd3b7f336872f46c09428d1bbc19877a4d440512cda8d1c1cf0cd6e33698966"},
            {HDH_GROUP_FFDHE3072,3072,"0eaf67db3a839156d5013494a5318a772b5697d270d721f37f092efc69ea5a17"},
            {HDH_GROUP_FFDHE4096,4096,"4648414224ac881b3d0dc59b466f96d06a558278776807797ecf1f66ff397b3e"},
            {HDH_GROUP_FFDHE6144,6144,"227ac9066b3ddd9e193670cda2388fa884f65ba0cf98b742d1fe77a6687c79c7"},
            {HDH_GROUP_FFDHE8192,8192,"770b14efaf6f049929c523113b3fa99a8d11dab1b18af3609590122075d19833"}
        };
        printf("hcrypto dh: rfc7919 groups start!\r\n");
        for(size_t i=0; i<sizeof(groups)/sizeof(groups[0]); i++)
        {
            if(!hdh_test_group_check(&groups[i]))
            {
                printf("hcrypto dh: group %zu check failed!\r\n",i);
                ok=false;
            }
        }
        hdh_params_t params;
        if(hdh_get_group_params((hdh_group_t)0,&params) || hdh_get_group_params(HDH_GROUP_FFDHE2048,NULL))
        {
            printf("hcrypto dh: invalid group should fail!\r\n");
            ok=false;
        }
        if(ok)
        {
            printf("hcrypto dh: rfc7919 groups ok!\r\n");
        }
    }

    /*
     * OpenSSL DH2048交换向量。
     */
    {
        hdh_params_t params;
        hdh_key_t alice;
        hdh_key_t bob;
        uint8_t public_key[256];
        uint8_t secret[256];
        size_t public_key_length=sizeof(public_key);
        size_t secret_length=sizeof(secret);
        memset(&params,0,sizeof(params));
        memset(&alice,0,sizeof(alice));
        memset(&bob,0,sizeof(bob));
        size_t p_length=strlen(hdh_test_p)/2;
        printf("hcrypto dh: openssl dh2048 vector start!\r\n");
        if(!hdh_test_hex(hdh_test_p,params.p,p_length))
        {
            printf("hcrypto dh: p load failed!\r\n");
            ok=false;
        }
        else
        {
            params.p_length=p_length;
            params.g[0]=2;
            params.g_length=1;

            alice.x_length=strlen(hdh_test_alice_x)/2;
            alice.y_length=strlen(hdh_test_alice_y)/2;
            bob.x_length=strlen(hdh_test_bob_x)/2;
            bob.y_length=strlen(hdh_test_bob_y)/2;
            if(!hdh_test_hex(hdh_test_alice_x,alice.x,alice.x_length)
                    || !hdh_test_hex(hdh_test_alice_y,alice.y,alice.y_length)
                    || !hdh_test_hex(hdh_test_bob_x,bob.x,bob.x_length)
                    || !hdh_test_hex(hdh_test_bob_y,bob.y,bob.y_length))
            {
                printf("hcrypto dh: key load failed!\r\n");
                ok=false;
            }
            else if(!hdh_compute_public_key(&params,alice.x,alice.x_length,public_key,&public_key_length)
                    || public_key_length!=alice.y_length
                    || memcmp(public_key,alice.y,alice.y_length)!=0)
            {
                printf("hcrypto dh: alice public key mismatch!\r\n");
                ok=false;
            }
            else
            {
                public_key_length=sizeof(public_key);
                if(!hdh_compute_public_key(&params,bob.x,bob.x_length,public_key,&public_key_length)
                        || public_key_length!=bob.y_length
                        || memcmp(public_key,bob.y,bob.y_length)!=0)
                {
                    printf("hcrypto dh: bob public key mismatch!\r\n");
                    ok=false;
                }
            }

            if(ok)
            {
                secret_length=sizeof(secret);
                if(!hdh_shared_secret_ex(&params,&alice,bob.y,bob.y_length,secret,&secret_length,false)
                        || secret_length!=sizeof(secret)
                        || !hdh_test_bytes(secret,secret_length,hdh_test_shared))
                {
                    printf("hcrypto dh: alice shared secret mismatch!\r\n");
                    ok=false;
                }
                else
                {
                    secret_length=sizeof(secret);
                    if(!hdh_shared_secret_ex(&params,&bob,alice.y,alice.y_length,secret,&secret_length,false)
                            || secret_length!=sizeof(secret)
                            || !hdh_test_bytes(secret,secret_length,hdh_test_shared))
                    {
                        printf("hcrypto dh: bob shared secret mismatch!\r\n");
                        ok=false;
                    }
                }
            }

            if(ok)
            {
                secret_length=sizeof(secret);
                if(!hdh_shared_secret_ex(&params,&alice,bob.y,bob.y_length,secret,&secret_length,true)
                        || !hdh_test_bytes(secret,secret_length,hdh_test_shared))
                {
                    printf("hcrypto dh: subgroup check shared secret mismatch!\r\n");
                    ok=false;
                }
                else
                {
                    printf("hcrypto dh: openssl dh2048 vector ok!\r\n");
                }
            }
        }
    }

    /*
     * 非法公钥与子群检查。
     */
    {
        hdh_params_t params;
        hdh_key_t alice;
        uint8_t peer[256];
        uint8_t secret[256];
        size_t secret_length=sizeof(secret);
        memset(&params,0,sizeof(params));
        memset(&alice,0,sizeof(alice));
        size_t p_length=strlen(hdh_test_p)/2;
        printf("hcrypto dh: invalid public key start!\r\n");
        if(!hdh_test_hex(hdh_test_p,params.p,p_length)
                || !hdh_test_hex(hdh_test_alice_x,alice.x,strlen(hdh_test_alice_x)/2))
        {
            printf("hcrypto dh: invalid test setup failed!\r\n");
            ok=false;
        }
        else
        {
            params.p_length=p_length;
            params.g[0]=2;
            params.g_length=1;
            alice.x_length=strlen(hdh_test_alice_x)/2;

            memset(peer,0,sizeof(peer));
            secret_length=sizeof(secret);
            if(hdh_shared_secret(&params,&alice,peer,1,secret,&secret_length))
            {
                printf("hcrypto dh: peer 0 should fail!\r\n");
                ok=false;
            }
            peer[p_length-1]=1;
            secret_length=sizeof(secret);
            if(hdh_shared_secret(&params,&alice,peer,p_length,secret,&secret_length))
            {
                printf("hcrypto dh: peer 1 should fail!\r\n");
                ok=false;
            }
            memcpy(peer,params.p,p_length);
            hdh_test_sub_one(peer,p_length);
            secret_length=sizeof(secret);
            if(hdh_shared_secret_ex(&params,&alice,peer,p_length,secret,&secret_length,false))
            {
                printf("hcrypto dh: peer p-1 should fail!\r\n");
                ok=false;
            }
            memcpy(peer,params.p,p_length);
            secret_length=sizeof(secret);
            if(hdh_shared_secret_ex(&params,&alice,peer,p_length,secret,&secret_length,false))
            {
                printf("hcrypto dh: peer p should fail!\r\n");
                ok=false;
            }
            memcpy(peer,params.p,p_length);
            hdh_test_sub_one(peer,p_length);
            hdh_test_sub_one(peer,p_length);
            secret_length=sizeof(secret);
            if(hdh_shared_secret_ex(&params,&alice,peer,p_length,secret,&secret_length,true))
            {
                printf("hcrypto dh: peer outside subgroup should fail!\r\n");
                ok=false;
            }
            secret_length=sizeof(secret);
            if(!hdh_shared_secret_ex(&params,&alice,peer,p_length,secret,&secret_length,false))
            {
                printf("hcrypto dh: peer outside subgroup without check should pass!\r\n");
                ok=false;
            }
            else
            {
                printf("hcrypto dh: invalid public key ok!\r\n");
            }
        }
    }

    /*
     * RFC 7919组密钥生成与双方交换。
     */
    {
        static const hdh_group_t groups[]={HDH_GROUP_FFDHE2048,HDH_GROUP_FFDHE3072,HDH_GROUP_FFDHE4096};
        printf("hcrypto dh: keygen/exchange start!\r\n");
        for(size_t i=0; i<sizeof(groups)/sizeof(groups[0]); i++)
        {
            hdh_params_t params;
            hdh_key_t alice;
            hdh_key_t bob;
            uint8_t public_key[HDH_MAX_KEY_BYTES];
            uint8_t alice_secret[HDH_MAX_KEY_BYTES];
            uint8_t bob_secret[HDH_MAX_KEY_BYTES];
            size_t public_key_length=sizeof(public_key);
            size_t alice_secret_length=sizeof(alice_secret);
            size_t bob_secret_length=sizeof(bob_secret);
            if(!hdh_get_group_params(groups[i],&params))
            {
                printf("hcrypto dh: group %zu params failed!\r\n",i);
                ok=false;
                continue;
            }
            if(!hdh_keygen(&params,&alice) || !hdh_keygen(&params,&bob))
            {
                printf("hcrypto dh: group %zu keygen failed!\r\n",i);
                ok=false;
                continue;
            }
            if(alice.x_length==0 || alice.y_length!=params.p_length
                    || bob.x_length==0 || bob.y_length!=params.p_length)
            {
                printf("hcrypto dh: group %zu key length failed!\r\n",i);
                ok=false;
                continue;
            }
            public_key_length=sizeof(public_key);
            if(!hdh_compute_public_key(&params,alice.x,alice.x_length,public_key,&public_key_length)
                    || public_key_length!=alice.y_length
                    || memcmp(public_key,alice.y,alice.y_length)!=0)
            {
                printf("hcrypto dh: group %zu public key recompute failed!\r\n",i);
                ok=false;
                continue;
            }
            if(!hdh_shared_secret_ex(&params,&alice,bob.y,bob.y_length,alice_secret,&alice_secret_length,false)
                    || !hdh_shared_secret_ex(&params,&bob,alice.y,alice.y_length,bob_secret,&bob_secret_length,false))
            {
                printf("hcrypto dh: group %zu exchange failed!\r\n",i);
                ok=false;
                continue;
            }
            if(alice_secret_length!=params.p_length || bob_secret_length!=params.p_length
                    || memcmp(alice_secret,bob_secret,params.p_length)!=0)
            {
                printf("hcrypto dh: group %zu secret mismatch!\r\n",i);
                ok=false;
                continue;
            }
            bool nonzero=false;
            for(size_t j=0; j<params.p_length; j++)
            {
                if(alice_secret[j]!=0)
                {
                    nonzero=true;
                    break;
                }
            }
            if(!nonzero)
            {
                printf("hcrypto dh: group %zu secret is zero!\r\n",i);
                ok=false;
            }
            if(groups[i]==HDH_GROUP_FFDHE2048)
            {
                size_t default_length=sizeof(alice_secret);
                if(!hdh_shared_secret(&params,&alice,bob.y,bob.y_length,alice_secret,&default_length)
                        || default_length!=bob_secret_length
                        || memcmp(alice_secret,bob_secret,bob_secret_length)!=0)
                {
                    printf("hcrypto dh: group %zu default subgroup check failed!\r\n",i);
                    ok=false;
                }
            }
        }
        if(ok)
        {
            printf("hcrypto dh: keygen/exchange ok!\r\n");
        }
    }

    /*
     * 参数检查与NULL/长度错误。
     */
    {
        hdh_params_t params;
        hdh_key_t key;
        uint8_t peer[256];
        uint8_t large_peer[HDH_MAX_KEY_BYTES+1];
        uint8_t secret[256];
        size_t secret_length=sizeof(secret);
        printf("hcrypto dh: parameter/NULL tests start!\r\n");
        memset(&params,0,sizeof(params));
        memset(&key,0,sizeof(key));
        memset(peer,0,sizeof(peer));
        memset(large_peer,0,sizeof(large_peer));
        if(!hdh_get_group_params(HDH_GROUP_FFDHE2048,&params))
        {
            printf("hcrypto dh: param setup failed!\r\n");
            ok=false;
        }
        else
        {
            params.g[0]=1;
            if(hdh_params_is_ok(&params))
            {
                printf("hcrypto dh: g=1 should be invalid!\r\n");
                ok=false;
            }
            params.g[0]=2;
            memcpy(params.g,params.p,params.p_length);
            params.g_length=params.p_length;
            if(hdh_params_is_ok(&params))
            {
                printf("hcrypto dh: g=p should be invalid!\r\n");
                ok=false;
            }
            if(!hdh_get_group_params(HDH_GROUP_FFDHE2048,&params))
            {
                ok=false;
            }
            params.p[params.p_length-1]&=0xFE;
            if(hdh_params_is_ok(&params))
            {
                printf("hcrypto dh: even p should be invalid!\r\n");
                ok=false;
            }
            if(!hdh_get_group_params(HDH_GROUP_FFDHE2048,&params)
                    || !hdh_keygen(&params,&key))
            {
                printf("hcrypto dh: keygen setup failed!\r\n");
                ok=false;
            }
            else
            {
                peer[0]=1;
                peer[params.p_length-1]=2;
                secret_length=sizeof(secret);
                if(hdh_shared_secret(&params,&key,NULL,0,secret,&secret_length)
                        || hdh_shared_secret(&params,&key,peer,0,secret,&secret_length)
                        || hdh_shared_secret(&params,&key,large_peer,sizeof(large_peer),secret,&secret_length))
                {
                    printf("hcrypto dh: NULL/short peer should fail!\r\n");
                    ok=false;
                }
                secret_length=params.p_length-1;
                if(hdh_shared_secret(&params,&key,peer,params.p_length,secret,&secret_length))
                {
                    printf("hcrypto dh: small secret buffer should fail!\r\n");
                    ok=false;
                }
                secret_length=sizeof(secret);
                if(hdh_shared_secret(NULL,&key,peer,params.p_length,secret,&secret_length)
                        || hdh_shared_secret(&params,NULL,peer,params.p_length,secret,&secret_length)
                        || hdh_shared_secret(&params,&key,peer,params.p_length,NULL,&secret_length)
                        || hdh_shared_secret(&params,&key,peer,params.p_length,secret,NULL)
                        || hdh_compute_public_key(&params,key.x,key.x_length,NULL,&secret_length)
                        || hdh_compute_public_key(&params,key.x,key.x_length,peer,NULL))
                {
                    printf("hcrypto dh: NULL argument should fail!\r\n");
                    ok=false;
                }
                secret_length=params.p_length-1;
                if(hdh_compute_public_key(&params,key.x,key.x_length,peer,&secret_length))
                {
                    printf("hcrypto dh: small public buffer should fail!\r\n");
                    ok=false;
                }
                if(hdh_keygen(NULL,&key) || hdh_keygen(&params,NULL))
                {
                    printf("hcrypto dh: keygen NULL should fail!\r\n");
                    ok=false;
                }
            }
        }
        if(ok)
        {
            printf("hcrypto dh: parameter/NULL tests ok!\r\n");
        }
    }

    /*
     * 参数生成输出q，并检查q阶子群。
     */
    {
        /*
         * 192位p、160位q(p=k*q+1)与q阶生成元,用于验证q阶子群检查。
         */
        static const char toy_p[]="dc13ea9916a0ee2efa8fcbb9ce411128b29c8d981557b5e5";
        static const char toy_q[]="d70f70c1786da4bba99a164cddf400eb5945dd6f";
        static const char toy_g[]="34fd4a0315103cf4a784ea4dcb3e31fd0401cd55747e773b";
        uint8_t valid_g[24];
        uint8_t valid_q[20];
        hdh_params_t params;
        bool group_ok=true;
        memset(&params,0,sizeof(params));
        memset(valid_g,0,sizeof(valid_g));
        memset(valid_q,0,sizeof(valid_q));
        group_ok=group_ok && hdh_test_hex(toy_p,params.p,24);
        group_ok=group_ok && hdh_test_hex(toy_q,params.q,20);
        group_ok=group_ok && hdh_test_hex(toy_g,valid_g,24);
        memcpy(valid_q,params.q,20);
        memcpy(params.g,valid_g,24);
        params.p_length=24;
        params.g_length=24;
        params.q_length=20;
        group_ok=group_ok && hdh_params_bits(&params)==192 && hdh_params_is_ok(&params);
        /*
         * g=p-1的阶为2,不满足g^q mod p=1。
         */
        memcpy(params.g,params.p,params.p_length);
        params.g[params.g_length-1]--;
        group_ok=group_ok && !hdh_params_is_ok(&params);
        memcpy(params.g,valid_g,24);
        /*
         * q改为合数后必须失败。
         */
        params.q[params.q_length-1]^=0x01;
        group_ok=group_ok && !hdh_params_is_ok(&params);
        memcpy(params.q,valid_q,20);
        params.q_length=0;
        group_ok=group_ok && hdh_params_is_ok(&params);
        printf("hcrypto dh: explicit q subgroup check: %s\r\n",group_ok?"ok":"failed");
        ok=group_ok && ok;
    }
    {
        hdh_params_t params;
        bool group_ok=true;
        memset(&params,0,sizeof(params));
        if(!hdh_params_generate(&params,1024))
        {
            group_ok=false;
        }
        else
        {
            group_ok=group_ok && (params.q_length==20) && (params.q_length>0);
            group_ok=group_ok && hdh_params_is_ok(&params);
            /*
             * 破坏q后必须因阶数/素数检查失败。
             */
            params.q[params.q_length-1]^=0x01;
            group_ok=group_ok && !hdh_params_is_ok(&params);
        }
        printf("hcrypto dh: generated params q check: %s\r\n",group_ok?"ok":"failed");
        ok=group_ok && ok;
    }

    /*
     * q校验与默认子群检查策略。
     */
    {
        static const char toy_p[]="dc13ea9916a0ee2efa8fcbb9ce411128b29c8d981557b5e5";
        static const char toy_q[]="d70f70c1786da4bba99a164cddf400eb5945dd6f";
        static const char toy_g[]="34fd4a0315103cf4a784ea4dcb3e31fd0401cd55747e773b";
        hdh_params_t params;
        hdh_key_t key;
        uint8_t peer[24];
        uint8_t secret[24];
        size_t secret_length=sizeof(secret);
        bool group_ok=true;
        memset(&params,0,sizeof(params));
        memset(&key,0,sizeof(key));
        memset(peer,0,sizeof(peer));
        group_ok=group_ok && hdh_test_hex(toy_p,params.p,24);
        group_ok=group_ok && hdh_test_hex(toy_q,params.q,20);
        group_ok=group_ok && hdh_test_hex(toy_g,params.g,24);
        params.p_length=24;
        params.g_length=24;
        params.q_length=20;
        key.x[0]=2;
        key.x_length=1;
        /*
         * 合法q: g在q阶子群中,peer=g应成功。
         */
        secret_length=sizeof(secret);
        group_ok=group_ok && hdh_shared_secret_ex(&params,&key,params.g,24,secret,&secret_length,true);
        /*
         * 合法q: peer=2不在q阶子群中(2^q mod p != 1),应失败。
         */
        peer[23]=2;
        secret_length=sizeof(secret);
        group_ok=group_ok && !hdh_shared_secret_ex(&params,&key,peer,24,secret,&secret_length,true);
        /*
         * 默认策略:自定义参数提供q时检查子群。
         */
        secret_length=sizeof(secret);
        group_ok=group_ok && !hdh_shared_secret(&params,&key,peer,24,secret,&secret_length);
        /*
         * 默认策略:自定义参数无q时不检查子群。
         */
        params.q_length=0;
        secret_length=sizeof(secret);
        group_ok=group_ok && hdh_shared_secret(&params,&key,peer,24,secret,&secret_length);
        params.q_length=20;
        /*
         * q全0时不得静默回退,必须失败。
         */
        memset(params.q,0,20);
        secret_length=sizeof(secret);
        group_ok=group_ok && !hdh_shared_secret_ex(&params,&key,params.g,24,secret,&secret_length,true);
        /*
         * q=p(q不小于p-1)必须失败。
         */
        memcpy(params.q,params.p,24);
        params.q_length=24;
        secret_length=sizeof(secret);
        group_ok=group_ok && !hdh_shared_secret_ex(&params,&key,params.g,24,secret,&secret_length,true);
        /*
         * q不整除p-1必须失败(q末位翻转后为偶数)。
         */
        group_ok=group_ok && hdh_test_hex(toy_q,params.q,20);
        params.q[19]^=0x01;
        params.q_length=20;
        secret_length=sizeof(secret);
        group_ok=group_ok && !hdh_shared_secret_ex(&params,&key,params.g,24,secret,&secret_length,true);
        printf("hcrypto dh: q validation/default subgroup policy: %s\r\n",group_ok?"ok":"failed");
        ok=group_ok && ok;
    }

    /*
     * RFC 7919 ffdhe6144/ffdhe8192 密钥生成、双方交换与非法公钥。
     * 8192位模幂较慢,每组的模幂次数保持最少。
     */
    {
        static const hdh_group_t groups[]={HDH_GROUP_FFDHE6144,HDH_GROUP_FFDHE8192};
        for(size_t i=0; i<sizeof(groups)/sizeof(groups[0]); i++)
        {
            hdh_params_t params;
            hdh_key_t alice;
            hdh_key_t bob;
            uint8_t peer[HDH_MAX_KEY_BYTES+1];
            uint8_t secret[HDH_MAX_KEY_BYTES];
            uint8_t bob_secret[HDH_MAX_KEY_BYTES];
            size_t secret_length=sizeof(secret);
            size_t bob_secret_length=sizeof(bob_secret);
            if(!hdh_get_group_params(groups[i],&params))
            {
                printf("hcrypto dh: group %zu params failed!\r\n",i);
                ok=false;
                continue;
            }
            clock_t start=clock();
            bool group_ok=hdh_keygen(&params,&alice) && hdh_keygen(&params,&bob);
            if(!group_ok)
            {
                printf("hcrypto dh: group %zu keygen failed!\r\n",i);
                ok=false;
                continue;
            }
            size_t expected_x_length=(groups[i]==HDH_GROUP_FFDHE8192)?50:48;
            group_ok=group_ok
                     && (alice.x_length==expected_x_length) && (bob.x_length==expected_x_length)
                     && ((alice.x[0]&0x80)!=0) && ((bob.x[0]&0x80)!=0)
                     && (alice.y_length==params.p_length) && (bob.y_length==params.p_length)
                     && hdh_shared_secret_ex(&params,&alice,bob.y,bob.y_length,secret,&secret_length,false)
                     && hdh_shared_secret_ex(&params,&bob,alice.y,alice.y_length,bob_secret,&bob_secret_length,false)
                     && (secret_length==params.p_length) && (bob_secret_length==params.p_length)
                     && (memcmp(secret,bob_secret,params.p_length)==0);
            if(!group_ok)
            {
                printf("hcrypto dh: group %zu keygen/exchange failed!\r\n",i);
                ok=false;
                continue;
            }
            bool nonzero=false;
            for(size_t j=0; j<params.p_length; j++)
            {
                if(secret[j]!=0)
                {
                    nonzero=true;
                    break;
                }
            }
            group_ok=nonzero;

            /*
             * 非法公钥: 0/1/p-1/p。
             */
            memset(peer,0,sizeof(peer));
            secret_length=sizeof(secret);
            group_ok=group_ok && !hdh_shared_secret_ex(&params,&alice,peer,1,secret,&secret_length,false);
            memset(peer,0,sizeof(peer));
            peer[params.p_length-1]=1;
            secret_length=sizeof(secret);
            group_ok=group_ok && !hdh_shared_secret_ex(&params,&alice,peer,params.p_length,secret,&secret_length,false);
            memcpy(peer,params.p,params.p_length);
            hdh_test_sub_one(peer,params.p_length);
            secret_length=sizeof(secret);
            group_ok=group_ok && !hdh_shared_secret_ex(&params,&alice,peer,params.p_length,secret,&secret_length,false);
            memcpy(peer,params.p,params.p_length);
            secret_length=sizeof(secret);
            group_ok=group_ok && !hdh_shared_secret_ex(&params,&alice,peer,params.p_length,secret,&secret_length,false);

            /*
             * 边界长度: 超长公钥、空公钥、不足的共享密钥缓冲区、NULL参数。
             */
            memset(peer,0,sizeof(peer));
            peer[params.p_length-1]=2;
            secret_length=sizeof(secret);
            group_ok=group_ok && !hdh_shared_secret_ex(&params,&alice,peer,0,secret,&secret_length,false)
                      && !hdh_shared_secret_ex(&params,&alice,peer,HDH_MAX_KEY_BYTES+1,secret,&secret_length,false);
            secret_length=params.p_length-1;
            group_ok=group_ok && !hdh_shared_secret_ex(&params,&alice,peer,params.p_length,secret,&secret_length,false);
            secret_length=sizeof(secret);
            group_ok=group_ok && !hdh_shared_secret_ex(NULL,&alice,peer,params.p_length,secret,&secret_length,false)
                      && !hdh_shared_secret_ex(&params,NULL,peer,params.p_length,secret,&secret_length,false)
                      && !hdh_shared_secret_ex(&params,&alice,NULL,params.p_length,secret,&secret_length,false)
                      && !hdh_shared_secret_ex(&params,&alice,peer,params.p_length,NULL,&secret_length,false)
                      && !hdh_shared_secret_ex(&params,&alice,peer,params.p_length,secret,NULL,false);
            double elapsed=(double)(clock()-start)/CLOCKS_PER_SEC;
            printf("hcrypto dh: group %zu bits %zu keygen+exchange%s (%.3fs)\r\n",i,hdh_params_bits(&params),group_ok?" ok":" failed",elapsed);
            ok=ok && group_ok;
        }
    }

    if(!ok)
    {
        printf("hcrypto dh: failed!\r\n");
        return 1;
    }
    printf("hcrypto dh: all ok!\r\n");
    return 0;
}

int main(int argc,const char *argv[])
{
    return hdh_test(argc,argv);
}
