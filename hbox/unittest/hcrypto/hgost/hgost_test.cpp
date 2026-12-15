#include "../../../hcrypto.h"
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <vector>
#include <string>

static int g_fails=0;
static void hexdump(const char *name,const uint8_t *p,size_t n)
{
    printf("%s: ",name);
    for(size_t i=0;i<n;i++) printf("%02x",p[i]);
    printf("\n");
}
static void check(const char *name,const uint8_t *got,const uint8_t *exp,size_t n)
{
    if(memcmp(got,exp,n)!=0)
    {
        printf("FAIL %s\n",name);
        hexdump(" got",got,n);
        hexdump(" exp",exp,n);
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
static void expect(const char *name,bool cond)
{
    if(!cond)
    {
        printf("FAIL %s\n",name);
        g_fails++;
    }
}
static int hgost_test_core(void)
{
    {
        auto key=ph("8899aabbccddeeff0011223344556677fedcba98765432100123456789abcdef");
        auto pt=ph("1122334455667700ffeeddccbbaa9988");
        auto exp=ph("7f679d90bebc24305a468d42b9d4edcd");
        hkuznyechik_context_t kuz;
        uint8_t ct[16],dec[16];
        expect("kuz set",hkuznyechik_set_key(&kuz,key.data()));
        expect("kuz enc",hkuznyechik_encrypt_block(&kuz,pt.data(),ct)&&memcmp(ct,exp.data(),16)==0);
        expect("kuz dec",hkuznyechik_decrypt_block(&kuz,ct,dec)&&memcmp(dec,pt.data(),16)==0);
        expect("kuz invalid",!hkuznyechik_set_key(NULL,key.data())&&!hkuznyechik_encrypt_block(NULL,pt.data(),ct));

        key=ph("ffeeddccbbaa99887766554433221100f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff");
        pt=ph("fedcba9876543210");
        exp=ph("4ee901e5c2d8ca3d");
        hmagma_context_t mag;
        expect("magma set",hmagma_set_key(&mag,key.data()));
        expect("magma enc",hmagma_encrypt_block(&mag,pt.data(),ct)&&memcmp(ct,exp.data(),8)==0);
        expect("magma dec",hmagma_decrypt_block(&mag,ct,dec)&&memcmp(dec,pt.data(),8)==0);
        expect("magma ecb",!hmagma_ecb_crypt(&mag,pt.data(),ct,7,true));
    }
    {
        auto m1=ph("323130393837363534333231303938373635343332313039383736353433323130393837363534333231303938373635343332313039383736353433323130");
        auto exp256=ph("00557be5e584fd52a449b16b0251d05d27f94ab76cbaa6da890b59d8ef1e159d");
        auto exp512=ph("486f64c1917879417fef082b3381a4e211c324f074654c38823a7b76f830ad00fa1fbae42b1285c0352f227524bc9ab16254288dd6863dccd5b9f54a1ad0541b");
        uint8_t inrev[64],rev[64];
        for(size_t i=0;i<m1.size();i++) inrev[i]=m1[m1.size()-1-i];
        hstreebog256_hash_t h256;
        expect("streebog256",hstreebog256(inrev,m1.size(),h256)==0);
        for(size_t i=0;i<32;i++) rev[i]=h256[31-i];
        check("streebog256 M1",rev,exp256.data(),32);
        hstreebog512_hash_t h512;
        expect("streebog512",hstreebog512(inrev,m1.size(),h512)==0);
        for(size_t i=0;i<64;i++) rev[i]=h512[63-i];
        check("streebog512 M1",rev,exp512.data(),64);
        hstreebog256_context_t ctx;
        hstreebog256_hash_t h256_stream;
        expect("streebog invalid",hstreebog256_starts(NULL)!=0 && hstreebog256_update(NULL,inrev,0)!=0 && hstreebog256_finish(NULL,h256)!=0);
        expect("streebog streaming",hstreebog256_starts(&ctx)==0 && hstreebog256_update(&ctx,inrev,17)==0 && hstreebog256_update(&ctx,inrev+17,m1.size()-17)==0 && hstreebog256_finish(&ctx,h256_stream)==0 && memcmp(h256_stream,h256,32)==0);
    }
    {
        auto mgmkey=ph("8899aabbccddeeff0011223344556677fedcba98765432100123456789abcdef");
        auto icn=ph("1122334455667700ffeeddccbbaa9988");
        auto aad=ph("0202020202020202010101010101010104040404040404040303030303030303ea0505050505050505");
        auto pt=ph("1122334455667700ffeeddccbbaa998800112233445566778899aabbcceeff0a112233445566778899aabbcceeff0a002233445566778899aabbcceeff0a0011aabbcc");
        auto expct=ph("a9757b8147956e9055b8a33de89f42fc8075d2212bf9fd5bd3f7069aadc16b39497ab15915a6ba85936b5d0ea9f6851cc60c14d4d3f883d0ab94420695c76deb2c7552");
        auto exptag=ph("cf5d656f40c34f5c46e8bb0e29fcdb4c");
        hgost_block_context_t bctx;
        expect("mgm set",hgost_block_set_key(&bctx,HGOST_CIPHER_KUZNYECHIK,mgmkey.data()));
        std::vector<uint8_t> ct(pt.size()),tag(16),dec(pt.size());
        expect("mgm enc",hgost_mgm_encrypt(&bctx,icn.data(),16,aad.data(),aad.size(),pt.data(),pt.size(),ct.data(),tag.data()));
        check("MGM enc",ct.data(),expct.data(),ct.size());
        check("MGM tag",tag.data(),exptag.data(),16);
        expect("MGM dec",hgost_mgm_decrypt(&bctx,icn.data(),16,aad.data(),aad.size(),ct.data(),ct.size(),tag.data(),dec.data()));
        check("MGM dec",dec.data(),pt.data(),pt.size());
        tag[0]^=1;
        expect("MGM tamper",!hgost_mgm_decrypt(&bctx,icn.data(),16,aad.data(),aad.size(),ct.data(),ct.size(),tag.data(),dec.data()));

        auto mgm64key=ph("ffeeddccbbaa99887766554433221100f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff");
        auto icn8=ph("12def06b3c130a59");
        auto aad64=ph("01010101010101010202020202020202030303030303030304040404040404040505050505050505ea");
        auto pt64=ph("ffeeddccbbaa998811223344556677008899aabbcceeff0a001122334455667799aabbcceeff0a001122334455667788aabbcceeff0a00112233445566778899aabbcc");
        auto expct64=ph("c795066c5f9ea03b85113342459185ae1f2e00d6bf2b785d940470b8bb9c8e7d9a5dd3731f7ddc70ec27cb0ace6fa57670f65c646abb75d547aa37c3bcb5c34e03bb9c");
        auto exptag64=ph("a7928069aa10fd10");
        hgost_block_set_key(&bctx,HGOST_CIPHER_MAGMA,mgm64key.data());
        std::vector<uint8_t> ct64(pt64.size()),tag64(8),dec64(pt64.size());
        expect("mgm64 enc",hgost_mgm_encrypt(&bctx,icn8.data(),8,aad64.data(),aad64.size(),pt64.data(),pt64.size(),ct64.data(),tag64.data()));
        check("MGM64 enc",ct64.data(),expct64.data(),ct64.size());
        check("MGM64 tag",tag64.data(),exptag64.data(),8);
        expect("mgm64 dec",hgost_mgm_decrypt(&bctx,icn8.data(),8,aad64.data(),aad64.size(),ct64.data(),ct64.size(),tag64.data(),dec64.data()) && memcmp(dec64.data(),pt64.data(),pt64.size())==0);
    }
    {
        auto shared=ph("8899aabbccddeeff0011223344556677fedcba98765432100123456789abcdef");
        auto mkey=ph("202122232425262728292a2b2c2d2e2f38393a3b3c3d3e3f3031323334353637");
        auto mackey=ph("08090a0b0c0d0e0f0001020304050607101112131415161718191a1b1c1d1e1f");
        auto iv=ph("67bed654");
        auto exp40=ph("cfd5a12d5b81b6e1e99c916d07900c6ac12703fb3abdED55567bf3742c899c755dafe7b42e3a8bd9");
        uint8_t omac_in[36],mac[8],in40[40],out40[40];
        memcpy(omac_in,iv.data(),4); memcpy(omac_in+4,shared.data(),32);
        expect("omac",hgost_omac(HGOST_CIPHER_MAGMA,mackey.data(),omac_in,36,mac));
        memcpy(in40,shared.data(),32); memcpy(in40+32,mac,8);
        hgost_block_context_t bctx;
        hgost_block_set_key(&bctx,HGOST_CIPHER_MAGMA,mkey.data());
        expect("ctr",hgost_ctr_crypt(&bctx,iv.data(),4,in40,out40,40));
        check("KExp15 magma",out40,exp40.data(),40);
    }
    {
        auto key=ph("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f");
        auto label=ph("26bdb878");
        auto seed=ph("af21434145656378");
        auto kdf=ph("a1aa5f7de402d7b3d323f2991c8d4534013137010a83754fd0af6d7cd4922ed9");
        auto tree=ph("22b6837845c6bef65ea71672b265831086d3c76aebe6dae91cad51d83f79d16b074c9330599d7f8d712fca54392f4ddde93751206b3584c8f43f9e6dc51531f9");
        uint8_t out64[64];
        expect("kdf",hgost_kdf_gost3411_2012_256(key.data(),label.data(),label.size(),seed.data(),seed.size(),out64) && memcmp(out64,kdf.data(),32)==0);
        expect("kdf tree",hgost_kdf_tree_gost3411_2012_256(key.data(),label.data(),label.size(),seed.data(),seed.size(),1,out64,64) && memcmp(out64,tree.data(),64)==0);
        expect("kdf invalid",!hgost_kdf_tree_gost3411_2012_256(key.data(),label.data(),label.size(),seed.data(),seed.size(),0,out64,64));
        auto root=ph("00112233445566778899aabbcceeff0a112233445566778899aabbcceeff0a00");
        auto exp0=ph("19a76ed30f4d6d1f5b7263ec491ad83817c0b57d8a0356127140fb4f7425494d");
        auto exp4096=ph("fb30ee53cfcf89d748fc0c72ef160b8b53cbbbfd031282b026214ab2e07758ff");
        expect("tlstree0",hgost_tlstree(root.data(),0,HGOST_CIPHER_MAGMA,HGOST_TLSTREE_MODE_CTR_OMAC,out64) && memcmp(out64,exp0.data(),32)==0);
        expect("tlstree4096",hgost_tlstree(root.data(),4096,HGOST_CIPHER_MAGMA,HGOST_TLSTREE_MODE_CTR_OMAC,out64) && memcmp(out64,exp4096.data(),32)==0);
    }
    {
        uint8_t mackey[32],enckey[32],iv8[8]={0};
        memset(mackey,0xff,32); memset(enckey,0,32);
        auto rec0=ph("170303000700000000000000");
        auto expmac0=ph("300134a1");
        auto expct0=ph("8671cdbf3c1aae0f624b04");
        hgost28147_imit_context_t ictx;
        expect("imit init",hgost28147_imit_init(&ictx,mackey,iv8));
        hgost28147_imit_update(&ictx,iv8,8);
        hgost28147_imit_update(&ictx,rec0.data(),rec0.size());
        uint8_t mac[4];
        expect("imit final",hgost28147_imit_final(&ictx,mac));
        check("IMIT rec0",mac,expmac0.data(),4);
        hgost28147_cnt_context_t cctx;
        expect("cnt init",hgost28147_cnt_init(&cctx,enckey,iv8));
        uint8_t in0[11]={0},out0[11];
        memcpy(in0,rec0.data()+5,7); memcpy(in0+7,mac,4);
        expect("cnt0",hgost28147_cnt_crypt(&cctx,in0,out0,11));
        check("CNT rec0",out0,expct0.data(),11);
        std::vector<uint8_t> rec1(2053,0),in1(2052,0),out1(2052,0);
        rec1[0]=0x17; rec1[1]=3; rec1[2]=3; rec1[3]=8; rec1[4]=0;
        uint8_t seq1[8]={0,0,0,0,0,0,0,1};
        hgost28147_imit_update(&ictx,seq1,8);
        hgost28147_imit_update(&ictx,rec1.data(),rec1.size());
        uint8_t mac1[4];
        hgost28147_imit_final(&ictx,mac1);
        auto expmac1=ph("f7c38b8a");
        check("IMIT rec1",mac1,expmac1.data(),4);
        memcpy(in1.data()+2048,mac1,4);
        expect("cnt1",hgost28147_cnt_crypt(&cctx,in1.data(),out1.data(),in1.size()));
        auto first=ph("cfaa0cb42fa5a47a133d73b9f2c0b04f8ca25552f856bcbe6a58fa");
        auto last=ph("881fad834596968447");
        check("CNT rec1 first",out1.data(),first.data(),first.size());
        check("CNT rec1 last",out1.data()+2043,last.data(),last.size());
    }
    {
        auto dx=ph("c990ecd972fce84ec4db022778f50fcac726f46708384b8d458304962d7147f8c2db41cef22c90b102f2968404f9b9be6d47c79692d81826b32b8daca43cb667");
        auto px=ph("aab0eda4abff21208d18799fb9a8556654ba783070eba10cb9abb253ec56dcf5d3ccba6192e464e6e5bcb6dea137792f2431f6c897eb1b3c0cc14327b1adc0a7914613a3074e363aedb204d38d3563971bd8758e878c9db11403721b48002d38461f92472d40ea92f9958c0ffa4c93756401b97f89fdbe0b5e46e4a4631cdb5a");
        auto py=ph("192fe183b9713a077253c72c8735de2ea42a3dbc66ea317838b65fa32523cd5efca974eda7c863f4954d1147f1f2b25c395fce1c129175e876d132e94ed5a65104883b414c9b592ec4dc84826f07d0b6d9006dda176ce48c391e3f97d102e03bb598bf132a228a45f7201aba08fc524a2d77e43a362ab022ad4028f75bde3b79");
        auto ukm=ph("1d80603c8544c727");
        auto exp256=ph("c9a9a77320e2cc559ed72dce6f47e2192ccea95fa648670582c054c0ef36c221");
        auto exp512=ph("79f002a96940ce7bde3259a52e015297adaad84597a0d205b50e3e1719f97bfa7ee1d2661fa9979a5aa235b558a7e6d9f88f982dd63fc35a8ec0dd5e242d3bdf");
        const hgost_curve_t *curve=hgost_curve_get(HGOST_CURVE_GC512A);
        uint8_t priv[64],pub[128],out256[32],out512[64];
        memcpy(priv,dx.data(),64);
        expect("pub x*P",hgost_public_key_from_private(curve,priv,pub) && memcmp(pub,px.data(),128)==0);
        expect("vko256",hgost_vko_gost3410_2012_256(curve,priv,py.data(),ukm.data(),ukm.size(),out256) && memcmp(out256,exp256.data(),32)==0);
        expect("vko512",hgost_vko_gost3410_2012_512(curve,priv,py.data(),ukm.data(),ukm.size(),out512) && memcmp(out512,exp512.data(),64)==0);
        for(int c=0;c<8;c++)
        {
            const hgost_curve_t *cv=hgost_curve_get((hgost_curve_id_t)c);
            uint8_t kpub[128],kpriv[64],sig[128];
            const uint8_t msg[]="test message for gost";
            expect("keygen",hgost_keygen(cv,kpub,kpriv));
            expect("pubcheck",hgost_public_key_check(cv,kpub));
            expect("sign",hgost_sign(cv,kpriv,msg,sizeof(msg)-1,NULL,sig));
            expect("verify",hgost_verify(cv,kpub,msg,sizeof(msg)-1,sig));
            sig[0]^=1;
            expect("verify tamper",!hgost_verify(cv,kpub,msg,sizeof(msg)-1,sig));
        }
        uint8_t badpub[64];
        memset(badpub,0,sizeof(badpub));
        expect("pubcheck invalid",!hgost_public_key_check(hgost_curve_get(HGOST_CURVE_GC256A),badpub));
    }
    {
        auto key=ph("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f");
        hhmac_gost3411_2012_256_context_t h256;
        hhmac_gost3411_2012_512_context_t h512;
        uint8_t msg[3]={1,2,3};
        expect("hmac invalid",hhmac_gost3411_2012_256_starts(NULL,key.data(),32)!=0
               && hhmac_gost3411_2012_256_starts(&h256,NULL,1)!=0
               && hhmac_gost3411_2012_256_update(NULL,msg,sizeof(msg))!=0
               && hhmac_gost3411_2012_256_finish(NULL)!=0
               && hhmac_gost3411_2012_512_starts(NULL,key.data(),32)!=0
               && hhmac_gost3411_2012_512_starts(&h512,NULL,1)!=0
               && hhmac_gost3411_2012_512_update(NULL,msg,sizeof(msg))!=0
               && hhmac_gost3411_2012_512_finish(NULL)!=0);
        expect("hmac ok",hhmac_gost3411_2012_256_starts(&h256,key.data(),32)==0 && hhmac_gost3411_2012_256_update(&h256,msg,sizeof(msg))==0 && hhmac_gost3411_2012_256_finish(&h256)==0
               && hhmac_gost3411_2012_512_starts(&h512,key.data(),32)==0 && hhmac_gost3411_2012_512_update(&h512,msg,sizeof(msg))==0 && hhmac_gost3411_2012_512_finish(&h512)==0);
    }
    return g_fails==0?0:1;
}
int main(void)
{
    int ret=hgost_test_core();
    printf("hgost_test: %s\n",ret==0?"ok":"failed");
    return ret;
}
