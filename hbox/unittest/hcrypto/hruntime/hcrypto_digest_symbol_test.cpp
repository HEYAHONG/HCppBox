/*
 * hbox 单元测试
 * 校验MD2/MDC2/Whirlpool/cSHAKE/TurboSHAKE/KT/NULL摘要公共API已进入hruntime符号表。
 */
#include <stdint.h>
#include <stdio.h>
#include "hbox.h"

typedef struct
{
    const char *name;
    uintptr_t address;
} hcrypto_digest_symbol_test_entry_t;

int hcrypto_digest_symbol_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    static const hcrypto_digest_symbol_test_entry_t entries[]=
    {
        {"hmd2_starts",(uintptr_t)&hmd2_starts},
        {"hmd2_update",(uintptr_t)&hmd2_update},
        {"hmd2_finish",(uintptr_t)&hmd2_finish},
        {"hmd2_md2",(uintptr_t)&hmd2_md2},
        {"hmdc2_starts",(uintptr_t)&hmdc2_starts},
        {"hmdc2_starts_ex",(uintptr_t)&hmdc2_starts_ex},
        {"hmdc2_update",(uintptr_t)&hmdc2_update},
        {"hmdc2_finish",(uintptr_t)&hmdc2_finish},
        {"hmdc2_mdc2",(uintptr_t)&hmdc2_mdc2},
        {"hwhirlpool_starts",(uintptr_t)&hwhirlpool_starts},
        {"hwhirlpool_update",(uintptr_t)&hwhirlpool_update},
        {"hwhirlpool_finish",(uintptr_t)&hwhirlpool_finish},
        {"hwhirlpool",(uintptr_t)&hwhirlpool},
        {"hcshake128_starts",(uintptr_t)&hcshake128_starts},
        {"hcshake128_update",(uintptr_t)&hcshake128_update},
        {"hcshake128_finish",(uintptr_t)&hcshake128_finish},
        {"hcshake128",(uintptr_t)&hcshake128},
        {"hcshake256_starts",(uintptr_t)&hcshake256_starts},
        {"hcshake256_update",(uintptr_t)&hcshake256_update},
        {"hcshake256_finish",(uintptr_t)&hcshake256_finish},
        {"hcshake256",(uintptr_t)&hcshake256},
        {"hturboshake128_starts",(uintptr_t)&hturboshake128_starts},
        {"hturboshake128_update",(uintptr_t)&hturboshake128_update},
        {"hturboshake128_finish",(uintptr_t)&hturboshake128_finish},
        {"hturboshake128",(uintptr_t)&hturboshake128},
        {"hturboshake256_starts",(uintptr_t)&hturboshake256_starts},
        {"hturboshake256_update",(uintptr_t)&hturboshake256_update},
        {"hturboshake256_finish",(uintptr_t)&hturboshake256_finish},
        {"hturboshake256",(uintptr_t)&hturboshake256},
        {"hkt128_starts",(uintptr_t)&hkt128_starts},
        {"hkt128_update",(uintptr_t)&hkt128_update},
        {"hkt128_finish",(uintptr_t)&hkt128_finish},
        {"hkt128",(uintptr_t)&hkt128},
        {"hkt256_starts",(uintptr_t)&hkt256_starts},
        {"hkt256_update",(uintptr_t)&hkt256_update},
        {"hkt256_finish",(uintptr_t)&hkt256_finish},
        {"hkt256",(uintptr_t)&hkt256},
        {"hnull_digest_starts",(uintptr_t)&hnull_digest_starts},
        {"hnull_digest_update",(uintptr_t)&hnull_digest_update},
        {"hnull_digest_finish",(uintptr_t)&hnull_digest_finish},
        {"hnull_digest",(uintptr_t)&hnull_digest},
    };
    bool ok=true;
    for(size_t i=0; i<(sizeof(entries)/sizeof(entries[0])); i++)
    {
        const hruntime_symbol_t *symbol=hruntime_symbol_find(entries[i].name);
        bool found=(symbol!=NULL) && (symbol->symbol_addr==entries[i].address);
        printf("hcrypto digest symbol: %s = %s\r\n",entries[i].name,found?"ok":"missing");
        ok=found && ok;
    }
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hcrypto_digest_symbol_test(argc,argv);
}
