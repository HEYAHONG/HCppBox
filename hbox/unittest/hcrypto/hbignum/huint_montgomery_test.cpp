/*
 * hbox 单元测试
 * 测试固定宽度huint的CIOS Montgomery模幂正确性、边界与回退路径。
 */
#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <random>
#include <string>
#include <vector>
#include "hbox.h"

static bool huint_montgomery_test_g_ok=true;
static int huint_montgomery_test_g_fail_count=0;

static void huint_montgomery_test_check_impl(bool condition,const char *expr,const char *func,int line)
{
    if(!condition)
    {
        if(huint_montgomery_test_g_fail_count<64)
        {
            printf("huint_montgomery_test FAIL %s:%d: %s\r\n",func,line,expr);
        }
        huint_montgomery_test_g_fail_count++;
        huint_montgomery_test_g_ok=false;
    }
}

#define HUINT_MONTGOMERY_TEST_CHECK(expr) huint_montgomery_test_check_impl((expr),#expr,__func__,__LINE__)

static std::vector<uint8_t> huint_montgomery_test_hex_to_bytes(const char *hex)
{
    std::string text(hex);
    if(!text.empty() && text[0]=='0' && text.size()>1 && (text[1]=='x' || text[1]=='X'))
    {
        text=text.substr(2);
    }
    if((text.size()%2)!=0)
    {
        text="0"+text;
    }
    std::vector<uint8_t> bytes;
    bytes.reserve(text.size()/2);
    for(size_t i=0; i<text.size(); i+=2)
    {
        unsigned value=0;
        sscanf(text.c_str()+i,"%2x",&value);
        bytes.push_back((uint8_t)value);
    }
    return bytes;
}

static std::string huint_montgomery_test_bytes_to_hex(const uint8_t *bytes,size_t size)
{
    static const char digits[]="0123456789abcdef";
    size_t start=0;
    while(start<size && bytes[start]==0)
    {
        start++;
    }
    if(start==size)
    {
        return "0";
    }
    std::string result;
    result.reserve((size-start)*2);
    for(size_t i=start; i<size; i++)
    {
        if(i==start && ((bytes[i]>>4)&0xF)==0)
        {
            result.push_back(digits[bytes[i]&0xF]);
        }
        else
        {
            result.push_back(digits[(bytes[i]>>4)&0xF]);
            result.push_back(digits[bytes[i]&0xF]);
        }
    }
    return result;
}

#define HUINT_MONTGOMERY_TEST_DEFINE_FIXED_OPS(N) \
struct FixedOps##N \
{ \
    using type=huint##N##_t; \
    using state_type=huint##N##_state_t; \
    static constexpr size_t bits_count=N; \
    static void load(type *dst,const uint8_t *bytes,size_t bytes_count) { huint##N##_load(dst,bytes,bytes_count); } \
    static void load_be(type *dst,const uint8_t *bytes,size_t bytes_count) { huint##N##_load_be(dst,bytes,bytes_count); } \
    static void store(const type *src,uint8_t *bytes,size_t bytes_count) { huint##N##_store(const_cast<type *>(src),bytes,bytes_count); } \
    static void store_be(const type *src,uint8_t *bytes,size_t bytes_count) { huint##N##_store_be(const_cast<type *>(src),bytes,bytes_count); } \
    static void load_u32(type *dst,uint32_t value) { huint##N##_load_uint32(dst,value); } \
    static void load_u64(type *dst,uint64_t value) { huint##N##_load_uint64(dst,value); } \
    static uint64_t store_u64(const type *src) { uint64_t value=0; huint##N##_store_uint64(src,&value); return value; } \
    static void copy(type *dst,const type *src) { huint##N##_copy(dst,src); } \
    static bool is_zero(const type *src) { return huint##N##_t_is_zero(src); } \
    static bool is_one(const type *src) { return huint##N##_t_is_one(src); } \
    static int compare(const type *a,const type *b) { return huint##N##_compare(a,b); } \
    static bool bit(const type *src,size_t index) { return huint##N##_bit(src,index); } \
    static void power_mod(type *dst,const type *base,const type *exp,const type *mod) \
    { \
        type s0,s1,s2,s3; \
        huint##N##_power_mod(&s0,&s1,&s2,&s3,dst,base,exp,mod); \
    } \
    static void power_mod_with_stack(type *dst,const type *base,const type *exp,const type *mod) \
    { huint##N##_power_mod_with_stack(dst,base,exp,mod); } \
    static void power_mod_ext(state_type *state,type *dst,const type *base,const type *exp,const type *mod) \
    { huint##N##_power_mod_with_external_state(state,dst,base,exp,mod); } \
    static void power_mod_direct(type *s0,type *s1,type *s2,type *s3,type *dst,const type *base,const type *exp,const type *mod) \
    { huint##N##_power_mod(s0,s1,s2,s3,dst,base,exp,mod); } \
};

HUINT_MONTGOMERY_TEST_DEFINE_FIXED_OPS(128)
HUINT_MONTGOMERY_TEST_DEFINE_FIXED_OPS(160)
HUINT_MONTGOMERY_TEST_DEFINE_FIXED_OPS(256)
HUINT_MONTGOMERY_TEST_DEFINE_FIXED_OPS(512)
HUINT_MONTGOMERY_TEST_DEFINE_FIXED_OPS(1024)
HUINT_MONTGOMERY_TEST_DEFINE_FIXED_OPS(2048)
HUINT_MONTGOMERY_TEST_DEFINE_FIXED_OPS(8192)
HUINT_MONTGOMERY_TEST_DEFINE_FIXED_OPS(16384)

template<class Ops>
static void huint_montgomery_test_load_hex(typename Ops::type *dst,const char *hex)
{
    std::vector<uint8_t> bytes=huint_montgomery_test_hex_to_bytes(hex);
    std::vector<uint8_t> padded(Ops::bits_count/8,0);
    size_t copy_size=bytes.size()<padded.size()?bytes.size():padded.size();
    memcpy(padded.data()+(padded.size()-copy_size),bytes.data()+(bytes.size()-copy_size),copy_size);
    Ops::load_be(dst,padded.data(),padded.size());
}

template<class Ops>
static std::string huint_montgomery_test_fixed_hex(const typename Ops::type *src)
{
    std::vector<uint8_t> bytes(Ops::bits_count/8,0);
    Ops::store_be(src,bytes.data(),bytes.size());
    return huint_montgomery_test_bytes_to_hex(bytes.data(),bytes.size());
}

struct DynNumBlock
{
    std::vector<uint8_t> raw;
    huintdynamic_t *num=nullptr;
    explicit DynNumBlock(size_t bits)
    {
        raw.resize(huintdynamic_size(bits)+16);
        uintptr_t addr=((uintptr_t)raw.data()+15)&~(uintptr_t)15;
        size_t offset=(size_t)(addr-(uintptr_t)raw.data());
        num=huintdynamic_init(raw.data()+offset,raw.size()-offset,bits);
    }
};

struct DynStateBlock
{
    std::vector<uint8_t> raw;
    huintdynamic_state_t *state=nullptr;
    explicit DynStateBlock(size_t bits)
    {
        raw.resize(huintdynamic_state_size(bits)+16);
        uintptr_t addr=((uintptr_t)raw.data()+15)&~(uintptr_t)15;
        size_t offset=(size_t)(addr-(uintptr_t)raw.data());
        state=huintdynamic_state_init(raw.data()+offset,raw.size()-offset,bits);
    }
};

static std::string huint_montgomery_test_normalize_hex(const char *hex)
{
    std::string text(hex==NULL?"":hex);
    if(!text.empty() && text[0]=='0' && text.size()>1 && (text[1]=='x' || text[1]=='X'))
    {
        text=text.substr(2);
    }
    size_t start=0;
    while(start+1<text.size() && text[start]=='0')
    {
        start++;
    }
    return text.substr(start);
}

struct HuintMontgomeryKat
{
    const char *base;
    const char *exp;
    const char *mod;
    const char *expected;
};

template<class Ops>
static void huint_montgomery_test_run_kat(const HuintMontgomeryKat &kat)
{
    typename Ops::type base,exp,mod,dst,alias;
    huint_montgomery_test_load_hex<Ops>(&base,kat.base);
    huint_montgomery_test_load_hex<Ops>(&exp,kat.exp);
    huint_montgomery_test_load_hex<Ops>(&mod,kat.mod);
    std::string expected=huint_montgomery_test_normalize_hex(kat.expected);

    Ops::power_mod_with_stack(&dst,&base,&exp,&mod);
    HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==expected);

    {
        typename Ops::state_type state;
        Ops::power_mod_ext(&state,&dst,&base,&exp,&mod);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==expected);
    }
    Ops::power_mod(&dst,&base,&exp,&mod);
    HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==expected);

    /* dst别名各输入 */
    Ops::copy(&alias,&base);
    Ops::power_mod_with_stack(&alias,&alias,&exp,&mod);
    HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&alias)==expected);

    Ops::copy(&alias,&exp);
    Ops::power_mod_with_stack(&alias,&base,&alias,&mod);
    HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&alias)==expected);

    Ops::copy(&alias,&mod);
    Ops::power_mod_with_stack(&alias,&base,&exp,&alias);
    HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&alias)==expected);

    /* 与huintdynamic结果一致 */
    {
        size_t bytes_count=Ops::bits_count/8;
        std::vector<uint8_t> fb(bytes_count),fe(bytes_count),fm(bytes_count),fd(bytes_count);
        Ops::store(&base,fb.data(),fb.size());
        Ops::store(&exp,fe.data(),fe.size());
        Ops::store(&mod,fm.data(),fm.size());
        DynNumBlock db(Ops::bits_count),de(Ops::bits_count),dm(Ops::bits_count),dd(Ops::bits_count);
        DynStateBlock ds(Ops::bits_count);
        huintdynamic_load(db.num,fb.data(),fb.size());
        huintdynamic_load(de.num,fe.data(),fe.size());
        huintdynamic_load(dm.num,fm.data(),fm.size());
        huintdynamic_power_mod_with_external_state(ds.state,dd.num,db.num,de.num,dm.num);
        huintdynamic_store(dd.num,fd.data(),fd.size());
        std::vector<uint8_t> fixed_dst(bytes_count);
        Ops::store(&dst,fixed_dst.data(),fixed_dst.size());
        HUINT_MONTGOMERY_TEST_CHECK(memcmp(fd.data(),fixed_dst.data(),bytes_count)==0);
    }
}

static void huint_montgomery_test_python_kat(void)
{
    static const HuintMontgomeryKat kat128=
    {
        "0xfc4aec75eaaf0a271a18af0a2917e7cb",
        "0x98755695834fa219f11580d256e26450",
        "0xaa63b890a2db4910935756959e76769d",
        "0x3b6deebd63ea2c10c98e526feadf3ec1"
    };
    static const HuintMontgomeryKat kat160=
    {
        "0xf58fb2ce9ecea6b3a95568ff8fe95dafc9ea25a6",
        "0x00000000b1b5027bb4ee116a0ceb96da5ec50206",
        "0x9f4d0fa924be9474e3f607cfc1444f4c031a34e9",
        "0x0df7c60c39259b5b76fe7a030b974b1fecf95d00"
    };
    static const HuintMontgomeryKat kat256=
    {
        "0x878926d42215ec0ff73f9dad44e6791a974c072f69287513e3d44dc12c0203a7",
        "0x00000000000000000000000000000000a571b06a6c728631fea34482a0e369f7",
        "0x8f2e432df8ce6980d2700e5a3cda2dfe5b4f89d57991d90921aed1dcee8368cb",
        "0x76b04792f776adecb2729ad620aa3d75cbe597d84df91561afe943189137c772"
    };
    static const HuintMontgomeryKat kat512=
    {
        "0xbcd6d03cabff3ef98c04fd2741933be4cf4eec62febaa0f9a1b9e853f81a4fcb1abbed571931e8d3a6f642f74b013bdfb2ae4379c6969bbdb7629d56b84cc03c",
        "0x000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000a2263d7ce2ebd62f94999a12e84022c6",
        "0xdf93aae2aaf6a461e385ccdb14dadd63feea0640a157ddecf5b1f6837f95e998bfa0bc56028b38e9ec79c275dec2b4ad129820d02e7c2076c508dbc218e35925",
        "0xa98a082667a3a46f9952697ed5faeb48af1760b20f7e4dc5619def7e93d2353ae81447fdacbf16e66b5451b1727be1cb11ac1f43662ef9069e3a982e549e3031"
    };
    static const HuintMontgomeryKat kat1024=
    {
        "0xb14ea30255604a15165516aa33ae1423986304bb58cae1ddefeacd0c203e4d940d4f460744ffceb7c282f20002b46226d53ca155a64053f467b55af987eeb036863a52fe853e314e1fad2b1af6e18b5b9d3c8a07f3d7eb4713e65fe6c1a3a685382f970a474f61b79863a2f15328de23a77f8d6e1e38affc74f35bce5c98ead5",
        "0x00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000a4b4b3bf6d76a661d371a0992ad5dd35",
        "0xb2f9f08feeab02f49883d1cf83c573904662fe7e7e19527264da4e2a9304578d6bd1c620d40a308ea8820d9f738142508f1b0d6c12513d91d59d8da9029aac60404207c131aa7435aaf9ea9341ff81917d609a65a5765d20be6d1f652a30e0821fa44bee1d31e247c8a0782df53d8e2717bb5fe356f56368c0653538399f2e1b",
        "0xaacd1ccde9740bdfc210f2b94b4c270bd5d919d68f3e491b7043bf0f523691b3998ce8819cb4fc3c9e9e18d99247deb70787057c3d8dfaac5d2bbef1bd61e526f2b8c536c7ee03fdd0b51c93feee4949ea7760d16942d405fe2aa69468e259d4ca635180cd6ab84db9f1f4596763b85beeaac624ec9988b97bbd4abf032f632a"
    };
    static const HuintMontgomeryKat kat2048=
    {
        "0xedb10b0ac8b522c1d0c438b0be5653bf841ac4b71be37b8de735e1edaf55c6b15aa8df8ae29e97631499304a26137ac13ac33bcc45827c0c74a43b244cae6aeea20fc3765d217b8bbcd6868fb3c08dba0fbe4a7c10ce6b74e0de36bfe1cf083b83c09e18ffee62657996c3ffd2d959bb03e446e23e2b3e5fca11a479b7e08fe065a603e6b4c80459c894c4f3baa5dde3ec2d15f7a7fa5d8ed2a5c8c48dbccccc36142bd3a43f9c10f9ddb701a95761608ff3970d9ac4cb9a50959ec04cbc87b9f3873ac9aeaea8edb0b49e830985d1abed3cdd61f1bc159d26836e848b648cf777ca83786ea015e596cc58108b56cb28f67a3af878b08de790bb84d439f2e6e7",
        "0x000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000b40037ca597704b7fe98c008caee00eb",
        "0xc03fd81871adb0f8faf93fce6926460e84a8d7d32f23963989b38642da63db449289e07465d778406a3df6719b2483d7d5f9a80b4b59cf8ed762fd82f3ec059717b055d3c186d107c437c3118e41dbd1aca4758725eb60a5a6efa31b63b6f15f65ad246ed98a8a69aaeb98f53ea2251ca080b026e7fb3ab9cdd3dfb822c961c15adaf1a79672cbcc0b6166f9a72953206faad5577a9d8af4457558b3d992e4b39e89dcf1c8fec99caf91e75b3ea6582567adc2efaca864b086b349d7827b48cf5e91d38f467209ec595be340653ba4cce6023af03d55395f51398491202aa941b2a564a7e50d06e4f60286ca14967b845eaaf28577c5f74d19f3d141ce21ef71",
        "0x6039b083fa8264e1a7d13e8da9e80c932bb6f004cc90fa47f4739244f118b20b5b1ce36873e343e4e64ee1ac3b88e5d0f1fcf768c4013603f7ce8080d4189529e9ab1671c97daee611c3558e6f190cfeafb0a1258e3878a99e7a7c079c56206f098eb43dc1083bb70e79a93256c156b9dbcdbcaf631de0ded6332e0660f80697b4a85473d288efe059dd8bb9169e5f1044eafeb0f1a384470fd5b9ee59fefcb9cea63fe85752cdf46c67ec4efc4eef40c9d2bbe5d1f3231bf83a4c3095a49b5a672fd38fdf9e65be446379ca4a8aa2d63fd4e3c0b3fb49d70a3f999c1129d36ccdb94df5ce89e693cb0bd706af45483beb28e7d12ab21d155090db3f92decf34"
    };

    huint_montgomery_test_run_kat<FixedOps128>(kat128);
    huint_montgomery_test_run_kat<FixedOps160>(kat160);
    huint_montgomery_test_run_kat<FixedOps256>(kat256);
    huint_montgomery_test_run_kat<FixedOps512>(kat512);
    huint_montgomery_test_run_kat<FixedOps1024>(kat1024);
    huint_montgomery_test_run_kat<FixedOps2048>(kat2048);
}

template<class Ops>
static void huint_montgomery_test_random_cross(void)
{
    const size_t bytes_count=Ops::bits_count/8;
    std::mt19937_64 rng(0x4D4F4E54474F4D45ULL+(uint64_t)Ops::bits_count);
    for(size_t iter=0; iter<12; iter++)
    {
        std::vector<uint8_t> bb(bytes_count),mb(bytes_count),eb(bytes_count,0);
        for(size_t i=0; i<bytes_count; i++)
        {
            bb[i]=(uint8_t)(rng()&0xFF);
            mb[i]=(uint8_t)(rng()&0xFF);
        }
        if((iter%3)==0)
        {
            size_t keep=bytes_count/2;
            for(size_t i=keep; i<bytes_count; i++)
            {
                mb[i]=0;
                bb[i]=0;
            }
            mb[keep-1]|=0x80;
            bb[keep-1]&=0x7F;
        }
        else
        {
            mb[bytes_count-1]|=0x80;
            bb[bytes_count-1]&=0x7F;
        }
        if((iter%2)==0)
        {
            mb[0]|=1;
        }
        else
        {
            mb[0]&=(uint8_t)~1U;
            mb[1]|=1;
        }
        uint64_t exp_value=rng();
        if(exp_value==0)
        {
            exp_value=1;
        }
        for(size_t i=0; i<8 && i<bytes_count; i++)
        {
            eb[i]=(uint8_t)((exp_value>>(8*i))&0xFF);
        }

        typename Ops::type base,exp,mod,dst;
        Ops::load(&base,bb.data(),bb.size());
        Ops::load(&exp,eb.data(),eb.size());
        Ops::load(&mod,mb.data(),mb.size());

        DynNumBlock db(Ops::bits_count),de(Ops::bits_count),dm(Ops::bits_count),dd(Ops::bits_count);
        DynStateBlock ds(Ops::bits_count);
        huintdynamic_load(db.num,bb.data(),bb.size());
        huintdynamic_load(de.num,eb.data(),eb.size());
        huintdynamic_load(dm.num,mb.data(),mb.size());
        huintdynamic_power_mod_with_external_state(ds.state,dd.num,db.num,de.num,dm.num);
        std::vector<uint8_t> expected(bytes_count,0);
        huintdynamic_store(dd.num,expected.data(),expected.size());

        Ops::power_mod_with_stack(&dst,&base,&exp,&mod);
        std::vector<uint8_t> got(bytes_count,0);
        Ops::store(&dst,got.data(),got.size());
        HUINT_MONTGOMERY_TEST_CHECK(memcmp(got.data(),expected.data(),bytes_count)==0);

        {
            typename Ops::state_type state;
            Ops::power_mod_ext(&state,&dst,&base,&exp,&mod);
            std::fill(got.begin(),got.end(),0);
            Ops::store(&dst,got.data(),got.size());
            HUINT_MONTGOMERY_TEST_CHECK(memcmp(got.data(),expected.data(),bytes_count)==0);
        }
        Ops::power_mod(&dst,&base,&exp,&mod);
        std::fill(got.begin(),got.end(),0);
        Ops::store(&dst,got.data(),got.size());
        HUINT_MONTGOMERY_TEST_CHECK(memcmp(got.data(),expected.data(),bytes_count)==0);

        /* dst别名对应随机输入 */
        {
            typename Ops::type alias;
            if((iter%3)==0)
            {
                Ops::copy(&alias,&base);
                Ops::power_mod_with_stack(&alias,&alias,&exp,&mod);
            }
            else if((iter%3)==1)
            {
                Ops::copy(&alias,&exp);
                Ops::power_mod_with_stack(&alias,&base,&alias,&mod);
            }
            else
            {
                Ops::copy(&alias,&mod);
                Ops::power_mod_with_stack(&alias,&base,&exp,&alias);
            }
            std::fill(got.begin(),got.end(),0);
            Ops::store(&alias,got.data(),got.size());
            HUINT_MONTGOMERY_TEST_CHECK(memcmp(got.data(),expected.data(),bytes_count)==0);
        }
    }
}

template<class Ops>
static void huint_montgomery_test_edges(void)
{
    typename Ops::type base,exp,mod,dst;

    /* 0^0=0（保持旧语义）、0^n=0、n^0=1、模0/1 */
    Ops::load_u32(&base,0);
    Ops::load_u32(&exp,0);
    Ops::load_u32(&mod,7);
    Ops::power_mod_with_stack(&dst,&base,&exp,&mod);
    HUINT_MONTGOMERY_TEST_CHECK(Ops::is_zero(&dst));

    Ops::load_u32(&exp,5);
    Ops::power_mod_with_stack(&dst,&base,&exp,&mod);
    HUINT_MONTGOMERY_TEST_CHECK(Ops::is_zero(&dst));

    Ops::load_u32(&base,5);
    Ops::load_u32(&exp,0);
    Ops::power_mod_with_stack(&dst,&base,&exp,&mod);
    HUINT_MONTGOMERY_TEST_CHECK(Ops::store_u64(&dst)==1);

    Ops::load_u32(&mod,0);
    Ops::power_mod_with_stack(&dst,&base,&exp,&mod);
    HUINT_MONTGOMERY_TEST_CHECK(Ops::store_u64(&dst)==1);

    Ops::load_u32(&exp,5);
    Ops::power_mod_with_stack(&dst,&base,&exp,&mod);
    HUINT_MONTGOMERY_TEST_CHECK(Ops::is_zero(&dst));

    Ops::load_u32(&mod,1);
    Ops::power_mod_with_stack(&dst,&base,&exp,&mod);
    HUINT_MONTGOMERY_TEST_CHECK(Ops::is_zero(&dst));

    Ops::load_u32(&base,1);
    Ops::load_u32(&exp,0x1234567);
    Ops::load_u32(&mod,0x10001);
    Ops::power_mod_with_stack(&dst,&base,&exp,&mod);
    HUINT_MONTGOMERY_TEST_CHECK(Ops::store_u64(&dst)==1);

    /* 指数1与底数>=模数 */
    Ops::load_u32(&base,12345);
    Ops::load_u32(&exp,3);
    Ops::load_u32(&mod,97);
    Ops::power_mod_with_stack(&dst,&base,&exp,&mod);
    /* pow(12345,3,97)=19 */
    HUINT_MONTGOMERY_TEST_CHECK(Ops::store_u64(&dst)==19);

    Ops::load_u32(&exp,1);
    Ops::load_u32(&base,12345);
    Ops::load_u32(&mod,97);
    Ops::power_mod_with_stack(&dst,&base,&exp,&mod);
    HUINT_MONTGOMERY_TEST_CHECK(Ops::store_u64(&dst)==(12345%97));

    /* 高位前导零：单字模数3^65536 mod 65537=1 */
    Ops::load_u32(&base,3);
    Ops::load_u32(&exp,65536);
    Ops::load_u32(&mod,65537);
    Ops::power_mod_with_stack(&dst,&base,&exp,&mod);
    HUINT_MONTGOMERY_TEST_CHECK(Ops::store_u64(&dst)==1);

    /* 偶数模数回退 */
    Ops::load_u32(&base,12345);
    Ops::load_u32(&exp,7);
    Ops::load_u32(&mod,1000000);
    Ops::power_mod_with_stack(&dst,&base,&exp,&mod);
    /* pow(12345,7,1000000)=15625 */
    HUINT_MONTGOMERY_TEST_CHECK(Ops::store_u64(&dst)==15625);

    /* 奇数/偶数别名与状态别名 */
    huint_montgomery_test_load_hex<Ops>(&base,"0x123456789abcdef0");
    huint_montgomery_test_load_hex<Ops>(&exp,"0x123456789");
    huint_montgomery_test_load_hex<Ops>(&mod,"0xfffffffffffffffb");
    const char *odd_expected="49eec64ae867617b";
    const char *even_expected="135b6373f917df60";
    for(int which=0; which<5; which++)
    {
        if(which==0)
        {
            Ops::copy(&dst,&base);
            Ops::power_mod_with_stack(&dst,&dst,&exp,&mod);
            HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==odd_expected);
        }
        else if(which==1)
        {
            Ops::copy(&dst,&exp);
            Ops::power_mod_with_stack(&dst,&base,&dst,&mod);
            HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==odd_expected);
        }
        else if(which==2)
        {
            Ops::copy(&dst,&mod);
            Ops::power_mod_with_stack(&dst,&base,&exp,&dst);
            HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==odd_expected);
        }
        else if(which==3)
        {
            typename Ops::type state;
            Ops::power_mod_direct(&state,&state,&state,&state,&dst,&base,&exp,&mod);
            HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==odd_expected);
        }
        else
        {
            Ops::power_mod_direct(&base,&base,&base,&base,&dst,&base,&exp,&mod);
            HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==odd_expected);
        }
    }

    huint_montgomery_test_load_hex<Ops>(&mod,"0xfedcba9876543210");
    for(int which=0; which<4; which++)
    {
        if(which==0)
        {
            Ops::copy(&dst,&base);
            Ops::power_mod_with_stack(&dst,&dst,&exp,&mod);
            HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==even_expected);
        }
        else if(which==1)
        {
            Ops::copy(&dst,&exp);
            Ops::power_mod_with_stack(&dst,&base,&dst,&mod);
            HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==even_expected);
        }
        else if(which==2)
        {
            Ops::copy(&dst,&mod);
            Ops::power_mod_with_stack(&dst,&base,&exp,&dst);
            HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==even_expected);
        }
        else
        {
            typename Ops::type state;
            Ops::power_mod_direct(&state,&state,&state,&state,&dst,&base,&exp,&mod);
            HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==even_expected);
        }
    }
}

template<class Ops>
static void huint_montgomery_test_state_aliases(void)
{
    typename Ops::type base,exp,mod,dst;
    const char *expected="49eec64ae867617b";
    const char *base_hex="0x123456789abcdef0";
    const char *exp_hex="0x123456789";
    const char *mod_hex="0xfffffffffffffffb";
    huint_montgomery_test_load_hex<Ops>(&base,base_hex);
    huint_montgomery_test_load_hex<Ops>(&exp,exp_hex);
    huint_montgomery_test_load_hex<Ops>(&mod,mod_hex);

    /* 状态槽连续复用 */
    {
        typename Ops::type s0,s1,s2,s3;
        Ops::load_u32(&s0,0xdeadbeef);
        Ops::load_u32(&s1,0x12345678);
        Ops::load_u32(&s2,0x9abcdef0);
        Ops::load_u32(&s3,0x0f0f0f0f);
        Ops::power_mod_direct(&s0,&s1,&s2,&s3,&dst,&base,&exp,&mod);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==expected);

        typename Ops::type small_base,small_exp,small_mod;
        Ops::load_u32(&small_base,12345);
        Ops::load_u32(&small_exp,3);
        Ops::load_u32(&small_mod,97);
        Ops::power_mod_direct(&s0,&s1,&s2,&s3,&dst,&small_base,&small_exp,&small_mod);
        HUINT_MONTGOMERY_TEST_CHECK(Ops::store_u64(&dst)==19);

        Ops::power_mod_direct(&s0,&s1,&s2,&s3,&dst,&base,&exp,&mod);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==expected);

        typename Ops::state_type state;
        Ops::power_mod_ext(&state,&dst,&base,&exp,&mod);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==expected);
        Ops::power_mod_ext(&state,&dst,&small_base,&small_exp,&small_mod);
        HUINT_MONTGOMERY_TEST_CHECK(Ops::store_u64(&dst)==19);
        Ops::power_mod_ext(&state,&dst,&base,&exp,&mod);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==expected);
    }

    /* 状态槽之间部分重叠 */
    {
        typename Ops::type s0,s1,s2;
        Ops::power_mod_direct(&s0,&s0,&s1,&s2,&dst,&base,&exp,&mod);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==expected);
        Ops::power_mod_direct(&s0,&s1,&s0,&s2,&dst,&base,&exp,&mod);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==expected);
        Ops::power_mod_direct(&s0,&s1,&s2,&s0,&dst,&base,&exp,&mod);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==expected);
        Ops::power_mod_direct(&s0,&s0,&s0,&s2,&dst,&base,&exp,&mod);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==expected);
        Ops::power_mod_direct(&s0,&s0,&s0,&s0,&dst,&base,&exp,&mod);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==expected);
    }

    /* 状态槽与输入别名 */
    {
        typename Ops::type s0,s1,s2;
        Ops::power_mod_direct(&base,&s0,&s1,&s2,&dst,&base,&exp,&mod);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==expected);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&base)==huint_montgomery_test_normalize_hex(base_hex));

        huint_montgomery_test_load_hex<Ops>(&base,base_hex);
        Ops::power_mod_direct(&s0,&s1,&exp,&s2,&dst,&base,&exp,&mod);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==expected);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&exp)==huint_montgomery_test_normalize_hex(exp_hex));

        huint_montgomery_test_load_hex<Ops>(&exp,exp_hex);
        Ops::power_mod_direct(&s0,&mod,&s1,&s2,&dst,&base,&exp,&mod);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==expected);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&mod)==huint_montgomery_test_normalize_hex(mod_hex));

        huint_montgomery_test_load_hex<Ops>(&mod,mod_hex);
        Ops::power_mod_direct(&s0,&s1,&s2,&mod,&dst,&base,&exp,&mod);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&dst)==expected);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&mod)==huint_montgomery_test_normalize_hex(mod_hex));
    }

    /* 状态槽与输出别名 */
    {
        for(int which=0; which<4; which++)
        {
            typename Ops::type s0,s1,s2,s3,out;
            Ops::load_u32(&s0,0x11111111);
            Ops::load_u32(&s1,0x22222222);
            Ops::load_u32(&s2,0x33333333);
            Ops::load_u32(&s3,0x44444444);
            Ops::load_u32(&out,0x55555555);
            if(which==0)
            {
                Ops::power_mod_direct(&out,&s1,&s2,&s3,&out,&base,&exp,&mod);
            }
            else if(which==1)
            {
                Ops::power_mod_direct(&s0,&out,&s2,&s3,&out,&base,&exp,&mod);
            }
            else if(which==2)
            {
                Ops::power_mod_direct(&s0,&s1,&out,&s3,&out,&base,&exp,&mod);
            }
            else
            {
                Ops::power_mod_direct(&s0,&s1,&s2,&out,&out,&base,&exp,&mod);
            }
            HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&out)==expected);
        }
    }

    /* 独立状态槽下输出与各输入别名 */
    {
        typename Ops::type s0,s1,s2,s3,alias;
        Ops::copy(&alias,&base);
        Ops::power_mod_direct(&s0,&s1,&s2,&s3,&alias,&alias,&exp,&mod);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&alias)==expected);
        Ops::copy(&alias,&exp);
        Ops::power_mod_direct(&s0,&s1,&s2,&s3,&alias,&base,&alias,&mod);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&alias)==expected);
        Ops::copy(&alias,&mod);
        Ops::power_mod_direct(&s0,&s1,&s2,&s3,&alias,&base,&exp,&alias);
        HUINT_MONTGOMERY_TEST_CHECK(huint_montgomery_test_fixed_hex<Ops>(&alias)==expected);
    }
}

template<class Ops>
static void huint_montgomery_test_large_width(void)
{
    const size_t bytes_count=Ops::bits_count/8;
    std::mt19937_64 rng(0x4C4152474553544BULL+(uint64_t)Ops::bits_count);
    for(int iter=0; iter<2; iter++)
    {
        std::vector<uint8_t> bb(bytes_count),mb(bytes_count),eb(bytes_count,0);
        for(size_t i=0; i<bytes_count; i++)
        {
            bb[i]=(uint8_t)(rng()&0xFF);
            mb[i]=(uint8_t)(rng()&0xFF);
        }
        mb[bytes_count-1]|=0x80;
        if(iter==0)
        {
            mb[0]|=1;
            bb[bytes_count-1]&=0x7F;
        }
        else
        {
            mb[0]&=(uint8_t)~1U;
            mb[1]|=1;
            bb[bytes_count-1]|=0x80;
        }
        eb[0]=3;

        typename Ops::type base,exp,mod,dst;
        Ops::load(&base,bb.data(),bb.size());
        Ops::load(&exp,eb.data(),eb.size());
        Ops::load(&mod,mb.data(),mb.size());

        DynNumBlock db(Ops::bits_count),de(Ops::bits_count),dm(Ops::bits_count),dd(Ops::bits_count);
        DynStateBlock ds(Ops::bits_count);
        huintdynamic_load(db.num,bb.data(),bb.size());
        huintdynamic_load(de.num,eb.data(),eb.size());
        huintdynamic_load(dm.num,mb.data(),mb.size());
        huintdynamic_power_mod_with_external_state(ds.state,dd.num,db.num,de.num,dm.num);
        std::vector<uint8_t> expected(bytes_count,0);
        huintdynamic_store(dd.num,expected.data(),expected.size());

        std::vector<uint8_t> got(bytes_count,0);
        Ops::power_mod_with_stack(&dst,&base,&exp,&mod);
        Ops::store(&dst,got.data(),got.size());
        HUINT_MONTGOMERY_TEST_CHECK(memcmp(got.data(),expected.data(),bytes_count)==0);

        {
            typename Ops::state_type state;
            Ops::power_mod_ext(&state,&dst,&base,&exp,&mod);
            std::fill(got.begin(),got.end(),0);
            Ops::store(&dst,got.data(),got.size());
            HUINT_MONTGOMERY_TEST_CHECK(memcmp(got.data(),expected.data(),bytes_count)==0);
        }
        Ops::power_mod(&dst,&base,&exp,&mod);
        std::fill(got.begin(),got.end(),0);
        Ops::store(&dst,got.data(),got.size());
        HUINT_MONTGOMERY_TEST_CHECK(memcmp(got.data(),expected.data(),bytes_count)==0);

        {
            typename Ops::type s0,s1,s2,s3;
            Ops::power_mod_direct(&s0,&s1,&s2,&s3,&dst,&base,&exp,&mod);
            std::fill(got.begin(),got.end(),0);
            Ops::store(&dst,got.data(),got.size());
            HUINT_MONTGOMERY_TEST_CHECK(memcmp(got.data(),expected.data(),bytes_count)==0);
        }

        if(iter==0)
        {
            typename Ops::type alias;
            Ops::copy(&alias,&base);
            Ops::power_mod_with_stack(&alias,&alias,&exp,&mod);
            std::fill(got.begin(),got.end(),0);
            Ops::store(&alias,got.data(),got.size());
            HUINT_MONTGOMERY_TEST_CHECK(memcmp(got.data(),expected.data(),bytes_count)==0);
        }
        else
        {
            typename Ops::type alias;
            Ops::copy(&alias,&mod);
            Ops::power_mod_with_stack(&alias,&base,&exp,&alias);
            std::fill(got.begin(),got.end(),0);
            Ops::store(&alias,got.data(),got.size());
            HUINT_MONTGOMERY_TEST_CHECK(memcmp(got.data(),expected.data(),bytes_count)==0);
        }
    }
}

static void huint_montgomery_test_even_kat(void)
{
    /* Python生成的偶数模数向量 */
    const HuintMontgomeryKat even128=
    {
        "0x0123456789abcdef0fedcba987654321",
        "0x12345",
        "0xfedcba9876543210abcdef012345678e",
        "0xc6982cc60efd5f8afb1d07ca99635d95"
    };
    const HuintMontgomeryKat even160=
    {
        "0xdcba98765432100123456789abcdef0123456789",
        "0x123456789a",
        "0xdcba98765432100123456789abcdef012345678e",
        "0x10ef4810e3451c7822390a1493216016af62d8d9"
    };
    const HuintMontgomeryKat even256=
    {
        "0x8123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
        "0xabcdef123456789",
        "0xf0f0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0",
        "0xa8abf999e03a7020f9850ee55218d1b71a6a2b17c673bfa6ab74a821f1b9b1af"
    };
    const HuintMontgomeryKat large128=
    {
        "0xffffffffffffffffffffffffffffffff",
        "0x10203",
        "0xfffffffffffffffffffffffffffffffb",
        "0x7abcb22959aaa9ae92c0bfea5fbdc7b6"
    };
    huint_montgomery_test_run_kat<FixedOps128>(even128);
    huint_montgomery_test_run_kat<FixedOps160>(even160);
    huint_montgomery_test_run_kat<FixedOps256>(even256);
    huint_montgomery_test_run_kat<FixedOps128>(large128);
}

int huint_montgomery_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    huint_montgomery_test_g_ok=true;
    huint_montgomery_test_g_fail_count=0;
    huint_montgomery_test_python_kat();
    huint_montgomery_test_even_kat();
    huint_montgomery_test_edges<FixedOps128>();
    huint_montgomery_test_edges<FixedOps160>();
    huint_montgomery_test_edges<FixedOps256>();
    huint_montgomery_test_edges<FixedOps512>();
    huint_montgomery_test_edges<FixedOps1024>();
    huint_montgomery_test_edges<FixedOps2048>();
    huint_montgomery_test_edges<FixedOps8192>();
    huint_montgomery_test_edges<FixedOps16384>();
    huint_montgomery_test_state_aliases<FixedOps128>();
    huint_montgomery_test_state_aliases<FixedOps160>();
    huint_montgomery_test_state_aliases<FixedOps256>();
    huint_montgomery_test_state_aliases<FixedOps512>();
    huint_montgomery_test_state_aliases<FixedOps1024>();
    huint_montgomery_test_state_aliases<FixedOps2048>();
    huint_montgomery_test_large_width<FixedOps8192>();
    huint_montgomery_test_large_width<FixedOps16384>();
    huint_montgomery_test_random_cross<FixedOps128>();
    huint_montgomery_test_random_cross<FixedOps160>();
    huint_montgomery_test_random_cross<FixedOps256>();
    huint_montgomery_test_random_cross<FixedOps512>();
    huint_montgomery_test_random_cross<FixedOps1024>();
    huint_montgomery_test_random_cross<FixedOps2048>();
    if(huint_montgomery_test_g_ok)
    {
        printf("huint_montgomery_test ok\r\n");
        return 0;
    }
    printf("huint_montgomery_test failed: %d checks\r\n",huint_montgomery_test_g_fail_count);
    return 1;
}

int main(int argc,const char *argv[])
{
    return huint_montgomery_test(argc,argv);
}
