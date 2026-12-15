/*
 * hbox 单元测试
 * 测试huintdynamic动态大数的布局、容量、运算语义与边界条件。
 */
#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <array>
#include <random>
#include <string>
#include <vector>
#include "hbox.h"

static bool huintdynamic_test_g_ok=true;
static int huintdynamic_test_g_fail_count=0;

static size_t huintdynamic_test_expected_words_for_bits(size_t bits_count)
{
    if(bits_count<=128)
    {
        return 4;
    }
    size_t capacity_bits=bits_count+32;
    size_t words=capacity_bits/32;
    if((capacity_bits%32)!=0)
    {
        words++;
    }
    return words;
}

static size_t huintdynamic_test_requested_bits_for_capacity(size_t capacity_bits)
{
    if(capacity_bits<=128)
    {
        return capacity_bits;
    }
    return capacity_bits-32;
}

static constexpr size_t huintdynamic_test_size_for_bits(size_t bits_count)
{
    size_t word_bits=sizeof(uint32_t)*8;
    size_t words=HUINTDYNAMIC_FIXED_WORDS;
    if(bits_count>HUINTDYNAMIC_FIXED_WORDS*word_bits)
    {
        size_t capacity_bits=bits_count+word_bits;
        words=capacity_bits/word_bits;
        if((capacity_bits%word_bits)!=0)
        {
            words++;
        }
        if(words<HUINTDYNAMIC_FIXED_WORDS)
        {
            words=HUINTDYNAMIC_FIXED_WORDS;
        }
    }
    size_t raw_size=offsetof(huintdynamic_t,val)+words*sizeof(uint32_t);
    size_t align=alignof(huintdynamic_t);
    return (raw_size+align-1)/align*align;
}

static void huintdynamic_test_check_impl(bool condition,const char *expr,const char *func,int line)
{
    if(!condition)
    {
        if(huintdynamic_test_g_fail_count<64)
        {
            printf("huintdynamic_test FAIL %s:%d: %s\r\n",func,line,expr);
        }
        huintdynamic_test_g_fail_count++;
        huintdynamic_test_g_ok=false;
    }
}

#define HUINTDYNAMIC_TEST_CHECK(expr) huintdynamic_test_check_impl((expr),#expr,__func__,__LINE__)


static std::vector<uint8_t> huintdynamic_test_hex_to_bytes(const char *hex)
{
    std::string text(hex);
    if(!text.empty() && text[0]=='0' && text.size()>1 && (text[1]=='x' || text[1]=='X'))
    {
        text=text.substr(2);
    }
    if(text.size()%2!=0)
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

static std::string huintdynamic_test_bytes_to_hex(const uint8_t *bytes,size_t size)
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

static std::string huintdynamic_test_dyn_hex(const huintdynamic_t *num)
{
    size_t words=huintdynamic_words_count(num);
    std::vector<uint8_t> bytes(words*4,0);
    huintdynamic_store_be(const_cast<huintdynamic_t *>(num),bytes.data(),bytes.size());
    return huintdynamic_test_bytes_to_hex(bytes.data(),bytes.size());
}

static uint64_t huintdynamic_test_dyn_u64(const huintdynamic_t *num)
{
    uint64_t value=0;
    huintdynamic_store_uint64(num,&value);
    return value;
}

static void huintdynamic_test_dyn_load_hex(huintdynamic_t *num,const char *hex)
{
    std::vector<uint8_t> bytes=huintdynamic_test_hex_to_bytes(hex);
    huintdynamic_load_be(num,bytes.data(),bytes.size());
}

static void huintdynamic_test_check_hex(const huintdynamic_t *num,const char *expected,const char *tag,int line)
{
    std::vector<uint8_t> eb=huintdynamic_test_hex_to_bytes(expected);
    std::string expect=huintdynamic_test_bytes_to_hex(eb.data(),eb.size());
    std::string got=huintdynamic_test_dyn_hex(num);
    bool same=(expect==got);
    if(!same)
    {
        printf("huintdynamic_test HEX MISMATCH %s line %d: got=%s expected=%s\r\n",tag,line,got.c_str(),expect.c_str());
    }
    huintdynamic_test_check_impl(same,tag,__func__,line);
}

#define HUINTDYNAMIC_TEST_CHECK_HEX(num,expected) huintdynamic_test_check_hex((num),(expected),#num,__LINE__)

struct Dyn
{
    std::vector<uint8_t> storage;
    huintdynamic_t *ptr;
    explicit Dyn(size_t bits):storage(huintdynamic_size(bits)+alignof(huintdynamic_t)),ptr(NULL)
    {
        uint8_t *base=storage.data();
        size_t offset=0;
        while((((uintptr_t)(base+offset))%alignof(huintdynamic_t))!=0)
        {
            offset++;
        }
        ptr=huintdynamic_init(base+offset,storage.size()-offset,bits);
    }
    Dyn(const Dyn &)=delete;
    Dyn &operator=(const Dyn &)=delete;
    ~Dyn() {}
    huintdynamic_t *get() { return ptr; }
    const huintdynamic_t *get() const { return ptr; }
};

struct DynState
{
    std::vector<uint8_t> storage;
    huintdynamic_state_t *ptr;
    explicit DynState(size_t bits):storage(huintdynamic_state_size(bits)+alignof(huintdynamic_state_t)),ptr(NULL)
    {
        uint8_t *base=storage.data();
        size_t offset=0;
        while((((uintptr_t)(base+offset))%alignof(huintdynamic_state_t))!=0)
        {
            offset++;
        }
        ptr=huintdynamic_state_init(base+offset,storage.size()-offset,bits);
    }
    DynState(const DynState &)=delete;
    DynState &operator=(const DynState &)=delete;
    ~DynState() {}
    huintdynamic_state_t *get() { return ptr; }
    const huintdynamic_state_t *get() const { return ptr; }
};

static uint8_t *huintdynamic_test_align_ptr(uint8_t *base,size_t alignment)
{
    uintptr_t address=(uintptr_t)base;
    uintptr_t aligned=(address+alignment-1)/alignment*alignment;
    return (uint8_t *)aligned;
}

static void huintdynamic_test_layout_and_capacity(void)
{
    HUINTDYNAMIC_TEST_CHECK(HUINTDYNAMIC_FIXED_WORDS==4);
    HUINTDYNAMIC_TEST_CHECK(offsetof(huintdynamic_t,append_count)==0);
    HUINTDYNAMIC_TEST_CHECK(sizeof(((huintdynamic_t *)0)->val)/sizeof(uint32_t)==4);
    HUINTDYNAMIC_TEST_CHECK(offsetof(huintdynamic_t,val)==sizeof(size_t));

    static const size_t test_bits[]={0,1,32,33,128,129,255,256,300,512,6144,8192};
    for(size_t bits : test_bits)
    {
        size_t words=huintdynamic_test_expected_words_for_bits(bits);
        size_t raw=offsetof(huintdynamic_t,val)+words*4;
        size_t align=alignof(huintdynamic_t);
        size_t expected_size=(raw+align-1)/align*align;
        size_t size=huintdynamic_size(bits);
        HUINTDYNAMIC_TEST_CHECK(size==expected_size);
        HUINTDYNAMIC_TEST_CHECK(size!=0 && (size%align)==0);
        HUINTDYNAMIC_TEST_CHECK(size>=(offsetof(huintdynamic_t,val)+words*4));

        std::vector<uint8_t> storage(size+align,0xA5);
        huintdynamic_t *num=(huintdynamic_t *)huintdynamic_test_align_ptr(storage.data(),align);
        memset(num,0x5A,size);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_init(num,size,bits)==num);
        HUINTDYNAMIC_TEST_CHECK(num->append_count==words-HUINTDYNAMIC_FIXED_WORDS);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_words_count(num)==words);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_bits_count(num)==words*32);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_bits_count(num)>=128);
        uint32_t *values=(uint32_t *)(void *)((uint8_t *)num+offsetof(huintdynamic_t,val));
        for(size_t i=0; i<words; i++)
        {
            HUINTDYNAMIC_TEST_CHECK(values[i]==0);
        }
        values[words-1]=0x12345678U;
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_bit(num,(words*32)-1)==false);
        huintdynamic_bit_set(num,(words*32)-1);
        HUINTDYNAMIC_TEST_CHECK(values[words-1]==0x92345678U);
    }

    /* 明确的容量示例 */
    HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_expected_words_for_bits(129)==6);   /* 192位 */
    HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_expected_words_for_bits(255)==9);   /* 288位 */
    HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_expected_words_for_bits(256)==9);   /* 288位 */
    HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_expected_words_for_bits(300)==11);  /* 352位 */
    HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_expected_words_for_bits(512)==17);  /* 544位 */
    HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_expected_words_for_bits(6144)==193);/* 6176位 */
    HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_expected_words_for_bits(8192)==257);/* 8224位 */
    {
        alignas(huintdynamic_t) uint8_t example_buf[huintdynamic_test_size_for_bits(256)];
        HUINTDYNAMIC_TEST_CHECK(sizeof(example_buf)==huintdynamic_size(256));
        huintdynamic_t *example=huintdynamic_init(example_buf,sizeof(example_buf),256);
        HUINTDYNAMIC_TEST_CHECK(example!=NULL);
        if(example!=NULL)
        {
            HUINTDYNAMIC_TEST_CHECK(huintdynamic_words_count(example)==9);
            HUINTDYNAMIC_TEST_CHECK(huintdynamic_bits_count(example)==288);
            HUINTDYNAMIC_TEST_CHECK(example->append_count==5);
        }
    }

    /* bits=129 -> 6 words=192 bits, append_count=2 */
    {
        Dyn num(129);
        HUINTDYNAMIC_TEST_CHECK(num.get()!=NULL);
        HUINTDYNAMIC_TEST_CHECK(num.get()->append_count==2);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_words_count(num.get())==6);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_bits_count(num.get())==192);
        uint32_t *values=(uint32_t *)(void *)((uint8_t *)num.get()+offsetof(huintdynamic_t,val));
        HUINTDYNAMIC_TEST_CHECK(&values[5]==(uint32_t *)(void *)((uint8_t *)num.get()+offsetof(huintdynamic_t,val)+5*sizeof(uint32_t)));
        values[5]=0xA1B2C3D4U;
        uint8_t bytes[24]={0};
        huintdynamic_store(num.get(),bytes,sizeof(bytes));
        uint32_t tail=0;
        memcpy(&tail,bytes+20,4);
        HUINTDYNAMIC_TEST_CHECK(tail==0xA1B2C3D4U);
    }

    /* 溢出与非法容量 */
    HUINTDYNAMIC_TEST_CHECK(huintdynamic_size(SIZE_MAX)==0);
    HUINTDYNAMIC_TEST_CHECK(huintdynamic_size(SIZE_MAX-1)==0);
    HUINTDYNAMIC_TEST_CHECK(huintdynamic_size(SIZE_MAX-16)==0);
    HUINTDYNAMIC_TEST_CHECK(huintdynamic_size(SIZE_MAX-31)==0);
    HUINTDYNAMIC_TEST_CHECK(huintdynamic_size((SIZE_MAX-32))!=0 || sizeof(size_t)<8);
    {
        alignas(huintdynamic_t) huintdynamic_t dummy;
        memset(&dummy,0xCC,sizeof(dummy));
        size_t before=dummy.append_count;
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_init(&dummy,sizeof(dummy),SIZE_MAX)==NULL);
        HUINTDYNAMIC_TEST_CHECK(dummy.append_count==before);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_init(&dummy,sizeof(dummy),SIZE_MAX-31)==NULL);
        HUINTDYNAMIC_TEST_CHECK(dummy.append_count==before);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_init(NULL,256,128)==NULL);
        /* 缓冲区不足/未对齐均失败且不写 */
        uint8_t small_raw[256];
        memset(small_raw,0xA5,sizeof(small_raw));
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_init(small_raw,huintdynamic_size(129)-1,129)==NULL);
        for(size_t i=0;i<sizeof(small_raw);i++)
        {
            HUINTDYNAMIC_TEST_CHECK(small_raw[i]==0xA5);
        }
        std::vector<uint8_t> aligned_buf(huintdynamic_size(129)+alignof(huintdynamic_t)+16,0xA5);
        uint8_t *aligned_base=huintdynamic_test_align_ptr(aligned_buf.data(),alignof(huintdynamic_t));
        /* 非法对齐 */
        uint8_t misaligned[512];
        memset(misaligned,0x5A,sizeof(misaligned));
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_init(misaligned+1,sizeof(misaligned)-1,129)==NULL);
        bool misaligned_untouched=true;
        for(size_t i=0;i<sizeof(misaligned);i++)
        {
            if(misaligned[i]!=0x5A)
            {
                misaligned_untouched=false;
                break;
            }
        }
        HUINTDYNAMIC_TEST_CHECK(misaligned_untouched);
        /* 成功初始化且不越界写 */
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_init(aligned_base,huintdynamic_size(129),129)!=NULL);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_init(aligned_base,huintdynamic_size(129)-1,129)==NULL);
        uint8_t *guard=aligned_base+huintdynamic_size(129);
        bool guard_ok=true;
        for(size_t i=0;i<8;i++)
        {
            if(guard[i]!=0xA5)
            {
                guard_ok=false;
                break;
            }
        }
        HUINTDYNAMIC_TEST_CHECK(guard_ok);
        size_t words=huintdynamic_words_count((huintdynamic_t *)aligned_base);
        HUINTDYNAMIC_TEST_CHECK(words==6);
    }
    HUINTDYNAMIC_TEST_CHECK(huintdynamic_state_size(SIZE_MAX)==0);
    HUINTDYNAMIC_TEST_CHECK(huintdynamic_state_size(SIZE_MAX-1)==0);
    HUINTDYNAMIC_TEST_CHECK(huintdynamic_state_size(SIZE_MAX-16)==0);
    HUINTDYNAMIC_TEST_CHECK(huintdynamic_state_size(SIZE_MAX-32)==0);
    HUINTDYNAMIC_TEST_CHECK(huintdynamic_state_init(NULL,256,128)==NULL);
    {
        alignas(huintdynamic_state_t) huintdynamic_state_t dummy;
        memset(&dummy,0xCC,sizeof(dummy));
        size_t before=dummy.state[0].append_count;
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_state_init(&dummy,sizeof(dummy),SIZE_MAX)==NULL);
        HUINTDYNAMIC_TEST_CHECK(dummy.state[0].append_count==before);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_state_init(&dummy,huintdynamic_state_size(129)-1,129)==NULL);
        HUINTDYNAMIC_TEST_CHECK(dummy.state[0].append_count==before);
        uint8_t misaligned_state[2048];
        memset(misaligned_state,0x5A,sizeof(misaligned_state));
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_state_init(misaligned_state+1,sizeof(misaligned_state)-1,129)==NULL);
        bool untouched=true;
        for(size_t i=0;i<sizeof(misaligned_state);i++)
        {
            if(misaligned_state[i]!=0x5A)
            {
                untouched=false;
                break;
            }
        }
        HUINTDYNAMIC_TEST_CHECK(untouched);
    }

    /* 用户缓冲区初始化 */
    {
        alignas(huintdynamic_t) uint8_t buffer[huintdynamic_test_size_for_bits(512)];
        HUINTDYNAMIC_TEST_CHECK(sizeof(buffer)==huintdynamic_size(512));
        memset(buffer,0x5A,sizeof(buffer));
        huintdynamic_t *created=huintdynamic_init(buffer,sizeof(buffer),512);
        HUINTDYNAMIC_TEST_CHECK(created==(huintdynamic_t *)buffer);
        if(created!=NULL)
        {
            HUINTDYNAMIC_TEST_CHECK(created->append_count==huintdynamic_test_expected_words_for_bits(512)-4);
            HUINTDYNAMIC_TEST_CHECK(created->append_count==13);
            HUINTDYNAMIC_TEST_CHECK(huintdynamic_words_count(created)==17);
            HUINTDYNAMIC_TEST_CHECK(huintdynamic_bits_count(created)==544);
            uint32_t *values=(uint32_t *)(void *)((uint8_t *)created+offsetof(huintdynamic_t,val));
            for(size_t i=0; i<17; i++)
            {
                HUINTDYNAMIC_TEST_CHECK(values[i]==0);
            }
            huintdynamic_load_uint32(created,0x12345678U);
        }
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_words_count(NULL)==0);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_bits_count(NULL)==0);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_size(0)==huintdynamic_size(128));
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_size(1)==huintdynamic_size(128));
    }

    /* state 块连续且同宽 */
    {
        const size_t bits=300;
        size_t block_size=huintdynamic_size(bits);
        size_t total_size=huintdynamic_state_size(bits);
        HUINTDYNAMIC_TEST_CHECK(block_size!=0);
        HUINTDYNAMIC_TEST_CHECK(total_size==block_size*8);
        std::vector<uint8_t> state_storage(total_size+alignof(huintdynamic_state_t)+16,0xA5);
        huintdynamic_state_t *state=(huintdynamic_state_t *)huintdynamic_test_align_ptr(state_storage.data(),alignof(huintdynamic_state_t));
        size_t state_storage_size=state_storage.size()-(size_t)((uint8_t *)state-state_storage.data());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_state_init(state,state_storage_size,bits)==state);
        if(state!=NULL)
        {
            uint8_t *base=(uint8_t *)state;
            for(size_t i=0; i<8; i++)
            {
                huintdynamic_t *block=(huintdynamic_t *)(void *)(base+i*block_size);
                HUINTDYNAMIC_TEST_CHECK(block->append_count==(huintdynamic_words_count(block)-4));
                HUINTDYNAMIC_TEST_CHECK(huintdynamic_words_count(block)==11);
                HUINTDYNAMIC_TEST_CHECK(huintdynamic_bits_count(block)==352);
                uint32_t *values=(uint32_t *)(void *)((uint8_t *)block+offsetof(huintdynamic_t,val));
                for(size_t j=0; j<11; j++)
                {
                    HUINTDYNAMIC_TEST_CHECK(values[j]==0);
                }
                values[0]=0x100U+(uint32_t)i;
            }
            for(size_t i=0; i<8; i++)
            {
                huintdynamic_t *block=(huintdynamic_t *)(void *)(base+i*block_size);
                uint32_t *values=(uint32_t *)(void *)((uint8_t *)block+offsetof(huintdynamic_t,val));
                HUINTDYNAMIC_TEST_CHECK(values[0]==0x100U+(uint32_t)i);
            }
        }
    }

    /* state_init raw buffer */
    {
        size_t bits=129;
        size_t total=huintdynamic_state_size(bits);
        size_t align=alignof(huintdynamic_t);
        HUINTDYNAMIC_TEST_CHECK(total!=0);
        std::vector<uint8_t> buffer(total+align,0x5A);
        huintdynamic_state_t *state=(huintdynamic_state_t *)huintdynamic_test_align_ptr(buffer.data(),align);
        size_t available=buffer.size()-(size_t)((uint8_t *)state-buffer.data());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_state_init(state,available,bits)==state);
        size_t block_size=huintdynamic_size(bits);
        for(size_t i=0; i<8; i++)
        {
            huintdynamic_t *block=(huintdynamic_t *)(void *)((uint8_t *)state+i*block_size);
            HUINTDYNAMIC_TEST_CHECK(block->append_count==2);
            HUINTDYNAMIC_TEST_CHECK(huintdynamic_words_count(block)==6);
        }
    }
}

static void huintdynamic_test_python_kat(void)
{
    struct Kat
    {
        size_t bits;
        const char *a;
        const char *b;
        const char *m;
        const char *exp;
        const char *add;
        const char *sub;
        const char *mul;
        const char *div;
        const char *mod;
        const char *power;
        const char *power_mod;
        const char *gcd;
        const char *shl;
        const char *shr;
        const char *root2;
        const char *root3;
    };
    static const Kat kats[]=
    {
        {
            256,
            "0xfedcba987654321000112233445566778899aabbccddeeff0123456789abcdef",
            "0x123456789abcdeffedcba9876543210a5a5a5a55a5a5a5a0f0f0f0ff0f0f0f0",
            "0xf0e0d0c0b0a090807060504030201000ffffffffffffffffffffffffffffffff",
            "0x10001",
            "0xfffffffffffffffffeeddccbbaa998882e3f506127384959103254777a9cbedf",
            "0xfdb97530eca864200134679ace013466e2f40516728394a4f214365798badcff",
            "0x626c9206fd991cafac0127ad0ad38fc0b5fb407bd57f28e7867564442312010",
            "0xe0",
            "0x10feeddccbbaa997e697a8ba0cbdcee031d3f61774b6d8fbef",
            "0x53cc2f79736208dc30082063759ceacb977a245e75863bc27c90c325cf1bcdef",
            "0xe87de47547f402fb272431eef593cc1f05ee6c867c615f69b6915be6037ed389",
            "0xff",
            "0xca864200022446688aaccef1133557799bbddfe02468acf13579bde000000000",
            "0x7f6e5d4c3b2a190800089119a22ab33bc44cd55de66ef77f8091a2b",
            "0xff6e33c7bdd7c55836e8bfb33f96d8cd",
            "0x2841f5b2998ff0eab0a1d0"
        },
        {
            512,
            "0x8123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef012345b9241522ef0123456789abcdef0123456789abcdef0123456789abcdef",
            "0x7edcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210",
            "0xf0f0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0",
            "0x123456789",
            "0x519a6954ffffffffffffffffffffffffffffffffffffffffffffffffff",
            "0x2468acf13579bde02468acf13579bde02468acf13579bde02468acf13579bde02468b20adc0f0de02468acf13579bde02468acf13579bde02468acf13579bdf",
            "0x93f43fd5441349f3f09b6d44b139e5c1cd429ab41e60818fa9e9c8238b871d5d8690f541bb1d098668e87db10b145554458fab20783af1222236d88fe5618cf0",
            "0x1",
            "0x2468acf13579bde02468acf13579bde02468acf13579bde02468acf13579bde02468b20adc0f0de02468acf13579bde02468acf13579bde02468acf13579bdf",
            "0xa9268fbfb488cf00644cc5b4429f2ec802078ed858cc3f8ec9a85e9db5ff4a537890a870b5d24d1f382158b79687b596ff0ec86a4527dd7c78ab191780e4a16f",
            "0x51551e1278213a3334e4fb6108f0c23bd37ea073f1216b9e94c4b9fa24119954fb03ce8b7309e739f2afc4085c80abe780e6d95e65aa01fc3592141f661293ef",
            "0x1",
            "0x468acf13579bde02468acf13579bde02468b72482a45de02468acf13579bde02468acf13579bde02468acf13579bde0000000000000000000000000000000000",
            "0x4091a2b3c4d5e6f78091a2b3c4d5e6f78091a2b3c4d5e6f78091a2b3c4d5e6f78091a2dc920a91778091a2b3c4d5e6",
            "0xb5d274417c11919fc60076a8a0cb861d79577e722e3d4cbf0c8018793dc5f55d",
            "0x50df877cc91746509051e49254402bf17c6e395b1e8"
        }
    };

    for(const Kat &kat : kats)
    {
        size_t req=huintdynamic_test_requested_bits_for_capacity(kat.bits);
        Dyn a(req),b(req),m(req),exp(req);
        Dyn d1(req),d2(req),d3(req),d4(req),d5(req),d6(req);
        huintdynamic_test_dyn_load_hex(a.get(),kat.a);
        huintdynamic_test_dyn_load_hex(b.get(),kat.b);
        huintdynamic_test_dyn_load_hex(m.get(),kat.m);
        huintdynamic_test_dyn_load_hex(exp.get(),kat.exp);

        huintdynamic_add(d1.get(),a.get(),b.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(d1.get(),kat.add);
        huintdynamic_sub(d1.get(),a.get(),b.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(d1.get(),kat.sub);
        huintdynamic_mul(d5.get(),d1.get(),a.get(),b.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(d1.get(),kat.mul);
        {
            DynState state(req);
            huintdynamic_div_with_external_state(state.get(),d2.get(),d1.get(),a.get(),b.get());
            HUINTDYNAMIC_TEST_CHECK_HEX(d1.get(),kat.div);
            HUINTDYNAMIC_TEST_CHECK_HEX(d2.get(),kat.mod);
            huintdynamic_div(d2.get(),d3.get(),d4.get(),d1.get(),a.get(),b.get());
            HUINTDYNAMIC_TEST_CHECK_HEX(d1.get(),kat.div);
            HUINTDYNAMIC_TEST_CHECK_HEX(d2.get(),kat.mod);
        }

        {
            DynState state(req);
            huintdynamic_power_with_external_state(state.get(),d1.get(),a.get(),exp.get());
            HUINTDYNAMIC_TEST_CHECK_HEX(d1.get(),kat.power);
            huintdynamic_power(d2.get(),d3.get(),d4.get(),d1.get(),a.get(),exp.get());
            HUINTDYNAMIC_TEST_CHECK_HEX(d1.get(),kat.power);

            huintdynamic_power_mod_with_external_state(state.get(),d1.get(),a.get(),exp.get(),m.get());
            HUINTDYNAMIC_TEST_CHECK_HEX(d1.get(),kat.power_mod);
            huintdynamic_power_mod(d2.get(),d3.get(),d4.get(),d5.get(),d1.get(),a.get(),exp.get(),m.get());
            HUINTDYNAMIC_TEST_CHECK_HEX(d1.get(),kat.power_mod);
        }
        /* 双倍宽度state用于幂取模，乘积不溢出 */
        {
            DynState state(huintdynamic_test_requested_bits_for_capacity(kat.bits*2));
            huintdynamic_power_mod_with_external_state(state.get(),d1.get(),a.get(),exp.get(),m.get());
            HUINTDYNAMIC_TEST_CHECK_HEX(d1.get(),kat.power_mod);
        }

        {
            DynState state(req);
            huintdynamic_gcd(state.get(),d1.get(),a.get(),b.get());
            HUINTDYNAMIC_TEST_CHECK_HEX(d1.get(),kat.gcd);
        }

        {
            size_t shift_bits=(kat.bits==512)?137:37;
            huintdynamic_left_shift(d1.get(),a.get(),shift_bits);
            HUINTDYNAMIC_TEST_CHECK_HEX(d1.get(),kat.shl);
            huintdynamic_right_shift(d1.get(),a.get(),shift_bits);
            HUINTDYNAMIC_TEST_CHECK_HEX(d1.get(),kat.shr);
        }

        {
            DynState state(req);
            huintdynamic_root_with_external_state(state.get(),d1.get(),a.get(),2);
            HUINTDYNAMIC_TEST_CHECK_HEX(d1.get(),kat.root2);
            huintdynamic_root(d2.get(),d3.get(),d4.get(),d5.get(),d6.get(),d1.get(),a.get(),2);
            HUINTDYNAMIC_TEST_CHECK_HEX(d1.get(),kat.root2);
            huintdynamic_root_with_external_state(state.get(),d1.get(),a.get(),3);
            HUINTDYNAMIC_TEST_CHECK_HEX(d1.get(),kat.root3);
        }
    }

    /* 独立Python十进制向量 */
    {
        Dyn a(256);
        huintdynamic_test_dyn_load_hex(a.get(),"0xfedcba987654321000112233445566778899aabbccddeeff0123456789abcdef");
        const char *expected="115277457729594790111025348937737024040203731273018290403601426240668319862255";
        DynState state(256);
        size_t count=huintdynamic_dec_number_count(state.get(),a.get());
        HUINTDYNAMIC_TEST_CHECK(count==strlen(expected));
        std::string digits;
        for(size_t i=0; i<count; i++)
        {
            size_t digit=huintdynamic_dec_number(state.get(),a.get(),count-i-1);
            HUINTDYNAMIC_TEST_CHECK(digit<=9);
            digits.push_back((char)('0'+digit));
        }
        HUINTDYNAMIC_TEST_CHECK(digits==expected);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_dec_number(state.get(),a.get(),count)==0);
    }
}

template<size_t N>
struct FixedOps;

#define HUINTDYNAMIC_TEST_DEFINE_FIXED_OPS(N) \
template<> struct FixedOps<N> \
{ \
    using type=huint##N##_t; \
    using state_type=huint##N##_state_t; \
    static void huintdynamic_test_load(type *num,const uint8_t *bytes,size_t bytes_count) { huint##N##_load(num,bytes,bytes_count); } \
    static void huintdynamic_test_load_be(type *num,const uint8_t *bytes,size_t bytes_count) { huint##N##_load_be(num,bytes,bytes_count); } \
    static void huintdynamic_test_store(type *num,uint8_t *bytes,size_t bytes_count) { huint##N##_store(num,bytes,bytes_count); } \
    static void huintdynamic_test_store_be(type *num,uint8_t *bytes,size_t bytes_count) { huint##N##_store_be(num,bytes,bytes_count); } \
    static void huintdynamic_test_load_u32(type *num,uint32_t v) { huint##N##_load_uint32(num,v); } \
    static void huintdynamic_test_load_u64(type *num,uint64_t v) { huint##N##_load_uint64(num,v); } \
    static uint32_t huintdynamic_test_store_u32(const type *num) { uint32_t v=0; huint##N##_store_uint32(num,&v); return v; } \
    static uint64_t huintdynamic_test_store_u64(const type *num) { uint64_t v=0; huint##N##_store_uint64(num,&v); return v; } \
    static void huintdynamic_test_copy(type *dst,const type *src) { huint##N##_copy(dst,src); } \
    static void huintdynamic_test_bitwise_not(type *dst,const type *src) { huint##N##_bitwise_not(dst,src); } \
    static void huintdynamic_test_bitwise_and(type *dst,const type *a,const type *b) { huint##N##_bitwise_and(dst,a,b); } \
    static void huintdynamic_test_bitwise_or(type *dst,const type *a,const type *b) { huint##N##_bitwise_or(dst,a,b); } \
    static void huintdynamic_test_bitwise_xor(type *dst,const type *a,const type *b) { huint##N##_bitwise_xor(dst,a,b); } \
    static int huintdynamic_test_compare(const type *a,const type *b) { return huint##N##_compare(a,b); } \
    static void huintdynamic_test_complement(type *dst,const type *src) { huint##N##_complement(dst,src); } \
    static void huintdynamic_test_left_shift(type *dst,const type *src,size_t bits) { huint##N##_left_shift(dst,src,bits); } \
    static void huintdynamic_test_right_shift(type *dst,const type *src,size_t bits) { huint##N##_right_shift(dst,src,bits); } \
    static void huintdynamic_test_bit_set(type *dst,size_t bits) { huint##N##_bit_set(dst,bits); } \
    static void huintdynamic_test_bit_clear(type *dst,size_t bits) { huint##N##_bit_clear(dst,bits); } \
    static bool huintdynamic_test_bit(const type *dst,size_t bits) { return huint##N##_bit(dst,bits); } \
    static size_t huintdynamic_test_clz(const type *dst) { return huint##N##_clz(dst); } \
    static size_t huintdynamic_test_ctz(const type *dst) { return huint##N##_ctz(dst); } \
    static bool huintdynamic_test_is_zero(const type *src) { return huint##N##_t_is_zero(src); } \
    static bool huintdynamic_test_is_one(const type *src) { return huint##N##_t_is_one(src); } \
    static void huintdynamic_test_add(type *dst,const type *a,const type *b) { huint##N##_add(dst,a,b); } \
    static void huintdynamic_test_sub(type *dst,const type *a,const type *b) { huint##N##_sub(dst,a,b); } \
    static void huintdynamic_test_mul(type *dst,const type *a,const type *b) { type st; huint##N##_mul(&st,dst,a,b); } \
    static void huintdynamic_test_mul_ext(state_type *st,type *dst,const type *a,const type *b) { huint##N##_mul_with_external_state(st,dst,a,b); } \
    static void huintdynamic_test_div(type *mod,type *quot,const type *a,const type *b) \
    { type s1,s2; huint##N##_div(mod,&s1,&s2,quot,a,b); } \
    static void huintdynamic_test_div_ext(state_type *st,type *mod,type *quot,const type *a,const type *b) { huint##N##_div_with_external_state(st,mod,quot,a,b); } \
    static void huintdynamic_test_power(type *dst,const type *a,const type *b) \
    { type s0,s1,s2; huint##N##_power(&s0,&s1,&s2,dst,a,b); } \
    static void huintdynamic_test_power_ext(state_type *st,type *dst,const type *a,const type *b) { huint##N##_power_with_external_state(st,dst,a,b); } \
    static void huintdynamic_test_root(type *dst,const type *src,size_t index) \
    { type s0,s1,s2,s3,s4; huint##N##_root(&s0,&s1,&s2,&s3,&s4,dst,src,index); } \
    static void huintdynamic_test_root_ext(state_type *st,type *dst,const type *src,size_t index) { huint##N##_root_with_external_state(st,dst,src,index); } \
    static void huintdynamic_test_power_mod(type *dst,const type *a,const type *b,const type *m) \
    { type s0,s1,s2,s3; huint##N##_power_mod(&s0,&s1,&s2,&s3,dst,a,b,m); } \
    static void huintdynamic_test_power_mod_ext(state_type *st,type *dst,const type *a,const type *b,const type *m) { huint##N##_power_mod_with_external_state(st,dst,a,b,m); } \
    static void huintdynamic_test_gcd(state_type *st,type *dst,const type *a,const type *b) { huint##N##_gcd(st,dst,a,b); } \
    static size_t huintdynamic_test_dec_count(state_type *st,const type *src) { return huint##N##_dec_number_count(st,src); } \
    static size_t huintdynamic_test_dec_digit(state_type *st,const type *src,size_t index) { return huint##N##_dec_number(st,src,index); } \
};

HUINTDYNAMIC_TEST_DEFINE_FIXED_OPS(128)
HUINTDYNAMIC_TEST_DEFINE_FIXED_OPS(256)
HUINTDYNAMIC_TEST_DEFINE_FIXED_OPS(512)
HUINTDYNAMIC_TEST_DEFINE_FIXED_OPS(1024)

template<size_t N>
static void huintdynamic_test_cross_fixed(void)
{
    using Ops=FixedOps<N>;
    using type=typename Ops::type;
    using state_type=typename Ops::state_type;
    std::mt19937_64 rng(0x5EED0000ULL+((uint64_t)N));
    const size_t bytes_count=N/8;

    type fa,fb,fd,fm,fq,ftmp;
    state_type fstate;
    size_t req=huintdynamic_test_requested_bits_for_capacity(N);
    Dyn da(req),db(req),dd(req),dm(req),dq(req),dtmp(req);
    Dyn s0(req),s1(req),s2(req),s3(req),s4(req);
    DynState dstate(req),dstate_big(huintdynamic_test_requested_bits_for_capacity(N*2));

    auto dyn_bytes=[&](huintdynamic_t *num,uint8_t *out)
    {
        memset(out,0,bytes_count);
        huintdynamic_store(num,out,bytes_count);
    };
    auto fixed_bytes=[&](type *num,uint8_t *out)
    {
        memset(out,0,bytes_count);
        Ops::huintdynamic_test_store(num,out,bytes_count);
    };
    auto check_same=[&](huintdynamic_t *d,type *f,const char *tag,int line)
    {
        std::vector<uint8_t> db(bytes_count,0);
        std::vector<uint8_t> fb(bytes_count,0);
        dyn_bytes(d,db.data());
        fixed_bytes(f,fb.data());
        bool same=(memcmp(db.data(),fb.data(),bytes_count)==0);
        if(!same)
        {
            printf("huintdynamic_test CROSS MISMATCH N=%zu %s line %d: got=%s expected=%s\r\n",
                   N,tag,line,huintdynamic_test_bytes_to_hex(db.data(),db.size()).c_str(),huintdynamic_test_bytes_to_hex(fb.data(),fb.size()).c_str());
        }
        huintdynamic_test_check_impl(same,tag,__func__,line);
    };
#define HUINTDYNAMIC_TEST_CROSS_CHECK(d,f,tag) check_same((d),(f),(tag),__LINE__)
    auto random_bytes=[&](uint8_t *out,size_t count)
    {
        for(size_t i=0; i<count; i++)
        {
            out[i]=(uint8_t)(rng()&0xFF);
        }
    };

    const int iterations=(N<=256)?16:8;
    for(int iter=0; iter<iterations; iter++)
    {
        std::vector<uint8_t> ba(bytes_count),bb(bytes_count);
        if(iter==0)
        {
            for(size_t i=0; i<bytes_count; i++)
            {
                ba[i]=(uint8_t)(i*37+11);
                bb[i]=(uint8_t)(0xFF-i*13);
            }
        }
        else
        {
            random_bytes(ba.data(),bytes_count);
            random_bytes(bb.data(),bytes_count);
        }
        Ops::huintdynamic_test_load(&fa,ba.data(),bytes_count);
        Ops::huintdynamic_test_load(&fb,bb.data(),bytes_count);
        huintdynamic_load(da.get(),ba.data(),bytes_count);
        huintdynamic_load(db.get(),bb.data(),bytes_count);

        Ops::huintdynamic_test_add(&fd,&fa,&fb);
        huintdynamic_add(dd.get(),da.get(),db.get());
        HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"add");
        Ops::huintdynamic_test_sub(&fd,&fa,&fb);
        huintdynamic_sub(dd.get(),da.get(),db.get());
        HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"sub");
        Ops::huintdynamic_test_bitwise_not(&fd,&fa);
        huintdynamic_bitwise_not(dd.get(),da.get());
        HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"bitwise_not");
        Ops::huintdynamic_test_bitwise_and(&fd,&fa,&fb);
        huintdynamic_bitwise_and(dd.get(),da.get(),db.get());
        HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"bitwise_and");
        Ops::huintdynamic_test_bitwise_or(&fd,&fa,&fb);
        huintdynamic_bitwise_or(dd.get(),da.get(),db.get());
        HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"bitwise_or");
        Ops::huintdynamic_test_bitwise_xor(&fd,&fa,&fb);
        huintdynamic_bitwise_xor(dd.get(),da.get(),db.get());
        HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"bitwise_xor");
        Ops::huintdynamic_test_complement(&fd,&fa);
        huintdynamic_complement(dd.get(),da.get());
        HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"complement");
        Ops::huintdynamic_test_copy(&fd,&fa);
        huintdynamic_copy(dd.get(),da.get());
        HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"copy");

        HUINTDYNAMIC_TEST_CHECK(Ops::huintdynamic_test_compare(&fa,&fb)==huintdynamic_compare(da.get(),db.get()));
        HUINTDYNAMIC_TEST_CHECK(Ops::huintdynamic_test_clz(&fa)==huintdynamic_clz(da.get()));
        HUINTDYNAMIC_TEST_CHECK(Ops::huintdynamic_test_ctz(&fa)==huintdynamic_ctz(da.get()));
        HUINTDYNAMIC_TEST_CHECK(Ops::huintdynamic_test_is_zero(&fa)==huintdynamic_t_is_zero(da.get()));
        HUINTDYNAMIC_TEST_CHECK(Ops::huintdynamic_test_is_one(&fa)==huintdynamic_t_is_one(da.get()));

        size_t shift=(size_t)(rng()%(N+7));
        Ops::huintdynamic_test_left_shift(&fd,&fa,shift);
        huintdynamic_left_shift(dd.get(),da.get(),shift);
        HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"left_shift");
        Ops::huintdynamic_test_right_shift(&fd,&fa,shift);
        huintdynamic_right_shift(dd.get(),da.get(),shift);
        HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"right_shift");

        size_t bit_index=(size_t)(rng()%(N+9));
        Ops::huintdynamic_test_copy(&fd,&fa);
        huintdynamic_copy(dd.get(),da.get());
        Ops::huintdynamic_test_bit_set(&fd,bit_index);
        huintdynamic_bit_set(dd.get(),bit_index);
        HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"bit_set");
        Ops::huintdynamic_test_bit_clear(&fd,bit_index);
        huintdynamic_bit_clear(dd.get(),bit_index);
        HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"bit_clear");
        HUINTDYNAMIC_TEST_CHECK(Ops::huintdynamic_test_bit(&fa,bit_index)==huintdynamic_bit(da.get(),bit_index));

        Ops::huintdynamic_test_mul(&fd,&fa,&fb);
        huintdynamic_mul(s0.get(),dd.get(),da.get(),db.get());
        HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"mul");
        huintdynamic_mul_with_external_state(dstate.get(),dd.get(),da.get(),db.get());
        HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"mul_with_external_state");

        if(!Ops::huintdynamic_test_is_zero(&fb))
        {
            Ops::huintdynamic_test_div(&fm,&fq,&fa,&fb);
            huintdynamic_div(s0.get(),s1.get(),s2.get(),dd.get(),da.get(),db.get());
            HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fq,"div_quot");
            HUINTDYNAMIC_TEST_CROSS_CHECK(s0.get(),&fm,"div_mod");
            huintdynamic_div_with_external_state(dstate.get(),dm.get(),dd.get(),da.get(),db.get());
            HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fq,"div_ext_quot");
            HUINTDYNAMIC_TEST_CROSS_CHECK(dm.get(),&fm,"div_ext_mod");
        }

        Ops::huintdynamic_test_gcd(&fstate,&fd,&fa,&fb);
        huintdynamic_gcd(dstate.get(),dd.get(),da.get(),db.get());
        HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"gcd");

        {
            uint8_t exp_small[bytes_count];
            memset(exp_small,0,sizeof(exp_small));
            uint64_t exp_value=rng()%20;
            memcpy(exp_small, &exp_value, sizeof(uint64_t)<bytes_count?sizeof(uint64_t):bytes_count);
            Ops::huintdynamic_test_load(&ftmp,exp_small,bytes_count);
            huintdynamic_load(dtmp.get(),exp_small,bytes_count);
            Ops::huintdynamic_test_power(&fd,&fa,&ftmp);
            huintdynamic_power(s0.get(),s1.get(),s2.get(),dd.get(),da.get(),dtmp.get());
            HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"power");
            huintdynamic_power_with_external_state(dstate.get(),dd.get(),da.get(),dtmp.get());
            HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"power_with_external_state");

            uint64_t mod_value=(rng()%0xFFFF)+2;
            uint64_t base_value=rng()%0xFFFFFFFFULL;
            uint8_t base_bytes[bytes_count],mod_bytes[bytes_count];
            memset(base_bytes,0,sizeof(base_bytes));
            memset(mod_bytes,0,sizeof(mod_bytes));
            memcpy(base_bytes,&base_value,sizeof(base_value)<bytes_count?sizeof(base_value):bytes_count);
            memcpy(mod_bytes,&mod_value,sizeof(mod_value)<bytes_count?sizeof(mod_value):bytes_count);
            Ops::huintdynamic_test_load(&fa,base_bytes,bytes_count);
            huintdynamic_load(da.get(),base_bytes,bytes_count);
            Ops::huintdynamic_test_load(&fm,mod_bytes,bytes_count);
            huintdynamic_load(dm.get(),mod_bytes,bytes_count);
            Ops::huintdynamic_test_power_mod(&fd,&fa,&ftmp,&fm);
            huintdynamic_power_mod(s0.get(),s1.get(),s2.get(),s3.get(),dd.get(),da.get(),dtmp.get(),dm.get());
            HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"power_mod");
            huintdynamic_power_mod_with_external_state(dstate.get(),dd.get(),da.get(),dtmp.get(),dm.get());
            HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"power_mod_with_external_state");

            /* 恢复随机a给后续root/dec等使用 */
            Ops::huintdynamic_test_load(&fa,ba.data(),bytes_count);
            huintdynamic_load(da.get(),ba.data(),bytes_count);
        }

        /* root使用较小位宽避免固定宽度幂溢出导致实现差异，同时覆盖非零结果 */
        {
            std::vector<uint8_t> small_bytes=ba;
            for(size_t i=bytes_count/2; i<bytes_count; i++)
            {
                small_bytes[i]=0;
            }
            Ops::huintdynamic_test_load(&fa,small_bytes.data(),bytes_count);
            huintdynamic_load(da.get(),small_bytes.data(),bytes_count);
            size_t idx_values[]={2,3,5};
            size_t index=idx_values[iter%3];
            Ops::huintdynamic_test_root(&fd,&fa,index);
            huintdynamic_root(s0.get(),s1.get(),s2.get(),s3.get(),s4.get(),dd.get(),da.get(),index);
            HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"root");
            huintdynamic_root_with_external_state(dstate.get(),dd.get(),da.get(),index);
            HUINTDYNAMIC_TEST_CROSS_CHECK(dd.get(),&fd,"root_with_external_state");
        }

        /* load_be/store_be 及超长字节 */
        if(iter==0)
        {
            std::vector<uint8_t> long_bytes(bytes_count+9);
            random_bytes(long_bytes.data(),long_bytes.size());
            Ops::huintdynamic_test_load_be(&fa,long_bytes.data(),long_bytes.size());
            huintdynamic_load_be(da.get(),long_bytes.data(),long_bytes.size());
            HUINTDYNAMIC_TEST_CROSS_CHECK(da.get(),&fa,"load_be_overlong");
            std::vector<uint8_t> out_fixed(long_bytes.size(),0),out_dyn(long_bytes.size(),0);
            Ops::huintdynamic_test_store_be(&fa,out_fixed.data(),out_fixed.size());
            huintdynamic_store_be(da.get(),out_dyn.data(),out_dyn.size());
            HUINTDYNAMIC_TEST_CHECK(out_fixed==out_dyn);

            std::vector<uint8_t> short_bytes(bytes_count+3,0);
            Ops::huintdynamic_test_load_be(&fa,short_bytes.data(),short_bytes.size());
            huintdynamic_load_be(da.get(),short_bytes.data(),short_bytes.size());
            HUINTDYNAMIC_TEST_CROSS_CHECK(da.get(),&fa,"load_be_overlong_zero");

            Ops::huintdynamic_test_load(&fa,long_bytes.data(),long_bytes.size());
            huintdynamic_load(da.get(),long_bytes.data(),long_bytes.size());
            HUINTDYNAMIC_TEST_CROSS_CHECK(da.get(),&fa,"load_overlong");
            std::vector<uint8_t> out_fixed2(long_bytes.size(),0),out_dyn2(long_bytes.size(),0);
            Ops::huintdynamic_test_store(&fa,out_fixed2.data(),out_fixed2.size());
            huintdynamic_store(da.get(),out_dyn2.data(),out_dyn2.size());
            HUINTDYNAMIC_TEST_CHECK(out_fixed2==out_dyn2);

            uint32_t u32=0x92345678U;
            uint64_t u64=0x0123456789ABCDEFULL;
            Ops::huintdynamic_test_load_u32(&fa,u32);
            huintdynamic_load_uint32(da.get(),u32);
            uint32_t dyn_u32=0;
            huintdynamic_store_uint32(da.get(),&dyn_u32);
            HUINTDYNAMIC_TEST_CHECK(Ops::huintdynamic_test_store_u32(&fa)==dyn_u32);
            HUINTDYNAMIC_TEST_CROSS_CHECK(da.get(),&fa,"load_uint32");
            Ops::huintdynamic_test_load_u64(&fa,u64);
            huintdynamic_load_uint64(da.get(),u64);
            HUINTDYNAMIC_TEST_CROSS_CHECK(da.get(),&fa,"load_uint64");
            uint64_t got64=0;
            huintdynamic_store_uint64(da.get(),&got64);
            HUINTDYNAMIC_TEST_CHECK(Ops::huintdynamic_test_store_u64(&fa)==got64);
        }
    }

    /* 十进制打印交叉比对：屏蔽最高2位避免固定宽度10^k溢出 */
    {
        std::vector<uint8_t> dec_bytes(bytes_count);
        random_bytes(dec_bytes.data(),bytes_count);
        dec_bytes[bytes_count-1]&=(uint8_t)(0x3F);
        Ops::huintdynamic_test_load(&fa,dec_bytes.data(),bytes_count);
        huintdynamic_load(da.get(),dec_bytes.data(),bytes_count);
        size_t fcount=Ops::huintdynamic_test_dec_count(&fstate,&fa);
        size_t dcount=huintdynamic_dec_number_count(dstate.get(),da.get());
        HUINTDYNAMIC_TEST_CHECK(fcount==dcount);
        for(size_t i=0; dcount<1000 && i<dcount; i++)
        {
            size_t fdigit=Ops::huintdynamic_test_dec_digit(&fstate,&fa,dcount-i-1);
            size_t ddigit=huintdynamic_dec_number(dstate.get(),da.get(),dcount-i-1);
            HUINTDYNAMIC_TEST_CHECK(fdigit==ddigit);
        }
    }
#undef HUINTDYNAMIC_TEST_CROSS_CHECK
}

static void huintdynamic_test_boundaries_and_aliasing(void)
{
    /* 非对齐位数与截断/扩展 */
    {
        Dyn a(129),b(160),d(128),st0(huintdynamic_test_requested_bits_for_capacity(192));
        HUINTDYNAMIC_TEST_CHECK(a.get()->append_count==2);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_bits_count(a.get())==192);
        HUINTDYNAMIC_TEST_CHECK(b.get()->append_count==2);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_bits_count(b.get())==192);
        huintdynamic_load_uint64(a.get(),0x1122334455667788ULL);
        huintdynamic_bit_set(a.get(),159);
        huintdynamic_load_uint64(b.get(),0xAABBCCDDEEFF0011ULL);
        huintdynamic_load_uint32(d.get(),0xDEADBEEFU);

        /* 源超宽截断到目标128位 */
        huintdynamic_add(d.get(),a.get(),b.get());
        uint64_t sum=0;
        huintdynamic_store_uint64(d.get(),&sum);
        HUINTDYNAMIC_TEST_CHECK(sum==(0x1122334455667788ULL+0xAABBCCDDEEFF0011ULL));
        HUINTDYNAMIC_TEST_CHECK(d.get()->append_count==0);

        /* 目标较宽，源补0 */
        huintdynamic_add(st0.get(),a.get(),b.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_words_count(st0.get())==6);
        uint32_t *words=(uint32_t *)(void *)((uint8_t *)st0.get()+offsetof(huintdynamic_t,val));
        HUINTDYNAMIC_TEST_CHECK(words[4]==0x80000000U && words[5]==0);

        /* store_be 超长高位置零，load_be超长丢弃高位 */
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_bits_count(a.get())==192);
        uint8_t be[27];
        memset(be,0xEE,sizeof(be));
        huintdynamic_store_be(a.get(),be,sizeof(be));
        for(size_t i=0;i<sizeof(be)-24;i++)
        {
            HUINTDYNAMIC_TEST_CHECK(be[i]==0);
        }
        uint8_t longbe[24];
        for(size_t i=0;i<sizeof(longbe);i++)
        {
            longbe[i]=(uint8_t)(i+1);
        }
        huintdynamic_load_be(d.get(),longbe,sizeof(longbe));
        uint8_t out[20];
        memset(out,0,sizeof(out));
        huintdynamic_store_be(d.get(),out,sizeof(out));
        HUINTDYNAMIC_TEST_CHECK(out[0]==0 && out[1]==0 && out[2]==0 && out[3]==0);
        HUINTDYNAMIC_TEST_CHECK(memcmp(out+4,longbe+(sizeof(longbe)-sizeof(out)+4),sizeof(out)-4)==0);
        /* load_be 超长丢弃高位，因此低16字节应来自输入尾部且store_be高位置零 */

        /* store小端超长不越界写 */
        Dyn cap128(128);
        huintdynamic_load_uint32(cap128.get(),0x12345678U);
        std::vector<uint8_t> out_le(18,0xCC);
        huintdynamic_store(cap128.get(),out_le.data(),out_le.size());
        HUINTDYNAMIC_TEST_CHECK(out_le[16]==0xCC && out_le[17]==0xCC);
    }

    /* div 0: quotient=0 remainder=0 */
    {
        Dyn a(128),zero(128),dst(128),mod(128),st(128),st1(128),st2(128);
        DynState ext(128);
        huintdynamic_load_uint32(a.get(),123456);
        huintdynamic_load_uint32(zero.get(),0);
        huintdynamic_load_uint32(dst.get(),999);
        huintdynamic_load_uint32(mod.get(),777);
        huintdynamic_div(st.get(),st1.get(),st2.get(),dst.get(),a.get(),zero.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(dst.get())=="0");
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(st.get())=="0");
        huintdynamic_load_uint32(dst.get(),999);
        huintdynamic_div_with_external_state(ext.get(),mod.get(),dst.get(),a.get(),zero.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(dst.get())=="0");
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(mod.get())=="0");
    }

    /* 0^0 / 0^n / n^0 / 0取模 */
    {
        Dyn zero(128),base(128),exp(128),d(128),m(128);
        DynState state(128);
        huintdynamic_load_uint32(zero.get(),0);
        huintdynamic_load_uint32(base.get(),7);
        huintdynamic_load_uint32(exp.get(),0);
        huintdynamic_load_uint32(m.get(),13);
        huintdynamic_power_with_external_state(state.get(),d.get(),zero.get(),zero.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())=="0");
        huintdynamic_load_uint32(exp.get(),5);
        huintdynamic_power_with_external_state(state.get(),d.get(),zero.get(),exp.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())=="0");
        huintdynamic_load_uint32(exp.get(),0);
        huintdynamic_power_with_external_state(state.get(),d.get(),base.get(),exp.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())=="1");
        huintdynamic_power_mod_with_external_state(state.get(),d.get(),zero.get(),zero.get(),m.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())=="0");
        huintdynamic_power_mod_with_external_state(state.get(),d.get(),base.get(),exp.get(),m.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())=="1");
        /* 模幂大于工作宽度的乘积：3^100 mod (2^127-1)正确 */
        {
            Dyn big(128);
            huintdynamic_load_uint64(m.get(),0xFFFFFFFFFFFFFFFFULL);
            huintdynamic_load_uint64(big.get(),0xFFFFFFFFFFFFFFFFULL);
            huintdynamic_load_uint32(exp.get(),20);
            /* 设置m=2^64-1 */
            huintdynamic_power_mod_with_external_state(state.get(),d.get(),big.get(),exp.get(),m.get());
            /* (2^64-1)^20 mod (2^64-1) = 0 */
            HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())=="0");
        }
        {
            /* 模幂乘积超过单倍宽度： (2^64-1)^2 mod (2^64+13) 使用256位状态验证 */
            Dyn base2(128),exp2(128),mod2(128),dst2(128);
            huintdynamic_load_uint64(base2.get(),0xFFFFFFFFFFFFFFFFULL);
            huintdynamic_load_uint32(exp2.get(),2);
            huintdynamic_load_uint64(mod2.get(),0xFFFFFFFFFFFFFFF5ULL); /* 2^64-11 */
            DynState st2(256);
            huintdynamic_power_mod_with_external_state(st2.get(),dst2.get(),base2.get(),exp2.get(),mod2.get());
            /* (2^64-1) mod (2^64-11) = 10，10^2 = 100 */
            HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_u64(dst2.get())==100);
        }
    }

    /* 移位0/>=位数、非对齐位 */
    {
        Dyn a(129),d(129);
        huintdynamic_load_uint64(a.get(),0x123456789ABCDEF0ULL);
        huintdynamic_left_shift(d.get(),a.get(),0);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())==huintdynamic_test_dyn_hex(a.get()));
        huintdynamic_right_shift(d.get(),a.get(),0);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())==huintdynamic_test_dyn_hex(a.get()));
        huintdynamic_left_shift(d.get(),a.get(),160);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())!="0"); /* 129位请求->192位容量，160位仍在容量内 */
        huintdynamic_left_shift(d.get(),a.get(),192);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())=="0");
        huintdynamic_left_shift(d.get(),a.get(),SIZE_MAX);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())=="0");
        huintdynamic_right_shift(d.get(),a.get(),192);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())=="0");
        huintdynamic_right_shift(d.get(),a.get(),SIZE_MAX);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())=="0");
    }

    /* 别名测试 */
    {
        Dyn a(256),b(256),d(256);
        huintdynamic_test_dyn_load_hex(a.get(),"0x123456789abcdef0fedcba98765432100123456789abcdef");
        huintdynamic_test_dyn_load_hex(b.get(),"0xfedcba9876543210abcdef0123456789");
        Dyn a_backup(256),b_backup(256);
        huintdynamic_copy(a_backup.get(),a.get());
        huintdynamic_copy(b_backup.get(),b.get());

        Dyn expect(256);
        huintdynamic_add(expect.get(),a.get(),b.get());
        huintdynamic_copy(d.get(),a.get());
        huintdynamic_add(d.get(),d.get(),b.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())==huintdynamic_test_dyn_hex(expect.get()));
        huintdynamic_copy(d.get(),b.get());
        huintdynamic_add(d.get(),a.get(),d.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())==huintdynamic_test_dyn_hex(expect.get()));

        huintdynamic_sub(expect.get(),a.get(),b.get());
        huintdynamic_copy(d.get(),a.get());
        huintdynamic_sub(d.get(),d.get(),b.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())==huintdynamic_test_dyn_hex(expect.get()));

        DynState state(256);
        huintdynamic_mul_with_external_state(state.get(),expect.get(),a.get(),b.get());
        huintdynamic_copy(d.get(),a.get());
        huintdynamic_mul_with_external_state(state.get(),d.get(),d.get(),b.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())==huintdynamic_test_dyn_hex(expect.get()));
        huintdynamic_copy(d.get(),b.get());
        huintdynamic_mul_with_external_state(state.get(),d.get(),a.get(),d.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())==huintdynamic_test_dyn_hex(expect.get()));

        Dyn q1(256),q2(256),m(256);
        huintdynamic_div_with_external_state(state.get(),m.get(),q1.get(),a.get(),b.get());
        huintdynamic_copy(d.get(),a.get());
        huintdynamic_div_with_external_state(state.get(),q2.get(),d.get(),d.get(),b.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())==huintdynamic_test_dyn_hex(q1.get()));
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(q2.get())==huintdynamic_test_dyn_hex(m.get()));

        /* bitwise xor 自身为0 */
        huintdynamic_copy(d.get(),a.get());
        huintdynamic_bitwise_xor(d.get(),d.get(),d.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())=="0");

        /* copy 不同宽度截断/补零 */
        Dyn tiny(128),wide(512);
        huintdynamic_copy(tiny.get(),a.get());
        uint64_t small64=0;
        huintdynamic_store_uint64(tiny.get(),&small64);
        uint64_t a64=0;
        huintdynamic_store_uint64(a.get(),&a64);
        HUINTDYNAMIC_TEST_CHECK(small64==a64);
        huintdynamic_load_uint32(wide.get(),0x11);
        huintdynamic_copy(wide.get(),tiny.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(wide.get())==huintdynamic_test_dyn_hex(tiny.get()));

        /* compare 不同宽度 */
        Dyn small2(128),wide2(256);
        huintdynamic_load_uint32(small2.get(),5);
        huintdynamic_load_uint32(wide2.get(),5);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_compare(small2.get(),wide2.get())==0);
        huintdynamic_load_uint32(wide2.get(),6);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_compare(small2.get(),wide2.get())==-1);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_compare(wide2.get(),small2.get())==1);
    }

    /* 跨位宽赋值：128<->256<->512及129(192位容量)<->256(288位容量) */
    {
        Dyn d128(128),d256(256),d512(512);
        Dyn init129(129),init256(256);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_bits_count(d128.get())==128);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_bits_count(d256.get())==288);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_bits_count(d512.get())==544);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_bits_count(init129.get())==192);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_bits_count(init256.get())==288);

        uint8_t src_bytes[32];
        for(size_t i=0;i<sizeof(src_bytes);i++)
        {
            src_bytes[i]=(uint8_t)(i*7+3);
        }
        huintdynamic_load(d256.get(),src_bytes,sizeof(src_bytes));
        huintdynamic_t src_snapshot=*d256.get();
        std::vector<uint8_t> src_words(huintdynamic_words_count(d256.get())*4);
        huintdynamic_store(d256.get(),src_words.data(),src_words.size());

        /* 窄->宽：高位补0 */
        huintdynamic_load_uint32(d128.get(),0xDEADBEEFU);
        huintdynamic_copy(d128.get(),d256.get());
        uint8_t out128[16]={0};
        huintdynamic_store(d128.get(),out128,sizeof(out128));
        HUINTDYNAMIC_TEST_CHECK(memcmp(out128,src_bytes,sizeof(out128))==0);
        /* 源未改变 */
        HUINTDYNAMIC_TEST_CHECK(d256.get()->append_count==src_snapshot.append_count);
        std::vector<uint8_t> after_words(src_words.size());
        huintdynamic_store(d256.get(),after_words.data(),after_words.size());
        HUINTDYNAMIC_TEST_CHECK(after_words==src_words);

        /* 宽->窄：按目标截断 */
        /* 使用d512作为源，填充超过128位的高位数据 */
        huintdynamic_load(d512.get(),src_bytes,sizeof(src_bytes));
        huintdynamic_bit_set(d512.get(),511);
        uint8_t d512_before[68];
        huintdynamic_store(d512.get(),d512_before,sizeof(d512_before));
        huintdynamic_copy(d128.get(),d512.get());
        huintdynamic_store(d128.get(),out128,sizeof(out128));
        HUINTDYNAMIC_TEST_CHECK(memcmp(out128,src_bytes,sizeof(out128))==0);
        uint8_t d512_after[68];
        huintdynamic_store(d512.get(),d512_after,sizeof(d512_after));
        HUINTDYNAMIC_TEST_CHECK(memcmp(d512_before,d512_after,sizeof(d512_before))==0);

        /* 宽->更宽：高位补0且低位保持 */
        huintdynamic_copy(d512.get(),d256.get());
        std::vector<uint8_t> out512(huintdynamic_words_count(d512.get())*4,0xEE);
        huintdynamic_store(d512.get(),out512.data(),out512.size());
        HUINTDYNAMIC_TEST_CHECK(memcmp(out512.data(),src_bytes,sizeof(src_bytes))==0);
        bool high_zero=true;
        for(size_t i=sizeof(src_bytes);i<out512.size();i++)
        {
            if(out512[i]!=0) high_zero=false;
        }
        HUINTDYNAMIC_TEST_CHECK(high_zero);

        /* 不同bits_count产生的不同容量：129(192) <-> 256(288) */
        huintdynamic_load(d256.get(),src_bytes,sizeof(src_bytes));
        huintdynamic_copy(init129.get(),d256.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_bits_count(init129.get())==192);
        uint8_t out192[24]={0};
        huintdynamic_store(init129.get(),out192,sizeof(out192));
        HUINTDYNAMIC_TEST_CHECK(memcmp(out192,src_bytes,sizeof(out192))==0);
        /* 反向赋值：将init129值(已按192位截断)复制到init256，高位补0 */
        huintdynamic_copy(init256.get(),init129.get());
        std::vector<uint8_t> out288(huintdynamic_words_count(init256.get())*4,0xEE);
        huintdynamic_store(init256.get(),out288.data(),out288.size());
        HUINTDYNAMIC_TEST_CHECK(memcmp(out288.data(),src_bytes,sizeof(out192))==0);
        bool tail_zero=true;
        for(size_t i=sizeof(out192);i<out288.size();i++)
        {
            if(out288[i]!=0) tail_zero=false;
        }
        HUINTDYNAMIC_TEST_CHECK(tail_zero);
    }

    /* NULL 安全 */
    {
        Dyn src(128),dst(128),mod(128),st(128),st1(128),st2(128),st3(128),st4(128);
        DynState est(128);
        huintdynamic_load_uint32(src.get(),0x12345678U);
        huintdynamic_load_uint32(dst.get(),0xABCDEF01U);
        huintdynamic_load_uint32(mod.get(),0x55U);
        std::string backup=huintdynamic_test_dyn_hex(dst.get());
        std::string backup_mod=huintdynamic_test_dyn_hex(mod.get());
        uint8_t bytes[16]={0};
        uint32_t u32=0;
        uint64_t u64=0;

        HUINTDYNAMIC_TEST_CHECK(huintdynamic_size(0)!=0);
        huintdynamic_load(NULL,bytes,sizeof(bytes));
        huintdynamic_load(dst.get(),NULL,sizeof(bytes));
        huintdynamic_load_be(NULL,bytes,sizeof(bytes));
        huintdynamic_load_be(dst.get(),NULL,sizeof(bytes));
        huintdynamic_load_uint32(NULL,1);
        huintdynamic_load_uint64(NULL,1);
        huintdynamic_store(NULL,bytes,sizeof(bytes));
        huintdynamic_store(dst.get(),NULL,sizeof(bytes));
        huintdynamic_store_be(NULL,bytes,sizeof(bytes));
        huintdynamic_store_be(dst.get(),NULL,sizeof(bytes));
        huintdynamic_store_uint32(NULL,&u32);
        huintdynamic_store_uint32(dst.get(),NULL);
        huintdynamic_store_uint64(NULL,&u64);
        huintdynamic_store_uint64(dst.get(),NULL);
        huintdynamic_copy(NULL,src.get());
        huintdynamic_copy(dst.get(),NULL);
        huintdynamic_bitwise_not(NULL,src.get());
        huintdynamic_bitwise_not(dst.get(),NULL);
        huintdynamic_bitwise_and(NULL,src.get(),dst.get());
        huintdynamic_bitwise_and(dst.get(),NULL,dst.get());
        huintdynamic_bitwise_and(dst.get(),src.get(),NULL);
        huintdynamic_bitwise_or(NULL,src.get(),dst.get());
        huintdynamic_bitwise_or(dst.get(),NULL,dst.get());
        huintdynamic_bitwise_or(dst.get(),src.get(),NULL);
        huintdynamic_bitwise_xor(NULL,src.get(),dst.get());
        huintdynamic_bitwise_xor(dst.get(),NULL,dst.get());
        huintdynamic_bitwise_xor(dst.get(),src.get(),NULL);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_compare(NULL,src.get())==-2);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_compare(src.get(),NULL)==-2);
        huintdynamic_complement(NULL,src.get());
        huintdynamic_complement(dst.get(),NULL);
        huintdynamic_left_shift(NULL,src.get(),1);
        huintdynamic_left_shift(dst.get(),NULL,1);
        huintdynamic_right_shift(NULL,src.get(),1);
        huintdynamic_right_shift(dst.get(),NULL,1);
        huintdynamic_bit_set(NULL,0);
        huintdynamic_bit_clear(NULL,0);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_bit(NULL,0)==false);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_clz(NULL)==0);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_ctz(NULL)==0);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_t_is_zero(NULL)==false);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_t_is_one(NULL)==false);
        huintdynamic_add(NULL,src.get(),src.get());
        huintdynamic_add(dst.get(),NULL,src.get());
        huintdynamic_add(dst.get(),src.get(),NULL);
        huintdynamic_sub(NULL,src.get(),src.get());
        huintdynamic_sub(dst.get(),NULL,src.get());
        huintdynamic_sub(dst.get(),src.get(),NULL);
        huintdynamic_mul(NULL,dst.get(),src.get(),src.get());
        huintdynamic_mul(st.get(),NULL,src.get(),src.get());
        huintdynamic_mul(st.get(),dst.get(),NULL,src.get());
        huintdynamic_mul(st.get(),dst.get(),src.get(),NULL);
        huintdynamic_mul_with_external_state(NULL,dst.get(),src.get(),src.get());
        huintdynamic_div(NULL,st1.get(),st2.get(),dst.get(),src.get(),src.get());
        huintdynamic_div(st.get(),NULL,st2.get(),dst.get(),src.get(),src.get());
        huintdynamic_div(st.get(),st1.get(),NULL,dst.get(),src.get(),src.get());
        huintdynamic_div(st.get(),st1.get(),st2.get(),NULL,src.get(),src.get());
        huintdynamic_div(st.get(),st1.get(),st2.get(),dst.get(),NULL,src.get());
        huintdynamic_div(st.get(),st1.get(),st2.get(),dst.get(),src.get(),NULL);
        huintdynamic_div_with_external_state(NULL,mod.get(),dst.get(),src.get(),src.get());
        huintdynamic_power(NULL,st1.get(),st2.get(),dst.get(),src.get(),src.get());
        huintdynamic_power_with_external_state(NULL,dst.get(),src.get(),src.get());
        huintdynamic_root(NULL,st1.get(),st2.get(),st3.get(),st4.get(),dst.get(),src.get(),2);
        huintdynamic_root_with_external_state(NULL,dst.get(),src.get(),2);
        huintdynamic_power_mod(NULL,st1.get(),st2.get(),st3.get(),dst.get(),src.get(),src.get(),src.get());
        huintdynamic_power_mod_with_external_state(NULL,dst.get(),src.get(),src.get(),src.get());
        huintdynamic_gcd(NULL,dst.get(),src.get(),src.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_dec_number_count(NULL,src.get())==0);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_dec_number_count(est.get(),NULL)==0);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_dec_number(NULL,src.get(),0)==0);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_dec_number(est.get(),NULL,0)==0);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(dst.get())==backup);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(mod.get())==backup_mod);
    }

    /* state 容量不足安全返回且不破坏输出 */
    {
        Dyn a(256),b(256),dst(256),mod(256),zero_out(256),q(256),r(256);
        huintdynamic_test_dyn_load_hex(a.get(),"0x123456789abcdef0fedcba98765432100123456789abcdef0123456789abcdef");
        huintdynamic_test_dyn_load_hex(b.get(),"0x112233445566778899aabbccddeeff00112233445566778899");
        huintdynamic_load_uint32(dst.get(),0x77);
        huintdynamic_load_uint32(mod.get(),0x88);
        huintdynamic_load_uint32(q.get(),0x99);
        huintdynamic_load_uint32(r.get(),0xAA);
        DynState tiny(128);
        DynState big(256);
        std::string dst_backup=huintdynamic_test_dyn_hex(dst.get());
        std::string mod_backup=huintdynamic_test_dyn_hex(mod.get());
        std::string q_backup=huintdynamic_test_dyn_hex(q.get());
        std::string r_backup=huintdynamic_test_dyn_hex(r.get());

        huintdynamic_mul(&tiny.get()->state[0],dst.get(),a.get(),b.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(dst.get())==dst_backup);
        huintdynamic_div_with_external_state(tiny.get(),mod.get(),dst.get(),a.get(),b.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(dst.get())==dst_backup && huintdynamic_test_dyn_hex(mod.get())==mod_backup);
        huintdynamic_power_with_external_state(tiny.get(),dst.get(),a.get(),b.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(dst.get())==dst_backup);
        huintdynamic_root_with_external_state(tiny.get(),dst.get(),a.get(),2);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(dst.get())==dst_backup);
        huintdynamic_power_mod_with_external_state(tiny.get(),dst.get(),a.get(),b.get(),b.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(dst.get())==dst_backup);
        huintdynamic_gcd(tiny.get(),dst.get(),a.get(),b.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(dst.get())==dst_backup);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_dec_number_count(tiny.get(),a.get())==0);

        /* 直接接口state参数不足 */
        huintdynamic_div(r.get(),&tiny.get()->state[0],&tiny.get()->state[0],dst.get(),a.get(),b.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(dst.get())==dst_backup && huintdynamic_test_dyn_hex(r.get())==r_backup);
        huintdynamic_power(&tiny.get()->state[0],&tiny.get()->state[0],&big.get()->state[0],dst.get(),a.get(),b.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(dst.get())==dst_backup);
        huintdynamic_root(&tiny.get()->state[0],&big.get()->state[0],&big.get()->state[0],&big.get()->state[0],&big.get()->state[0],dst.get(),a.get(),2);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(dst.get())==dst_backup);
        huintdynamic_power_mod(&tiny.get()->state[0],&big.get()->state[0],&big.get()->state[0],&big.get()->state[0],dst.get(),a.get(),b.get(),b.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(dst.get())==dst_backup);
    }


}

static void huintdynamic_test_dec_and_misc(void)
{
    /* 0、1、全零、多字十进制 */
    {
        Dyn v(256),d(256);
        DynState state(256);
        huintdynamic_load_uint32(v.get(),0);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_dec_number_count(state.get(),v.get())==0);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_dec_number(state.get(),v.get(),0)==0);
        huintdynamic_load_uint32(v.get(),1);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_dec_number_count(state.get(),v.get())==1);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_dec_number(state.get(),v.get(),0)==1);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_dec_number(state.get(),v.get(),100)==0);
        huintdynamic_load_uint64(v.get(),1234567890123456789ULL);
        size_t count=huintdynamic_dec_number_count(state.get(),v.get());
        HUINTDYNAMIC_TEST_CHECK(count==19);
        const char *expected="1234567890123456789";
        for(size_t i=0;i<count;i++)
        {
            HUINTDYNAMIC_TEST_CHECK(huintdynamic_dec_number(state.get(),v.get(),count-i-1)==(size_t)(expected[i]-'0'));
        }
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_dec_number(state.get(),v.get(),SIZE_MAX)==0);

        /* 十进制的load/store回环 */
        std::string hex=huintdynamic_test_dyn_hex(v.get());
        HUINTDYNAMIC_TEST_CHECK(hex=="112210f47de98115");
        uint8_t bytes[15]={0};
        huintdynamic_store(v.get(),bytes,sizeof(bytes));
        huintdynamic_load(d.get(),bytes,sizeof(bytes));
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())==hex);
        huintdynamic_load_be(d.get(),bytes,sizeof(bytes));
        uint8_t be[15]={0};
        huintdynamic_store_be(v.get(),be,sizeof(be));
        HUINTDYNAMIC_TEST_CHECK(memcmp(bytes,be,sizeof(bytes))!=0); /* 端序转换 */
        huintdynamic_load_be(d.get(),be,sizeof(be));
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_hex(d.get())==hex);
    }

    /* 0^0等在固定宽度对比中已覆盖，这里补充比较100位以上十进制 */
    {
        Dyn v(512);
        DynState state(512);
        huintdynamic_test_dyn_load_hex(v.get(),"0xffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff");
        size_t count=huintdynamic_dec_number_count(state.get(),v.get());
        HUINTDYNAMIC_TEST_CHECK(count==78);
        const char *expected="115792089237316195423570985008687907853269984665640564039457584007913129639935";
        HUINTDYNAMIC_TEST_CHECK(strlen(expected)==count);
        for(size_t i=0;i<count;i++)
        {
            HUINTDYNAMIC_TEST_CHECK(huintdynamic_dec_number(state.get(),v.get(),count-i-1)==(size_t)(expected[i]-'0'));
        }
    }
}

static void huintdynamic_test_power_mod_correctness(void)
{
    /* 模幂在乘积超过工作宽度时仍然正确 */
    {
        Dyn base(128),exp(128),mod(128),dst(128);
        DynState state(128);
        huintdynamic_load_uint64(base.get(),0xFFFFFFFFFFFFFFFFULL);
        huintdynamic_load_uint64(mod.get(),0xFFFFFFFFFFFFFFF5ULL);
        huintdynamic_load_uint32(exp.get(),2);
        huintdynamic_power_mod_with_external_state(state.get(),dst.get(),base.get(),exp.get(),mod.get());
        /* Python: pow(2**64-1, 2, 2**64-11) = 111... */
        uint64_t m=0xFFFFFFFFFFFFFFF5ULL;
        uint64_t b=0xFFFFFFFFFFFFFFFFULL;
        /* (2^64-1) mod m = 10; 10^2 mod m =100 */
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_u64(dst.get())==100);
        (void)m;
        (void)b;

        /* 双倍宽度状态也一致 */
        DynState state2(256);
        huintdynamic_power_mod_with_external_state(state2.get(),dst.get(),base.get(),exp.get(),mod.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_u64(dst.get())==100);

        /* 512位模幂对比Python硬编码 */
        Dyn b2(512),e2(512),m2(512),d2(512);
        DynState st2(512);
        huintdynamic_test_dyn_load_hex(b2.get(),"0x8123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef012345b9241522ef0123456789abcdef0123456789abcdef0123456789abcdef");
        huintdynamic_test_dyn_load_hex(e2.get(),"0x123456789");
        huintdynamic_test_dyn_load_hex(m2.get(),"0xf0f0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0f0e0d0c0");
        huintdynamic_power_mod_with_external_state(st2.get(),d2.get(),b2.get(),e2.get(),m2.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(d2.get(),"0x51551e1278213a3334e4fb6108f0c23bd37ea073f1216b9e94c4b9fa24119954fb03ce8b7309e739f2afc4085c80abe780e6d95e65aa01fc3592141f661293ef");
    }
}


static void huintdynamic_test_serialization_and_corruption(void)
{
    /* bytes_count==0（bytes非NULL）时清零全部数值字，空串加载为0 */
    {
        Dyn v(256);
        size_t words=huintdynamic_words_count(v.get());
        uint32_t *values=(uint32_t *)(void *)((uint8_t *)v.get()+offsetof(huintdynamic_t,val));
        for(size_t i=0;i<words;i++)
        {
            values[i]=0x10000000U+(uint32_t)i;
        }
        uint8_t dummy=0xA5;
        huintdynamic_load(v.get(),&dummy,0);
        bool all_zero=true;
        for(size_t i=0;i<words;i++)
        {
            if(values[i]!=0) all_zero=false;
        }
        HUINTDYNAMIC_TEST_CHECK(all_zero);
        for(size_t i=0;i<words;i++)
        {
            values[i]=0x20000000U+(uint32_t)i;
        }
        huintdynamic_load_be(v.get(),&dummy,0);
        all_zero=true;
        for(size_t i=0;i<words;i++)
        {
            if(values[i]!=0) all_zero=false;
        }
        HUINTDYNAMIC_TEST_CHECK(all_zero);

        /* bytes为NULL时不修改 */
        huintdynamic_load_uint32(v.get(),0x12345678U);
        huintdynamic_load(v.get(),NULL,0);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_u64(v.get())==0x12345678U);
        huintdynamic_load_be(v.get(),NULL,0);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_test_dyn_u64(v.get())==0x12345678U);
    }

    /* 损坏append_count导致words*4溢出：安全返回且不越界读写 */
    {
        size_t corrupt_values[]={
            SIZE_MAX,
            SIZE_MAX-HUINTDYNAMIC_FIXED_WORDS+1,
            (SIZE_MAX/sizeof(uint32_t))-HUINTDYNAMIC_FIXED_WORDS+1
        };
        for(size_t ci=0;ci<sizeof(corrupt_values)/sizeof(corrupt_values[0]);ci++)
        {
            alignas(huintdynamic_t) uint8_t storage[sizeof(huintdynamic_t)+32];
            memset(storage,0xA5,sizeof(storage));
            huintdynamic_t *bad=(huintdynamic_t *)(void *)storage;
            bad->append_count=corrupt_values[ci];
            std::vector<uint8_t> snapshot(storage,storage+sizeof(storage));
            HUINTDYNAMIC_TEST_CHECK(huintdynamic_words_count(bad)==0);
            HUINTDYNAMIC_TEST_CHECK(huintdynamic_bits_count(bad)==0);
            HUINTDYNAMIC_TEST_CHECK(huintdynamic_clz(bad)==0);
            HUINTDYNAMIC_TEST_CHECK(huintdynamic_ctz(bad)==0);
            alignas(uint64_t) uint8_t input[24];
            memset(input,0x3C,sizeof(input));
            std::vector<uint8_t> out(32,0xCC);
            std::vector<uint8_t> out_copy=out;
            huintdynamic_load(bad,input,sizeof(input));
            huintdynamic_load_be(bad,input,sizeof(input));
            huintdynamic_load(bad,input,0);
            huintdynamic_load_be(bad,input,0);
            huintdynamic_load_uint32(bad,0x12345678U);
            huintdynamic_load_uint64(bad,0x123456789ABCDEF0ULL);
            huintdynamic_store(bad,out.data(),out.size());
            huintdynamic_store_be(bad,out.data(),out.size());
            huintdynamic_store_uint32(bad,(uint32_t *)(void *)input);
            huintdynamic_store_uint64(bad,(uint64_t *)(void *)input);
            HUINTDYNAMIC_TEST_CHECK(out==out_copy);
            HUINTDYNAMIC_TEST_CHECK(memcmp(snapshot.data(),storage,sizeof(storage))==0);
        }
    }

    /* clz/ctz：NULL返回0契约已有测试覆盖，有效全0返回总位数 */
    {
        Dyn v(129);
        huintdynamic_load_uint32(v.get(),0);
        size_t bits=huintdynamic_bits_count(v.get());
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_clz(v.get())==bits);
        HUINTDYNAMIC_TEST_CHECK(huintdynamic_ctz(v.get())==bits);
    }
}

/* 独立参考实现：使用双倍宽度乘法+除法实现模幂，用于验证Montgomery路径 */
static void huintdynamic_test_ref_power_mod(huintdynamic_t *dst,const Dyn &base,const Dyn &exp,const Dyn &mod)
{
    size_t width=huintdynamic_bits_count(base.get());
    size_t double_bits=width*2+64;
    Dyn r(double_bits),b(double_bits),m(double_bits),p(double_bits),q(double_bits),rem(double_bits);
    DynState st(double_bits);
    huintdynamic_copy(b.get(),base.get());
    huintdynamic_copy(m.get(),mod.get());
    huintdynamic_div_with_external_state(st.get(),rem.get(),q.get(),b.get(),m.get());
    huintdynamic_copy(b.get(),rem.get());
    huintdynamic_load_uint32(r.get(),1);
    size_t exp_bits=huintdynamic_bits_count(exp.get());
    size_t exp_bitlen=exp_bits-huintdynamic_clz(exp.get());
    for(size_t i=0;i<exp_bitlen;i++)
    {
        if(huintdynamic_bit(exp.get(),i))
        {
            huintdynamic_mul(&st.get()->state[0],p.get(),r.get(),b.get());
            huintdynamic_div_with_external_state(st.get(),rem.get(),q.get(),p.get(),m.get());
            huintdynamic_copy(r.get(),rem.get());
        }
        if((i+1)<exp_bitlen)
        {
            huintdynamic_mul(&st.get()->state[0],p.get(),b.get(),b.get());
            huintdynamic_div_with_external_state(st.get(),rem.get(),q.get(),p.get(),m.get());
            huintdynamic_copy(b.get(),rem.get());
        }
    }
    huintdynamic_copy(dst,r.get());
}

static void huintdynamic_test_power_mod_fuzz(void)
{
    std::mt19937_64 rng(0xD1A4C0DEULL);
    const size_t req_widths[]={128,160,192,256};
    for(size_t iter=0;iter<20;iter++)
    {
        size_t req=req_widths[iter%4];
        Dyn base(req),exp(req),mod(req),out(req),ref(req);
        size_t cap_words=huintdynamic_words_count(mod.get());
        size_t cap_bytes=cap_words*4;
        size_t mod_bits=req-((iter%3)*7);
        if(mod_bits<32) mod_bits=32;
        std::vector<uint8_t> mb(cap_bytes,0),bb(cap_bytes,0),eb(cap_bytes,0);
        for(size_t i=0;i<cap_bytes;i++)
        {
            mb[i]=(uint8_t)(rng()&0xFF);
            bb[i]=(uint8_t)(rng()&0xFF);
        }
        /* 限制模数有效位宽并强制非零/奇偶交替 */
        size_t clear_from_bit=mod_bits;
        size_t clear_from_byte=clear_from_bit/8;
        size_t clear_from_bit_in_byte=clear_from_bit%8;
        for(size_t i=clear_from_byte;i<cap_bytes;i++)
        {
            mb[i]=0;
        }
        if(clear_from_bit_in_byte!=0)
        {
            mb[clear_from_byte]&=(uint8_t)((1U<<clear_from_bit_in_byte)-1U);
        }
        mb[(mod_bits-1)/8]|=(uint8_t)(1U<<((mod_bits-1)%8));
        if((iter%2)==0)
        {
            mb[0]|=1U;
        }
        else
        {
            mb[0]&=(uint8_t)~1U;
        }
        uint64_t exp_val=rng();
        if(exp_val==0) exp_val=1;
        size_t exp_lim_bits=cap_bytes*8;
        if(exp_lim_bits>80) exp_lim_bits=80;
        uint64_t mask=(exp_lim_bits>=64)?~0ULL:((1ULL<<exp_lim_bits)-1ULL);
        exp_val&=mask;
        if(exp_val==0) exp_val=1;
        for(size_t i=0;i<8 && i<cap_bytes;i++)
        {
            eb[i]=(uint8_t)((exp_val>>(i*8))&0xFF);
        }
        huintdynamic_load(base.get(),bb.data(),bb.size());
        huintdynamic_load(exp.get(),eb.data(),eb.size());
        huintdynamic_load(mod.get(),mb.data(),mb.size());

        huintdynamic_test_ref_power_mod(ref.get(),base,exp,mod);
        {
            DynState st(req);
            huintdynamic_power_mod_with_external_state(st.get(),out.get(),base.get(),exp.get(),mod.get());
            HUINTDYNAMIC_TEST_CHECK_HEX(out.get(),huintdynamic_test_dyn_hex(ref.get()).c_str());
        }
        /* 宽状态运行同样结果（覆盖模数远小于工作宽度的情况） */
        {
            DynState st(huintdynamic_test_requested_bits_for_capacity(cap_words*32+64));
            huintdynamic_power_mod_with_external_state(st.get(),out.get(),base.get(),exp.get(),mod.get());
            HUINTDYNAMIC_TEST_CHECK_HEX(out.get(),huintdynamic_test_dyn_hex(ref.get()).c_str());
        }
        /* dst别名src1 */
        {
            Dyn alias(req);
            huintdynamic_copy(alias.get(),base.get());
            DynState st(req);
            huintdynamic_power_mod_with_external_state(st.get(),alias.get(),alias.get(),exp.get(),mod.get());
            HUINTDYNAMIC_TEST_CHECK_HEX(alias.get(),huintdynamic_test_dyn_hex(ref.get()).c_str());
        }
    }
}

static void huintdynamic_test_power_mod_vectors(void)
{
    /* vec1023: Python pow(base,exp,mod) */
    {
        size_t req=1024;
        Dyn b(req),e(req),m(req),d(req),alias(req);
        DynState st(req);
        huintdynamic_test_dyn_load_hex(b.get(),"7d0685dc6bff7099cc66ed8b16d28285e27bb5f35d0fc0ad71b1be0beaaaa366937970c1250ad971ae4bc83163ddb3aa"
            "7635c995b5780129417e6dec311c554b92efa26af8bc7a40b23124300f4020d586b13776103c7dd04896f6efc197f8b8"
            "543dbc0f72ca0f4a2610879bfeca2d3390f9e3507b453ac1cb45dd606966a7e1");
        huintdynamic_test_dyn_load_hex(e.get(),"6b15e4be7d8bc27e163fd35b435d6f13f1d1b9640ed6ca57b2afb984456a18b4f1f6d5e5593afeaeabd7ac2926e079fd"
            "12e8bf89f947a939b69a869faec7f32b7b76b898a8420cca1ce245687e63d6237e64d2396f783d76140e13675006d4dc"
            "2ffe2da63cc16f72a4ae0d7138e7e6ea895c350f3c6ff6e3f3662ea28e3e7395");
        huintdynamic_test_dyn_load_hex(m.get(),"6012947ece32ab899562dafa875aa8aea7aeed9b1bf4362cc42ccef18d2ee062b69936f43fa705ed0b96ce7f48472f86"
            "89627f6417c9d75042268aa98c84149410ee75afd7bc09363b1f8bedc1d61ff122415029ec10ab7ca28b2fc28871edcf"
            "545b7677a2d75354864a640683571c83448b88da7c3140561ec9cc4c5b3c4925");
        const char *expected="5a8624ed6007622c21a3f8169f7699495f526a28ecd683febbb2ebbc65b27b3e60fa2cf9cd516da590f80a44585bda8c"
            "729a80596e47c54542b2500ce0c3048127c6be11b4522a7b9ee9c385a2aac9440547ffbca499937e9e3aab0db2d4b09f"
            "7122cf53248d0f46c2137d49fe2b018ab6e6a786f67ee8dec870ca691640840c";
        huintdynamic_power_mod_with_external_state(st.get(),d.get(),b.get(),e.get(),m.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(d.get(),expected);
        {
            Dyn s0(req),s1(req),s2(req),s3(req);
            huintdynamic_power_mod(s0.get(),s1.get(),s2.get(),s3.get(),d.get(),b.get(),e.get(),m.get());
            HUINTDYNAMIC_TEST_CHECK_HEX(d.get(),expected);
        }
        /* dst别名src1 */
        huintdynamic_copy(alias.get(),b.get());
        huintdynamic_power_mod_with_external_state(st.get(),alias.get(),alias.get(),e.get(),m.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(alias.get(),expected);
        /* dst别名src2(指数) */
        huintdynamic_copy(alias.get(),e.get());
        huintdynamic_power_mod_with_external_state(st.get(),alias.get(),b.get(),alias.get(),m.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(alias.get(),expected);
        /* dst别名src3(模数) */
        huintdynamic_copy(alias.get(),m.get());
        huintdynamic_power_mod_with_external_state(st.get(),alias.get(),b.get(),e.get(),alias.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(alias.get(),expected);
    }
    /* vec2048: Python pow(base,exp,mod) */
    {
        size_t req=2048;
        Dyn b(req),e(req),m(req),d(req),alias(req);
        DynState st(req);
        huintdynamic_test_dyn_load_hex(b.get(),"ff2b154a5811df4bea3a3d2aaadb86528963dfb8735dffc100314506646bbac121bf344c7a8fe3eac302a29d74c583ea"
            "d4e15445dd5d0e9844d4ebc50ac5b1ffd7e4d3b80698425a19ff3e4eb31305e82d2238f0a94dbd819b5da6cf86400f77"
            "1591802a02f51b8d73ad58415ae59fd933702e9a58a20c828567301a7ae733cda4d2f6eeb9bc96a96ac3686ce105a3ee"
            "cb0194aac39523298cf0c1d962b01f3a9bd7ae4327ee043843a1c2a5405122860616acdf58334ea09752dcddda076906"
            "266aa696e23e3496627ed7f71565e05ced391a1a195637aae80ca20ab2495570768dae4dd2e64edabd7ae7d5ce24c146"
            "57d8ee05637c797c29f9f03f9225d010");
        huintdynamic_test_dyn_load_hex(e.get(),"90e95a162bc33aa32c51e03495170f2cea8776248515bb290c489ee48ca211d1efc947b306f9faf62b855d2dca8dcd36"
            "523f4f67865f3c58092431f1317388c0d7af1e3abfaa5f059bea23f3d833e670308cb05971cb2969c432f167fef6700f"
            "1239869881a1ba9fe8b32ddd62b49d2355bafec7dc45e3e3eefcbb884e175a90603e55645ba8efef51845ea0d1625c27"
            "ba095bced7375794117174549ef5ff834239801c1e1540314b644b582c76ad9aa1603ac390b9204518545bb0a6cf345f"
            "886641b5f75efd4be613af9512ecad40f05c20705461bba6ecdd7bdc83aae84c39eadbca41d943aeff18e7cacabfdbde"
            "df5e2a90101d7005d42640f5d860f91b");
        huintdynamic_test_dyn_load_hex(m.get(),"f8525dc43f2f7af8dfea9776e20630aca8e5e90ab47bdef4ecf5c5a437618f1e34edb8feab81694a0c227ff6a69e518c"
            "6f66b8acfcc66262fe1f965f019fbbd998cad095656874bc2cf2789cfbd09eb51a646f408828267dbf568f565c88bbab"
            "6f266afa71cdee4185530907d92ee8e0e172eba8ac74fdfc23cdd18d49ed8525b6d51807a30ae8dae8bd02b30a4ade90"
            "f8b9a63774a926bbdc0f88079e55c19317de65294eb25f143488c0b05babaf9948433f7f70b669242c9dce5d472e3363"
            "52c9abf784881356a6e0e98398e1473a686b677ecee698250f2a109fddec208721e8acf469684a46c22ac2fb087ac6b3"
            "7642b019fec18a79f2209aa84c4e3ef9");
        const char *expected="19f6986260b990bac8ff989ed3e3a104deb247d681431e84e954aa51e56632e29aa15fce04d15bbdd5d9fd6b368edc4b"
            "db6f11dc210c75b58f414c998fb984e485a2e47505f246ead8d3f3ba3a7c064c127ea23b12ff056ad37e6c231ebd6d0d"
            "82159157626975636cddffdc65f43901b2b7b42c2e095dae09341347208bc2f3a197e89f9d3b498a59308771d45154d8"
            "e40412d0801369ca2d558262060be7dbb508495c77bdecf77d11b700ca23778c114129518fe5898ae769c9006f3c22d7"
            "a32b8d0bcbc77932166d7ab556b6c039eae737b86bf217c8bb2e46fe16ba0631d0349aaa92ea4cd175407019362320bb"
            "20ab0922214f9fb395007312cdd6ce1e";
        huintdynamic_power_mod_with_external_state(st.get(),d.get(),b.get(),e.get(),m.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(d.get(),expected);
        {
            Dyn s0(req),s1(req),s2(req),s3(req);
            huintdynamic_power_mod(s0.get(),s1.get(),s2.get(),s3.get(),d.get(),b.get(),e.get(),m.get());
            HUINTDYNAMIC_TEST_CHECK_HEX(d.get(),expected);
        }
        /* dst别名src1 */
        huintdynamic_copy(alias.get(),b.get());
        huintdynamic_power_mod_with_external_state(st.get(),alias.get(),alias.get(),e.get(),m.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(alias.get(),expected);
        /* dst别名src2(指数) */
        huintdynamic_copy(alias.get(),e.get());
        huintdynamic_power_mod_with_external_state(st.get(),alias.get(),b.get(),alias.get(),m.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(alias.get(),expected);
        /* dst别名src3(模数) */
        huintdynamic_copy(alias.get(),m.get());
        huintdynamic_power_mod_with_external_state(st.get(),alias.get(),b.get(),e.get(),alias.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(alias.get(),expected);
    }
    /* vec4096: Python pow(base,exp,mod) */
    {
        size_t req=4096;
        Dyn b(req),e(req),m(req),d(req),alias(req);
        DynState st(req);
        huintdynamic_test_dyn_load_hex(b.get(),"fe8bfa23b5e8e6796dc57b6cd70f02ed20c8c21038b00f465a013643ee4de0065f3eb4b463ab77bcaa894806c16a3101"
            "e2666a323d8021ab9890f550b8b9b4a55bd22bce6765f8ff45e0c61c29c377bfd59f2dfe46249a1ee223867e0b14d809"
            "609d13af7733d48e21278e23fb922f1474c4cab03b5a1ceff1ea53c104c6585bc755a1c3bb0068bd84fe34720b5d1d07"
            "f80ca365b5257e13090685da54d9c9f16b3d6e661a886e1a824ff32a22282d140e41e7cff2cdf64e51154fc40550f892"
            "8a67c8fab09878439a03a338e46248d1f81bb05b5ffa47a69b485b31d453c3af0f0507b2c08b145d2580d4100eaba164"
            "45182154c326e63d5f4291400801b4e2d504a5c24da972b79ab3c5dd5b7e8b6c489e41aad33cf2f072a4813146d6ddb9"
            "c35ac5d3ce46839ad2ec406f394ace3a092f320ec414bb61da36bfeee6aeb351fd242b2d469b634ae93ce719d2ce16f1"
            "377772afc85308a81612f4afd8d1802ef69aea4cd0ff97a37d2a90c5c6f4ca928a9bc66f571bf772f1682a1932f54d19"
            "d73a9f8ba0039aaa75c156fad216bd5e3180026b35332faf277e73123bcaf0e01d6a6baf5026f94505a03369de6d3c72"
            "d9c27bb2a55f74882dbab212f90ca608eccf49647415411ede83c7d4aa99e31085264e983d5711fa2e71b9e4caedcf2d"
            "9514aa6925d135fb45139f21b7228572fa991355a9a2e0d211ccc60dd8001e8c");
        huintdynamic_test_dyn_load_hex(e.get(),"851c10530fe40f93afb3c7b12a51d90744739fccf9d1382545d0405e9fb482400ba62d67636914d1b18e0440f8cde580"
            "3c564b17775500fcec2c2451873f6a230b2b2ce9c5841ac39df55490a3955885b7e6c8d35977e7495398f108c24bbd8a"
            "bf8a5bc5b4040c928c6db8ead3c9b44110c4f7b6f655908900c494eee660381ccd3852c2e57bf9e7f51d0306614cf0f5"
            "f752b4d8659efc1b202f08c376b4d9798efd1022f633e9530777ee2ac5b08c2a5ac77c70b3863313fa3a478c0f7d1580"
            "12a9b9e6bd1bc5c95702161628e7623009a52a071852d11b8df429807e4e31e26760ae0361c9db3525b903a3bf406070"
            "38a5778abc434d3e36e02ece6ae8ae2e8aaa275b60829cf143407dbe7ecdd39424ca81569e69bd200f60fd8f1d77c40d"
            "a37fc6a1e50c1ab56923001d7208c682ae7d26c609f09b61f8ad61d3132121465a76a86540d966be686c9d0ef288dbc6"
            "305a2fbe31cb0577e1e606d3189eb802780f33f1b5913541517aca79cf33f116133a2f790d2e5daa3d35e44b4d78f183"
            "763f7a4d83119b61d0f6cfd1f3115e80d5560786720c87d7f3bedcaecc5ef5facb5e0b331770b62d6ca3156f492a6f14"
            "80fe4a4ac6cb3d48979bbf631dcd94997a97a66c3faf8c194994e8a59f7bce310e7e815a96e656d3095a7fa09950e99d"
            "9246fb68f76add7681aa1a7ec8d38a29b9f40c803bf8cd3f948aceb6a94a9e03");
        huintdynamic_test_dyn_load_hex(m.get(),"907bca9cd9686354794e8f8ef05f0b01d6a1a8db7772fcf8d82354bbc1951ae2e2887dc21d0b53b6cf792cba31938cd0"
            "3c9e120826ae03ecb630d7000fabe2806d55b45b86eb76dc84c17a59eed22484dfcf2ab3b701e78d8afbeb39a395c86d"
            "d76c74dac809e2291e16ad7de66bbd088a3be1b193375061125ab8da4798fab4287b7beda3b6263e26979b606e5fd064"
            "d17da3938b92c116de3c147fc79ac01e19abfc179632936fbe3188469e0e440cdf0fa668b6adba9ef53e618697633472"
            "95514341f6ee0fd2e49a76f05eec0df212c0d6d0edb1905322ce411560d6d4dafb2345395a79a15cdaa4eccefb577539"
            "c82aac4473999caa69b7e749baebabd41513725e38f968fd3ceaa6e866436f1c425f73bb4a72f7b22022a46d1974841b"
            "fb14273972dcbf63a8f605050ad16549d6aab5e627dd81bea2b66d82a357c78caa20e1baaead1c4a21b30fd661b28b1c"
            "8752d4cc654a8a5b4eea9579968a58156ddac229e7b4f451a8c79ee70a30d1f7f2dccf81390988328d3f7dc475c2c3a7"
            "7d012425a76ae0acde5da73bf4f22f3203486e625169de6738d91860afdadbc7c6f8aa3e807095565eb29c9d2bdafbfb"
            "13aa9ba087268f61f8466a911a3603b3c5b9a73a5efd67a87412ea454a2b285cb888bf79a9a7ffedb1ef726ef7e3c365"
            "bdbd50663cc8066853f8231a7306be1891df513055e556e5207fa3b8150fb7ef");
        const char *expected="4a08a3df71508c90d5361c31dc306a5db3f881ad125258762dc9309562ca9dff117f49e82fbfb9b0c63827bad3396927"
            "069a7bdea5c0819d68c14a4d050ad7ddc9fa00f5fbfe546bd9c2fbffe378b3515e7ff1e20ae8deb5fb13c3312e778643"
            "c0c267ac6f3a2e7fe7fe4a5710da3eb7904216e23213385f7a46b8504971d081a723c68c291dba68d5f40c53cc400cc6"
            "831606e8830673717d8f2409aef63ac1da2c0b5d71ca540886f1aa7879d3bea01260ea918d6daba0a1b08f8b5a0ac3ab"
            "8e5112ed84a62c8f6b19c80863a596b91e9de000c83bb3cad8de57ffe6926da0ae2161e149eedba30aaec05d1f68ecae"
            "dd334817d814d2c14478a49f38fa0925b6cfe3b865985801dca710bb930745479230ee21afa9391836387e00b6ae0ef9"
            "9af559fc65e7e2cba474a8c60ef73432a375e6763b7a330b10fe95b52eb3f932f5d4d8a8b56626e2c19327fef3be4962"
            "919bbe86ef658d9cf04d5de077e1ac4dffa6558ab6dcd979d225b2f26744a02db0d40d79e527993739baeced7f698c94"
            "59ea3273b6621062f3f071461d24279d6e20ea5ed7287faec5f0d00f32eb8346ca8121ba9ee51480f3e0537bd4e893d4"
            "bed0fdd21e2ca4db6e81b5c40c083b0828be414dd2e4ca07490b0f3f34c68211f4d635b0f97f446df0880a891b822a1c"
            "c2daaec125c44d4eb79620e8cfc28864d36aaceb504e689f2d7160ed86e5855c";
        huintdynamic_power_mod_with_external_state(st.get(),d.get(),b.get(),e.get(),m.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(d.get(),expected);
        {
            Dyn s0(req),s1(req),s2(req),s3(req);
            huintdynamic_power_mod(s0.get(),s1.get(),s2.get(),s3.get(),d.get(),b.get(),e.get(),m.get());
            HUINTDYNAMIC_TEST_CHECK_HEX(d.get(),expected);
        }
        /* dst别名src1 */
        huintdynamic_copy(alias.get(),b.get());
        huintdynamic_power_mod_with_external_state(st.get(),alias.get(),alias.get(),e.get(),m.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(alias.get(),expected);
        /* dst别名src2(指数) */
        huintdynamic_copy(alias.get(),e.get());
        huintdynamic_power_mod_with_external_state(st.get(),alias.get(),b.get(),alias.get(),m.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(alias.get(),expected);
        /* dst别名src3(模数) */
        huintdynamic_copy(alias.get(),m.get());
        huintdynamic_power_mod_with_external_state(st.get(),alias.get(),b.get(),e.get(),alias.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(alias.get(),expected);
    }
    /* vecCrt512: Python pow(base,exp,mod) */
    {
        size_t req=1024;
        Dyn b(req),e(req),m(req),d(req),alias(req);
        DynState st(req);
        huintdynamic_test_dyn_load_hex(b.get(),"e3a707156846a2be6d1f35d825457f91bf49c2c27b5e496503bdeda8e0b99340be7a256e3cf2faab6a318008443461f3"
            "5978a9dedf994375b33d0befef40e17de744b9e6209439cac0e9d1e808d67fcc0d31675d34fd23a3b0caa76d5362723e"
            "5fd4a2b3ce4c24ba60b3e7a0c8adbde56c0b7151b911b0c553b533b4ce5bdb3d");
        huintdynamic_test_dyn_load_hex(e.get(),"4572e8ba9ec4c17c736c4bbb9b1aed808a6edb14bc9bbc3d68f39703d1d84e6c20eb5b5a15ec92e3fff30d469e33ec3c"
            "2e634c011dc4fb9612670f11e933e4e4");
        huintdynamic_test_dyn_load_hex(m.get(),"18e0a7e1dcb26b4a79778852da785935670c8001018bbd37ea26de2b3914bc704f3ad50740627b1e2fed78df6402631b"
            "c8bb062dfc147b4c577f59c7698023f3");
        const char *expected="116f28190b7dff70a2055f62117ce85a6be9b0dc13f76e26a8946bbd2f8c003bbc4b76da96490dc09391e694e9953b34"
            "71e57557903513d0e79d8c0205b23ef9";
        huintdynamic_power_mod_with_external_state(st.get(),d.get(),b.get(),e.get(),m.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(d.get(),expected);
        {
            Dyn s0(req),s1(req),s2(req),s3(req);
            huintdynamic_power_mod(s0.get(),s1.get(),s2.get(),s3.get(),d.get(),b.get(),e.get(),m.get());
            HUINTDYNAMIC_TEST_CHECK_HEX(d.get(),expected);
        }
        /* dst别名src1 */
        huintdynamic_copy(alias.get(),b.get());
        huintdynamic_power_mod_with_external_state(st.get(),alias.get(),alias.get(),e.get(),m.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(alias.get(),expected);
        /* dst别名src2(指数) */
        huintdynamic_copy(alias.get(),e.get());
        huintdynamic_power_mod_with_external_state(st.get(),alias.get(),b.get(),alias.get(),m.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(alias.get(),expected);
        /* dst别名src3(模数) */
        huintdynamic_copy(alias.get(),m.get());
        huintdynamic_power_mod_with_external_state(st.get(),alias.get(),b.get(),e.get(),alias.get());
        HUINTDYNAMIC_TEST_CHECK_HEX(alias.get(),expected);
    }

}

int huintdynamic_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    huintdynamic_test_g_ok=true;
    huintdynamic_test_g_fail_count=0;
    huintdynamic_test_layout_and_capacity();
    huintdynamic_test_python_kat();
    huintdynamic_test_cross_fixed<128>();
    huintdynamic_test_cross_fixed<256>();
    huintdynamic_test_cross_fixed<512>();
    huintdynamic_test_cross_fixed<1024>();
    huintdynamic_test_boundaries_and_aliasing();
    huintdynamic_test_power_mod_correctness();
    huintdynamic_test_serialization_and_corruption();
    huintdynamic_test_power_mod_fuzz();
    huintdynamic_test_power_mod_vectors();
    huintdynamic_test_dec_and_misc();
    if(huintdynamic_test_g_ok)
    {
        printf("huintdynamic_test ok\r\n");
        return 0;
    }
    printf("huintdynamic_test failed: %d checks\r\n",huintdynamic_test_g_fail_count);
    return 1;
}

int main(int argc,const char *argv[])
{
    return huintdynamic_test(argc,argv);
}
