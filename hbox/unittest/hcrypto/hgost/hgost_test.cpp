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
static bool hgost_test_add_le(uint8_t *dest,size_t dest_length,const uint8_t *add,size_t add_length)
{
    unsigned carry=0;
    for(size_t i=0;i<dest_length;i++)
    {
        unsigned value=(unsigned)dest[i]+((i<add_length)?(unsigned)add[i]:0u)+carry;
        dest[i]=(uint8_t)value;
        carry=value>>8;
    }
    return carry==0;
}
static void hgost_test_ctr_inc(uint8_t *counter,size_t block_size)
{
    for(size_t i=block_size;i>0;i--)
    {
        counter[i-1]=(uint8_t)(counter[i-1]+1u);
        if(counter[i-1]!=0)
        {
            break;
        }
    }
}

static bool hgost_test_acpkm_reference(hgost_cipher_t cipher,const uint8_t key[32],size_t section_size,const uint8_t *icn,size_t icn_length,const uint8_t *in,uint8_t *out,size_t length)
{
    static const uint8_t d[32]=
    {
        0x80,0x81,0x82,0x83,0x84,0x85,0x86,0x87,
        0x88,0x89,0x8A,0x8B,0x8C,0x8D,0x8E,0x8F,
        0x90,0x91,0x92,0x93,0x94,0x95,0x96,0x97,
        0x98,0x99,0x9A,0x9B,0x9C,0x9D,0x9E,0x9F
    };
    size_t block_size=hgost_block_size(cipher);
    hgost_block_context_t ctx;
    uint8_t current_key[32];
    memcpy(current_key,key,sizeof(current_key));
    if(!hgost_block_set_key(&ctx,cipher,current_key))
    {
        return false;
    }
    uint8_t counter[16]={0};
    if(icn_length>0)
    {
        memcpy(counter,icn,icn_length);
    }
    size_t offset=0;
    size_t since_section=0;
    while(offset<length)
    {
        if(since_section>=section_size)
        {
            uint8_t next[32];
            for(size_t i=0;i<32;i+=block_size)
            {
                if(!hgost_block_encrypt(&ctx,d+i,next+i))
                {
                    return false;
                }
            }
            memcpy(current_key,next,sizeof(current_key));
            if(!hgost_block_set_key(&ctx,cipher,current_key))
            {
                return false;
            }
            since_section=0;
        }
        uint8_t gamma[16];
        if(!hgost_block_encrypt(&ctx,counter,gamma))
        {
            return false;
        }
        size_t copy_length=length-offset;
        if(copy_length>block_size)
        {
            copy_length=block_size;
        }
        for(size_t i=0;i<copy_length;i++)
        {
            out[offset+i]=(uint8_t)(in[offset+i]^gamma[i]);
        }
        offset+=copy_length;
        hgost_test_ctr_inc(counter,block_size);
        since_section+=block_size;
    }
    return true;
}

static bool hgost_test_acpkm_cases(void)
{
    auto key=ph("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f");
    hgost_cipher_t ciphers[]={HGOST_CIPHER_MAGMA,HGOST_CIPHER_KUZNYECHIK};
    for(size_t ci=0;ci<sizeof(ciphers)/sizeof(ciphers[0]);ci++)
    {
        hgost_cipher_t cipher=ciphers[ci];
        size_t block_size=hgost_block_size(cipher);
        size_t section_size=block_size*2;
        std::vector<uint8_t> icn_vec(block_size);
        for(size_t i=0;i<block_size;i++) icn_vec[i]=(uint8_t)(0x10+i*3);
        std::vector<uint8_t> input(section_size*2+17);
        for(size_t i=0;i<input.size();i++) input[i]=(uint8_t)(i*7+1);
        // 非法参数在短/长分支均需拒绝。
        expect("acpkm null icn short",!hgost_ctr_acpkm_crypt(key.data(),cipher,section_size,NULL,block_size,input.data(),input.data(),block_size));
        expect("acpkm null icn long",!hgost_ctr_acpkm_crypt(key.data(),cipher,section_size,NULL,block_size,input.data(),input.data(),section_size+1));
        expect("acpkm icn too long",!hgost_ctr_acpkm_crypt(key.data(),cipher,section_size,icn_vec.data(),block_size+1,input.data(),input.data(),block_size));
        expect("acpkm section zero",!hgost_ctr_acpkm_crypt(key.data(),cipher,0,icn_vec.data(),block_size,input.data(),input.data(),block_size));
        expect("acpkm section unaligned short",!hgost_ctr_acpkm_crypt(key.data(),cipher,block_size+1,icn_vec.data(),block_size,input.data(),input.data(),block_size-1));
        expect("acpkm section unaligned long",!hgost_ctr_acpkm_crypt(key.data(),cipher,block_size+1,icn_vec.data(),block_size,input.data(),input.data(),section_size+1));
        expect("acpkm null data",!hgost_ctr_acpkm_crypt(key.data(),cipher,section_size,icn_vec.data(),block_size,NULL,input.data(),block_size));
        expect("acpkm null out",!hgost_ctr_acpkm_crypt(key.data(),cipher,section_size,icn_vec.data(),block_size,input.data(),NULL,block_size));
        expect("acpkm empty",hgost_ctr_acpkm_crypt(key.data(),cipher,section_size,NULL,0,NULL,NULL,0));
        // 短分支与普通CTR一致，长分支跨section正确换钥。
        const size_t lengths[]={block_size,section_size,section_size+1,section_size*2+3};
        for(size_t li=0;li<sizeof(lengths)/sizeof(lengths[0]);li++)
        {
            size_t length=lengths[li];
            std::vector<uint8_t> output(length);
            std::vector<uint8_t> expected(length);
            bool result=hgost_ctr_acpkm_crypt(key.data(),cipher,section_size,icn_vec.data(),block_size,input.data(),output.data(),length);
            bool ref;
            if(length<=section_size)
            {
                hgost_block_context_t ctx;
                ref=hgost_block_set_key(&ctx,cipher,key.data())
                    && hgost_ctr_crypt(&ctx,icn_vec.data(),block_size,input.data(),expected.data(),length);
            }
            else
            {
                ref=hgost_test_acpkm_reference(cipher,key.data(),section_size,icn_vec.data(),block_size,input.data(),expected.data(),length);
            }
            expect("acpkm match",result && ref && (memcmp(output.data(),expected.data(),length)==0));
        }
        // icn为NULL且长度为0允许。
        std::vector<uint8_t> output(section_size*2+3);
        expect("acpkm null icn len0",hgost_ctr_acpkm_crypt(key.data(),cipher,section_size,NULL,0,input.data(),output.data(),output.size()));
    }
    return true;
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
        expect("kdf invalid R5",!hgost_kdf_tree_gost3411_2012_256(key.data(),label.data(),label.size(),seed.data(),seed.size(),5,out64,64));
        expect("kdf tree misaligned",!hgost_kdf_tree_gost3411_2012_256(key.data(),label.data(),label.size(),seed.data(),seed.size(),1,out64,63));
        std::vector<uint8_t> out8160(8160);
        std::vector<uint8_t> out8192(8192);
        expect("kdf tree R1 max",hgost_kdf_tree_gost3411_2012_256(key.data(),label.data(),label.size(),seed.data(),seed.size(),1,out8160.data(),out8160.size()));
        expect("kdf tree R1 overflow",!hgost_kdf_tree_gost3411_2012_256(key.data(),label.data(),label.size(),seed.data(),seed.size(),1,out8192.data(),out8192.size()));
        expect("kdf tree R4 ok",hgost_kdf_tree_gost3411_2012_256(key.data(),label.data(),label.size(),seed.data(),seed.size(),4,out64,64));
        if(sizeof(size_t)>4)
        {
            uint64_t huge_length=(uint64_t)32*(((uint64_t)1)<<32);
            expect("kdf tree R4 overflow",!hgost_kdf_tree_gost3411_2012_256(key.data(),label.data(),label.size(),seed.data(),seed.size(),4,out64,(size_t)huge_length));
        }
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

        const hgost_curve_t *base_curve=hgost_curve_get(HGOST_CURVE_GC256A);
        static const uint8_t curve_test_message[]="curve test";
        uint8_t valid_priv[32],valid_pub[64],valid_sig[64];
        expect("malformed curve setup",hgost_keygen(base_curve,valid_pub,valid_priv));
        expect("malformed curve sign setup",hgost_sign(base_curve,valid_priv,curve_test_message,sizeof(curve_test_message)-1,NULL,valid_sig));
        const size_t bad_sizes[]={0,31,33,65,128};
        for(size_t i=0;i<sizeof(bad_sizes)/sizeof(bad_sizes[0]);i++)
        {
            hgost_curve_t bad=*base_curve;
            bad.bytes=bad_sizes[i];
            uint8_t pub[64],priv[32],sig[64],out32[32],out64[64],ecdh[32];
            uint8_t digest[32]={0};
            const uint8_t ukm[8]={0};
            const uint8_t random[32]={1};
            bool rejected=
                !hgost_public_key_from_private(&bad,valid_priv,pub)
                && !hgost_public_key_check(&bad,valid_pub)
                && !hgost_keygen(&bad,pub,priv)
                && !hgost_sign_digest(&bad,valid_priv,digest,sizeof(digest),random,sig)
                && !hgost_verify_digest(&bad,valid_pub,digest,sizeof(digest),valid_sig)
                && !hgost_sign(&bad,valid_priv,curve_test_message,sizeof(curve_test_message)-1,random,sig)
                && !hgost_verify(&bad,valid_pub,curve_test_message,sizeof(curve_test_message)-1,valid_sig)
                && !hgost_vko_gost3410_2012_256(&bad,valid_priv,valid_pub,ukm,sizeof(ukm),out32)
                && !hgost_vko_gost3410_2012_512(&bad,valid_priv,valid_pub,ukm,sizeof(ukm),out64)
                && !hgost_ecdh(&bad,valid_priv,valid_pub,ecdh);
            expect("malformed curve bytes",rejected);
        }
        {
            const int field_indexes[]={0,1,2,3,4,5,6};
            for(size_t i=0;i<sizeof(field_indexes)/sizeof(field_indexes[0]);i++)
            {
                hgost_curve_t bad=*base_curve;
                switch(field_indexes[i])
                {
                case 0:
                    bad.p=NULL;
                    break;
                case 1:
                    bad.a=NULL;
                    break;
                case 2:
                    bad.b=NULL;
                    break;
                case 3:
                    bad.q=NULL;
                    break;
                case 4:
                    bad.x=NULL;
                    break;
                case 5:
                    bad.y=NULL;
                    break;
                default:
                    bad.oid=NULL;
                    break;
                }
                uint8_t pub[64],priv[32],sig[64],out32[32],out64[64],ecdh[32];
                uint8_t digest[32]={0};
                const uint8_t ukm[8]={0};
                bool rejected=
                    !hgost_public_key_from_private(&bad,valid_priv,pub)
                    && !hgost_public_key_check(&bad,valid_pub)
                    && !hgost_keygen(&bad,pub,priv)
                    && !hgost_sign_digest(&bad,valid_priv,digest,sizeof(digest),NULL,sig)
                    && !hgost_verify_digest(&bad,valid_pub,digest,sizeof(digest),valid_sig)
                    && !hgost_sign(&bad,valid_priv,curve_test_message,sizeof(curve_test_message)-1,NULL,sig)
                    && !hgost_verify(&bad,valid_pub,curve_test_message,sizeof(curve_test_message)-1,valid_sig)
                    && !hgost_vko_gost3410_2012_256(&bad,valid_priv,valid_pub,ukm,sizeof(ukm),out32)
                    && !hgost_vko_gost3410_2012_512(&bad,valid_priv,valid_pub,ukm,sizeof(ukm),out64)
                    && !hgost_ecdh(&bad,valid_priv,valid_pub,ecdh);
                expect("malformed curve null field",rejected);
            }
        }
    }
    {
        // 独立向量：基于RFC 7836参数集与libgcrypt Streebog计算，覆盖cofactor=4曲线。
        auto g256_priv_a=ph("0102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f20");
        auto g256_priv_b=ph("a1b2c3d4e5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8f3e");
        auto g256_pub_a=ph("000ad8811b8280e56a2c9b37b7170a3de04039df9151482097e3cc0669ecb7a0623f29508cc68b124c3d15a4e2a26e3e71dc391fb2c62d558071878e6814f9a3");
        auto g256_pub_b=ph("d81e87eff3b56498cca429007dacbd4742ddceb3fe4becb356d473f66c163e68bf4f69b82e49e0318c956ff7e9bfa0c26804512585a9e46d3afbc542915660b2");
        auto g256_ukm=ph("f1e2d3c4b5a69788");
        auto g256_vko256=ph("a6c258c34725b8ed27d025b339243576526abbc6b77889d14a7a5f7ca50f42f6");
        auto g256_vko512=ph("128f493ad9d18a67892753455be950a4f3a3ae71ee8bd6363f3ec347f991a5f85388339feb155fb4d427d9b238de665755945684a85b4e9f9a35045c6fb6bb4f");
        auto g256_ecdh=ph("83902de43d0d937378f78930ab5119cfa7156704f1bef873506c32ba023ab9c0");
        const hgost_curve_t *curve256=hgost_curve_get(HGOST_CURVE_GC256A);
        uint8_t out256[32],out512[64],ecdh[64],pub[128];
        expect("GC256A pub_a",hgost_public_key_from_private(curve256,g256_priv_a.data(),pub) && memcmp(pub,g256_pub_a.data(),64)==0);
        expect("GC256A pub_b",hgost_public_key_from_private(curve256,g256_priv_b.data(),pub) && memcmp(pub,g256_pub_b.data(),64)==0);
        expect("GC256A vko256",hgost_vko_gost3410_2012_256(curve256,g256_priv_a.data(),g256_pub_b.data(),g256_ukm.data(),g256_ukm.size(),out256) && memcmp(out256,g256_vko256.data(),32)==0);
        expect("GC256A vko512",hgost_vko_gost3410_2012_512(curve256,g256_priv_a.data(),g256_pub_b.data(),g256_ukm.data(),g256_ukm.size(),out512) && memcmp(out512,g256_vko512.data(),64)==0);
        expect("GC256A vko reverse",hgost_vko_gost3410_2012_256(curve256,g256_priv_b.data(),g256_pub_a.data(),g256_ukm.data(),g256_ukm.size(),out256) && memcmp(out256,g256_vko256.data(),32)==0);
        expect("GC256A ecdh",hgost_ecdh(curve256,g256_priv_a.data(),g256_pub_b.data(),ecdh) && memcmp(ecdh,g256_ecdh.data(),32)==0);
        expect("GC256A ecdh reverse",hgost_ecdh(curve256,g256_priv_b.data(),g256_pub_a.data(),ecdh) && memcmp(ecdh,g256_ecdh.data(),32)==0);
        expect("GC256A ecdh different from vko",memcmp(ecdh,g256_vko256.data(),32)!=0);

        // 超过曲线字节数的UKM按完整值模q处理，不截断高位；空/全零UKM按1处理。
        std::vector<uint8_t> ukm32(32,0);
        memcpy(ukm32.data(),g256_ukm.data(),g256_ukm.size());
        expect("GC256A ukm32 vko256",hgost_vko_gost3410_2012_256(curve256,g256_priv_a.data(),g256_pub_b.data(),ukm32.data(),ukm32.size(),out256) && memcmp(out256,g256_vko256.data(),32)==0);
        expect("GC256A ukm32 vko512",hgost_vko_gost3410_2012_512(curve256,g256_priv_a.data(),g256_pub_b.data(),ukm32.data(),ukm32.size(),out512) && memcmp(out512,g256_vko512.data(),64)==0);
        std::vector<uint8_t> ukm33(33,0);
        bool ukm33_ok=true;
        for(size_t i=0;i<4;i++)
        {
            ukm33_ok=ukm33_ok && hgost_test_add_le(ukm33.data(),ukm33.size(),curve256->q,32);
        }
        ukm33_ok=ukm33_ok && hgost_test_add_le(ukm33.data(),ukm33.size(),ukm32.data(),ukm32.size());
        expect("GC256A ukm33 build",ukm33_ok && (ukm33[32]!=0));
        expect("GC256A ukm33 vko256",hgost_vko_gost3410_2012_256(curve256,g256_priv_a.data(),g256_pub_b.data(),ukm33.data(),ukm33.size(),out256) && memcmp(out256,g256_vko256.data(),32)==0);
        expect("GC256A ukm33 vko512",hgost_vko_gost3410_2012_512(curve256,g256_priv_a.data(),g256_pub_b.data(),ukm33.data(),ukm33.size(),out512) && memcmp(out512,g256_vko512.data(),64)==0);
        std::vector<uint8_t> ukm64(64,0);
        memcpy(ukm64.data(),curve256->q,32);
        memcpy(ukm64.data()+32,curve256->q,32);
        expect("GC256A ukm64 build",hgost_test_add_le(ukm64.data(),ukm64.size(),ukm32.data(),ukm32.size()) && (ukm64[63]!=0));
        expect("GC256A ukm64 vko256",hgost_vko_gost3410_2012_256(curve256,g256_priv_a.data(),g256_pub_b.data(),ukm64.data(),ukm64.size(),out256) && memcmp(out256,g256_vko256.data(),32)==0);
        expect("GC256A ukm64 vko512",hgost_vko_gost3410_2012_512(curve256,g256_priv_a.data(),g256_pub_b.data(),ukm64.data(),ukm64.size(),out512) && memcmp(out512,g256_vko512.data(),64)==0);
        uint8_t ukm65[65]={0};
        ukm65[0]=1;
        memset(out512,0xAA,sizeof(out512));
        expect("GC256A ukm65 reject",!hgost_vko_gost3410_2012_512(curve256,g256_priv_a.data(),g256_pub_b.data(),ukm65,sizeof(ukm65),out512));
        bool ukm65_zero=true;
        for(size_t i=0;i<sizeof(out512);i++)
        {
            ukm65_zero=ukm65_zero && (out512[i]==0);
        }
        expect("GC256A ukm65 zero output",ukm65_zero);
        auto zero_ukm256=ph("0a133a8be9663dfee67d1fdfa381dbe44c00f917fa725bfa13895915113fb0a2");
        auto zero_ukm512=ph("59e1b9902a71ad8bd49d5568f62bb28f7b65024789001364a5cd77f0d27b34c310bd4f96986ada9bccca7e0586219541587f7223ded926ae410fd19d95abf714");
        const uint8_t zero_ukm[32]={0};
        const uint8_t one_ukm[1]={1};
        expect("GC256A vko zero ukm256",hgost_vko_gost3410_2012_256(curve256,g256_priv_a.data(),g256_pub_b.data(),zero_ukm,sizeof(zero_ukm),out256) && memcmp(out256,zero_ukm256.data(),32)==0);
        expect("GC256A vko zero ukm512",hgost_vko_gost3410_2012_512(curve256,g256_priv_a.data(),g256_pub_b.data(),zero_ukm,sizeof(zero_ukm),out512) && memcmp(out512,zero_ukm512.data(),64)==0);
        expect("GC256A vko empty ukm256",hgost_vko_gost3410_2012_256(curve256,g256_priv_a.data(),g256_pub_b.data(),NULL,0,out256) && memcmp(out256,zero_ukm256.data(),32)==0);
        expect("GC256A vko empty ukm512",hgost_vko_gost3410_2012_512(curve256,g256_priv_a.data(),g256_pub_b.data(),NULL,0,out512) && memcmp(out512,zero_ukm512.data(),64)==0);
        expect("GC256A vko one ukm256",hgost_vko_gost3410_2012_256(curve256,g256_priv_a.data(),g256_pub_b.data(),one_ukm,sizeof(one_ukm),out256) && memcmp(out256,zero_ukm256.data(),32)==0);
        expect("GC256A vko one ukm512",hgost_vko_gost3410_2012_512(curve256,g256_priv_a.data(),g256_pub_b.data(),one_ukm,sizeof(one_ukm),out512) && memcmp(out512,zero_ukm512.data(),64)==0);

        auto g512c_priv_a=ph("0102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f1e");
        auto g512c_priv_b=ph("a1b2c3d4e5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8f2d");
        auto g512c_pub_a=ph("f8039982026e4b97743db3fb3da69237bd950018b3021d285809d6339bd00c18c5aa948290ba10b62bece0445b3a07fb8783e66240fead164434fa20d7d63405dcd2ef052366f33103186a4b04c62a6416e9b80363e07e1d4632c56afcb45b461f3ed7ab48e4b466f2eb97e60570fa9a7a91033b6f8c3efccbea2973ee0cb923");
        auto g512c_pub_b=ph("23990e7ee4dc57f31fcd663d1573098df9f668f866f0b8948f896513997a0083097db6221af5779911ebd7c20cfc00f67b0f96bc3058a59f1c043411ac6b1a815f2965312224283fbc8f73ac167513708e8d46838bb06ebede331b3fcc9884f3548a9047d19a05e2e56fec29001b304c522b5a345263e3a8dae5c064ff5b86d7");
        auto g512c_ukm=ph("1d80603c8544c727");
        auto g512c_vko256=ph("f6140b92e21760933cd8aac6fd95a32f6f805acd7ab6d437be81ce75c8e6b74a");
        auto g512c_vko512=ph("a6e6627aaa43f987eb179e618c894278d7f13dde72ad70ec0c4ce05c7c6021449c22fdbf42e45deef6b6f95771b32ddcfb7bf5f8c598b210bfc176881f6ae30b");
        auto g512c_ecdh=ph("5f986e31465faf7b87455fd10ac834a2eaccc3569c0e2fe0084b2febb8773d5971949bc22857ca695cdafaac48912ff0371fb18fdd95d38f6d9c9fdd78db9d53");
        const hgost_curve_t *curve512c=hgost_curve_get(HGOST_CURVE_GC512C);
        expect("GC512C pub_a",hgost_public_key_from_private(curve512c,g512c_priv_a.data(),pub) && memcmp(pub,g512c_pub_a.data(),128)==0);
        expect("GC512C pub_b",hgost_public_key_from_private(curve512c,g512c_priv_b.data(),pub) && memcmp(pub,g512c_pub_b.data(),128)==0);
        expect("GC512C vko256",hgost_vko_gost3410_2012_256(curve512c,g512c_priv_a.data(),g512c_pub_b.data(),g512c_ukm.data(),g512c_ukm.size(),out256) && memcmp(out256,g512c_vko256.data(),32)==0);
        expect("GC512C vko512",hgost_vko_gost3410_2012_512(curve512c,g512c_priv_a.data(),g512c_pub_b.data(),g512c_ukm.data(),g512c_ukm.size(),out512) && memcmp(out512,g512c_vko512.data(),64)==0);
        expect("GC512C vko reverse",hgost_vko_gost3410_2012_512(curve512c,g512c_priv_b.data(),g512c_pub_a.data(),g512c_ukm.data(),g512c_ukm.size(),out512) && memcmp(out512,g512c_vko512.data(),64)==0);
        expect("GC512C ecdh",hgost_ecdh(curve512c,g512c_priv_a.data(),g512c_pub_b.data(),ecdh) && memcmp(ecdh,g512c_ecdh.data(),64)==0);
        expect("GC512C ecdh reverse",hgost_ecdh(curve512c,g512c_priv_b.data(),g512c_pub_a.data(),ecdh) && memcmp(ecdh,g512c_ecdh.data(),64)==0);

        // RFC 9367 A.1.2 GC512C ECDHE固定向量。
        auto rfc512c_priv=ph("04040404040404040404040404040404040404040404040404040404040404040404040404040404040404040404040404040404040404040404040404040404");
        auto rfc512c_peer=ph("2F3C663FE74735A1C421160DF0F43266185FD30B6E5D6E88FC4061FAEACAB338B10A1BD20CB0B4EE757E74A0027D409FE937F01633A1E3F9A5518DEFD0F89F9D3D9F6CC651413DEC2C74366D83C47EE1DE4E421F65CD1163E94EA0C2E19ED45D35558B937D9BFDC5ECC2B2A21B4EC3D53B29579A8FD5E074811028FBCF17994F");
        auto rfc512c_shared=ph("4DE60D21EA8FB9220D146423B490DA40CCEBC43BC589DB79B831A47D6B063007DD03405A1B7976B623DCAA69B011AE106E7E4174385F8626E121B5994363C99F");
        expect("RFC9367 GC512C ECDHE",hgost_ecdh(curve512c,rfc512c_priv.data(),rfc512c_peer.data(),ecdh) && memcmp(ecdh,rfc512c_shared.data(),64)==0);

        // GC512A(cofactor=1)ECDH回归向量。
        auto g512a_ecdh=ph("d36327b3dfd71ca0761708c64667057daee6b66b27530e9a8108e737558d284b92aac13af71f95dbe9f686fea92b3ec480b86d195ee61d625bfe291b81726bc8");
        auto g512a_priv=ph("c990ecd972fce84ec4db022778f50fcac726f46708384b8d458304962d7147f8c2db41cef22c90b102f2968404f9b9be6d47c79692d81826b32b8daca43cb667");
        auto g512a_peer=ph("192fe183b9713a077253c72c8735de2ea42a3dbc66ea317838b65fa32523cd5efca974eda7c863f4954d1147f1f2b25c395fce1c129175e876d132e94ed5a65104883b414c9b592ec4dc84826f07d0b6d9006dda176ce48c391e3f97d102e03bb598bf132a228a45f7201aba08fc524a2d77e43a362ab022ad4028f75bde3b79");
        expect("GC512A ecdh",hgost_ecdh(hgost_curve_get(HGOST_CURVE_GC512A),g512a_priv.data(),g512a_peer.data(),ecdh) && memcmp(ecdh,g512a_ecdh.data(),64)==0);
    }
    {
        auto key=ph("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f");
        auto seed=ph("18471d622dc655c4d2d2269691ca4a560b50aba663553af241f1ada882c9f29a");
        auto label=ph("1122334455");
        auto prf256_t12=ph("ff09664a44745865944f839ebb48965f1544ff1cc8e8f16f247ee5f8a9ebe97fc4e3c7900e46cad3db6a01643063040ec67fc0fd5cd9f90465235237bdff2c02");
        auto prf512_t12=ph("f35187a3dc9655113a0e84d06fd7526c5fc1fbdec1a0e4673dd6d79d0b920e65ad1bc47bb083b3851cb7cd8e7e6a911a626cf02b29e9e4a58ed766a449a7296de61a7a26c4d1caeecfd80cca65c71f0f88c1f822c0e8c0ad949d03fee139579f72ba0c3d32c5f954f1cccd54081fc7440278cba1fe7b7a17a986fdff5bd15d1f");
        uint8_t out128[128];
        expect("PRF256 RFC7836",hgost_prf_tls_gost3411_2012_256(key.data(),key.size(),label.data(),label.size(),seed.data(),seed.size(),out128,64) && memcmp(out128,prf256_t12.data(),64)==0);
        expect("PRF512 RFC7836",hgost_prf_tls_gost3411_2012_512(key.data(),key.size(),label.data(),label.size(),seed.data(),seed.size(),out128,128) && memcmp(out128,prf512_t12.data(),128)==0);
        auto secret48=ph("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f");
        auto label2=ph("74657374206c6162656c");
        auto seed2=ph("000102030405060708090a0b0c0d0e0f");
        auto secret48_out=ph("31ed5583f169492991c8fda08a718ca2389b40667ee036aa75b5e1155ff4a2fe3422ccf05c32119d96af83a4877b4b6b7ace826df99e48374dd92cc52f52131b");
        expect("PRF256 secret48 output64",hgost_prf_tls_gost3411_2012_256(secret48.data(),secret48.size(),label2.data(),label2.size(),seed2.data(),seed2.size(),out128,64) && memcmp(out128,secret48_out.data(),64)==0);
        auto secret48_out512=ph("1caf03177ccf29ac78864bc5bd33ec972546f7838519bf851e3b9d90428c16a64f9adbb4792d0e94d883bf9e0534c71449ffcbf55a92ac1cc00b8a91e5c2e234b70c81f07ac97aaed57e843739182e01c23fbda7a3112094fa81248b8f92876b5c90d13efcdfd3ea447b20f8a572cdf3a6bba26a4501bea832088471c4ace4b8");
        expect("PRF512 secret48 output128",hgost_prf_tls_gost3411_2012_512(secret48.data(),secret48.size(),label2.data(),label2.size(),seed2.data(),seed2.size(),out128,128) && memcmp(out128,secret48_out512.data(),128)==0);
        auto secret80=ph("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f404142434445464748494a4b4c4d4e4f");
        auto secret80_out=ph("848817766cb39c593e8c5787e8d06e206cfcd284ccb6d6c4743f5f61a775729f088bccc70d6d8ef031cfbc180428736d8bd78f7d626746970bbf244ff2ae3b21");
        expect("PRF256 secret80 output64",hgost_prf_tls_gost3411_2012_256(secret80.data(),secret80.size(),label2.data(),label2.size(),seed2.data(),seed2.size(),out128,64) && memcmp(out128,secret80_out.data(),64)==0);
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
        // 独立向量来源: libgcrypt 1.12 STRIBOG512 HMAC(key=00..1f, data=010203/空消息)。
        auto exp512_msg=ph("8cfde060d028976284ea27d4a5fa65c287944283eec241c4becd0c18acf91722478a7e384118b421e62cc454fa09ee8365066dccccf7c6e79188dacfc09b0421");
        auto exp512_empty=ph("cc247445b91f67823843202916a23dad57c824c3696f54e0e11035973a01120bf1bf86dd2a201f5a0e3e9aaecc44d75e79fbef7dd5ca164bc67c78d580f353ac");
        expect("hmac512 kat",hhmac_gost3411_2012_512_starts(&h512,key.data(),32)==0 && hhmac_gost3411_2012_512_update(&h512,msg,sizeof(msg))==0 && hhmac_gost3411_2012_512_finish(&h512)==0 && memcmp(h512.hash_result,exp512_msg.data(),64)==0);
        expect("hmac512 empty kat",hhmac_gost3411_2012_512_starts(&h512,key.data(),32)==0 && hhmac_gost3411_2012_512_update(&h512,NULL,0)==0 && hhmac_gost3411_2012_512_finish(&h512)==0 && memcmp(h512.hash_result,exp512_empty.data(),64)==0);
    }
    if(!hgost_test_acpkm_cases())
    {
        g_fails++;
    }
    return g_fails==0?0:1;
}
int main(void)
{
    int ret=hgost_test_core();
    printf("hgost_test: %s\n",ret==0?"ok":"failed");
    return ret;
}
