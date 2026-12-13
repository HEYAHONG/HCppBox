/*
 * hprf 单元测试
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hbox.h"

static bool hprf_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hprf_test_output(const uint8_t *value,size_t value_length,const char *hex)
{
    uint8_t expected[1024];
    size_t expected_length=strlen(hex)/2;
    if((expected_length>sizeof(expected)) || (!hprf_test_hex(hex,expected,expected_length)))
    {
        return false;
    }
    return (value_length==expected_length) && (memcmp(value,expected,expected_length)==0);
}

int hprf_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    /*
     * OpenSSL evpkdf_tls11_prf.txt (NIST test vectors)。
     */
    {
        uint8_t secret[48];
        uint8_t client_random[32];
        uint8_t server_random[32];
        uint8_t output[96];
        bool input_ok=hprf_test_hex("bded7fa5c1699c010be23dd06ada3a48349f21e5f86263d512c0c5cc379f0e780ec55d9844b2f1db02a96453513568d0",secret,sizeof(secret));
        input_ok=(input_ok && hprf_test_hex("e5acaf549cd25c22d964c0d930fa4b5261d2507fad84c33715b7b9a864020693",client_random,sizeof(client_random)));
        input_ok=(input_ok && hprf_test_hex("135e4d557fdf3aa6406d82975d5c606a9734c9334b42136e96990fbd5358cdb2",server_random,sizeof(server_random)));
        bool derive_ok=input_ok && (hprf_tls1_prf(secret,sizeof(secret),"master secret",client_random,sizeof(client_random),server_random,sizeof(server_random),output,48)==0);
        bool same=derive_ok && hprf_test_output(output,48,"2f6962dfbc744c4b2138bb6b3d33054c5ecc14f24851d9896395a44ab3964efc2090c5bf51a0891209f46c1e1e998f62");
        printf("hcrypto tls1 prf master secret: %s\r\n",same?"ok":"failed");
        ok=(ok && same);

        if(input_ok)
        {
            uint8_t concat[64];
            memcpy(concat,client_random,sizeof(client_random));
            memcpy(&concat[sizeof(client_random)],server_random,sizeof(server_random));
            bool split_ok=(hprf_tls1_prf(secret,sizeof(secret),"master secret",concat,sizeof(concat),NULL,0,output,48)==0);
            bool split_same=split_ok && hprf_test_output(output,48,"2f6962dfbc744c4b2138bb6b3d33054c5ecc14f24851d9896395a44ab3964efc2090c5bf51a0891209f46c1e1e998f62");
            printf("hcrypto tls1 prf seed segmentation: %s\r\n",split_same?"ok":"failed");
            ok=(ok && split_same);

            uint8_t long_output[1024];
            bool long_ok=(hprf_tls1_prf(secret,sizeof(secret),"master secret",client_random,sizeof(client_random),server_random,sizeof(server_random),long_output,sizeof(long_output))==0);
            bool long_same=long_ok && hprf_test_output(long_output,48,"2f6962dfbc744c4b2138bb6b3d33054c5ecc14f24851d9896395a44ab3964efc2090c5bf51a0891209f46c1e1e998f62");
            printf("hcrypto tls1 prf long output prefix: %s\r\n",long_same?"ok":"failed");
            ok=(ok && long_same);
        }
    }

    {
        uint8_t secret[48];
        uint8_t server_random[32];
        uint8_t client_random[32];
        uint8_t output[128];
        bool input_ok=hprf_test_hex("2f6962dfbc744c4b2138bb6b3d33054c5ecc14f24851d9896395a44ab3964efc2090c5bf51a0891209f46c1e1e998f62",secret,sizeof(secret));
        input_ok=(input_ok && hprf_test_hex("67267e650eb32444119d222a368c191af3082888dc35afe8368e638c828874be",server_random,sizeof(server_random)));
        input_ok=(input_ok && hprf_test_hex("d58a7b1cd4fedaa232159df652ce188f9d997e061b9bf48e83b62990440931f6",client_random,sizeof(client_random)));
        bool derive_ok=input_ok && (hprf_tls1_prf(secret,sizeof(secret),"key expansion",server_random,sizeof(server_random),client_random,sizeof(client_random),output,104)==0);
        bool same=derive_ok && hprf_test_output(output,104,"3088825988e77fce68d19f756e18e43eb7fe672433504feaf99b3c503d9091b164f166db301d70c9fc0870b4a94563907bee1a61fb786cb717576890bcc51cb9ead97e01d0a2fea99c953377b195205ff07b369589178796edc963fd80fdbe518a2fc1c35c18ae8d");
        printf("hcrypto tls1 prf key expansion: %s\r\n",same?"ok":"failed");
        ok=(ok && same);
    }

    /*
     * OpenSSL evpkdf_tls12_prf.txt (NIST test vectors)。
     */
    {
        uint8_t secret[48];
        uint8_t client_random[32];
        uint8_t server_random[32];
        uint8_t output[1024];
        bool input_ok=hprf_test_hex("f8938ecc9edebc5030c0c6a441e213cd24e6f770a50dda07876f8d55da062bcadb386b411fd4fe4313a604fce6c17fbc",secret,sizeof(secret));
        input_ok=(input_ok && hprf_test_hex("36c129d01a3200894b9179faac589d9835d58775f9b5ea3587cb8fd0364cae8c",client_random,sizeof(client_random)));
        input_ok=(input_ok && hprf_test_hex("f6c9575ed7ddd73e1f7d16eca115415812a43c2b747daaaae043abfb50053fce",server_random,sizeof(server_random)));
        bool derive_ok=input_ok && (hprf_tls12_prf(HPRF_HASH_SHA256,secret,sizeof(secret),"master secret",client_random,sizeof(client_random),server_random,sizeof(server_random),output,48)==0);
        bool same=derive_ok && hprf_test_output(output,48,"202c88c00f84a17a20027079604787461176455539e705be730890602c289a5001e34eeb3a043e5d52a65e66125188bf");
        printf("hcrypto tls12 prf sha256 master secret: %s\r\n",same?"ok":"failed");
        ok=(ok && same);

        if(input_ok)
        {
            bool long_ok=(hprf_tls12_prf(HPRF_HASH_SHA256,secret,sizeof(secret),"master secret",client_random,sizeof(client_random),server_random,sizeof(server_random),output,sizeof(output))==0);
            bool long_same=long_ok && hprf_test_output(output,48,"202c88c00f84a17a20027079604787461176455539e705be730890602c289a5001e34eeb3a043e5d52a65e66125188bf");
            printf("hcrypto tls12 prf long output prefix: %s\r\n",long_same?"ok":"failed");
            ok=(ok && long_same);
        }
    }

    {
        uint8_t secret[48];
        uint8_t server_random[32];
        uint8_t client_random[32];
        uint8_t output[128];
        bool input_ok=hprf_test_hex("202c88c00f84a17a20027079604787461176455539e705be730890602c289a5001e34eeb3a043e5d52a65e66125188bf",secret,sizeof(secret));
        input_ok=(input_ok && hprf_test_hex("ae6c806f8ad4d80784549dff28a4b58fd837681a51d928c3e30ee5ff14f39868",server_random,sizeof(server_random)));
        input_ok=(input_ok && hprf_test_hex("62e1fd91f23f558a605f28478c58cf72637b89784d959df7e946d3f07bd1b616",client_random,sizeof(client_random)));
        bool derive_ok=input_ok && (hprf_tls12_prf(HPRF_HASH_SHA256,secret,sizeof(secret),"key expansion",server_random,sizeof(server_random),client_random,sizeof(client_random),output,128)==0);
        bool same=derive_ok && hprf_test_output(output,128,"d06139889fffac1e3a71865f504aa5d0d2a2e89506c6f2279b670c3e1b74f531016a2530c51a3a0f7e1d6590d0f0566b2f387f8d11fd4f731cdd572d2eae927f6f2f81410b25e6960be68985add6c38445ad9f8c64bf8068bf9a6679485d966f1ad6f68b43495b10a683755ea2b858d70ccac7ec8b053c6bd41ca299d4e51928");
        printf("hcrypto tls12 prf sha256 key expansion: %s\r\n",same?"ok":"failed");
        ok=(ok && same);
    }

    /*
     * SHA-384向量由OpenSSL 3.5.5 TLS1-PRF生成。
     */
    {
        uint8_t secret[48];
        uint8_t client_random[32];
        uint8_t server_random[32];
        uint8_t output[48];
        bool input_ok=hprf_test_hex("f8938ecc9edebc5030c0c6a441e213cd24e6f770a50dda07876f8d55da062bcadb386b411fd4fe4313a604fce6c17fbc",secret,sizeof(secret));
        input_ok=(input_ok && hprf_test_hex("36c129d01a3200894b9179faac589d9835d58775f9b5ea3587cb8fd0364cae8c",client_random,sizeof(client_random)));
        input_ok=(input_ok && hprf_test_hex("f6c9575ed7ddd73e1f7d16eca115415812a43c2b747daaaae043abfb50053fce",server_random,sizeof(server_random)));
        bool derive_ok=input_ok && (hprf_tls12_prf(HPRF_HASH_SHA384,secret,sizeof(secret),"master secret",client_random,sizeof(client_random),server_random,sizeof(server_random),output,sizeof(output))==0);
        bool same=derive_ok && hprf_test_output(output,sizeof(output),"8f42bc13fc6690a53112ad45f63adac5cd1feb38be3d698dba409bb1f4520b47c964bffa8c3303fc11410a7800e27af4");
        printf("hcrypto tls12 prf sha384: %s\r\n",same?"ok":"failed");
        ok=(ok && same);
    }

    /*
     * 参数检查。
     */
    {
        uint8_t secret[48]={0};
        uint8_t seed[32]={0};
        uint8_t output[64];
        bool bad_hash=(hprf_tls12_prf((hprf_hash_t)99,secret,sizeof(secret),"label",seed,sizeof(seed),NULL,0,output,sizeof(output))!=0);
        bool null_secret=(hprf_tls12_prf(HPRF_HASH_SHA256,NULL,sizeof(secret),"label",seed,sizeof(seed),NULL,0,output,sizeof(output))!=0);
        bool empty_secret=(hprf_tls12_prf(HPRF_HASH_SHA256,secret,0,"label",seed,sizeof(seed),NULL,0,output,sizeof(output))!=0);
        bool null_label=(hprf_tls12_prf(HPRF_HASH_SHA256,secret,sizeof(secret),NULL,seed,sizeof(seed),NULL,0,output,sizeof(output))!=0);
        bool null_seed=(hprf_tls12_prf(HPRF_HASH_SHA256,secret,sizeof(secret),"label",NULL,sizeof(seed),NULL,0,output,sizeof(output))!=0);
        bool null_output=(hprf_tls12_prf(HPRF_HASH_SHA256,secret,sizeof(secret),"label",seed,sizeof(seed),NULL,0,NULL,sizeof(output))!=0);
        bool too_long=(hprf_tls12_prf(HPRF_HASH_SHA256,secret,sizeof(secret),"label",seed,sizeof(seed),NULL,0,output,HPRF_MAX_OUTPUT_LENGTH+1)!=0);
        bool tls1_too_long=(hprf_tls1_prf(secret,sizeof(secret),"label",seed,sizeof(seed),NULL,0,output,HPRF_MAX_OUTPUT_LENGTH+1)!=0);
        printf("hcrypto tls prf invalid parameters: %s\r\n",(bad_hash && null_secret && empty_secret && null_label && null_seed && null_output && too_long && tls1_too_long)?"ok":"failed");
        ok=(ok && bad_hash && null_secret && empty_secret && null_label && null_seed && null_output && too_long && tls1_too_long);
    }

    /*
     * TLS1.3 KDF向量来自OpenSSL evpkdf_tls13_kdf.txt(ACVP);
     * 带salt的Extract向量由OpenSSL HKDF生成,并经独立Python实现核对。
     */
    {
        uint8_t ikm[32];
        uint8_t prk[32];
        bool input_ok=hprf_test_hex("f8af6aea2d397baf2948a25b2834200692cff17eee9165e4e27babee9edefd05",ikm,sizeof(ikm));
        bool derive_ok=input_ok && (hprf_tls13_extract(HPRF_HASH_SHA256,NULL,0,ikm,sizeof(ikm),prk,sizeof(prk))==0);
        bool same=derive_ok && hprf_test_output(prk,sizeof(prk),"153b6394a9c03cf3f5accc6e455a7693281138a1bcfa3803c26735dd1194d216");
        printf("hcrypto tls13 extract sha256: %s\r\n",same?"ok":"failed");
        ok=(ok && same);
    }

    {
        uint8_t ikm[32];
        uint8_t salt[32];
        uint8_t prk[32];
        bool input_ok=hprf_test_hex("8e27fad32236cb11bb497eb878d636c3f1599f5ffdfae784cbf73e74746769d4",ikm,sizeof(ikm));
        input_ok=(input_ok && hprf_test_hex("153b6394a9c03cf3f5accc6e455a7693281138a1bcfa3803c26735dd1194d216",salt,sizeof(salt)));
        bool derive_ok=input_ok && (hprf_tls13_extract(HPRF_HASH_SHA256,salt,sizeof(salt),ikm,sizeof(ikm),prk,sizeof(prk))==0);
        bool same=derive_ok && hprf_test_output(prk,sizeof(prk),"2653713fe026d982fc0cd3040500dddf27b3587dfa91e9767cba2642094fedb9");
        printf("hcrypto tls13 extract sha256 salt: %s\r\n",same?"ok":"failed");
        ok=(ok && same);
    }

    {
        uint8_t ikm[48]={0};
        uint8_t prk[48];
        bool derive_ok=(hprf_tls13_extract(HPRF_HASH_SHA384,NULL,0,ikm,sizeof(ikm),prk,sizeof(prk))==0);
        bool same=derive_ok && hprf_test_output(prk,sizeof(prk),"7ee8206f5570023e6dc7519eb1073bc4e791ad37b5c382aa10ba18e2357e716971f9362f2c2fe2a76bfd78dfec4ea9b5");
        printf("hcrypto tls13 extract sha384 zero ikm: %s\r\n",same?"ok":"failed");
        ok=(ok && same);
    }

    {
        uint8_t secret[32];
        uint8_t context[32];
        uint8_t output[32];
        bool input_ok=hprf_test_hex("153b6394a9c03cf3f5accc6e455a7693281138a1bcfa3803c26735dd1194d216",secret,sizeof(secret));
        input_ok=(input_ok && hprf_test_hex("7c92f68bd5bf3638ea338a6494722e1b44127e1b7e8aad535f2322a644ff22b3",context,sizeof(context)));
        bool derive_ok=input_ok && (hprf_tls13_expand_label(HPRF_HASH_SHA256,secret,sizeof(secret),"c e traffic",context,sizeof(context),output,sizeof(output))==0);
        bool same=derive_ok && hprf_test_output(output,sizeof(output),"c80583a90e995c489600492a5da642e6b1f679ba674828792df087b939636171");
        printf("hcrypto tls13 expand label sha256: %s\r\n",same?"ok":"failed");
        ok=(ok && same);
    }

    {
        uint8_t secret[48];
        uint8_t context[48];
        uint8_t output[48];
        bool input_ok=hprf_test_hex("7ee8206f5570023e6dc7519eb1073bc4e791ad37b5c382aa10ba18e2357e716971f9362f2c2fe2a76bfd78dfec4ea9b5",secret,sizeof(secret));
        input_ok=(input_ok && hprf_test_hex("910113657bdc298e97ebedd20511eb096f973f55fee0fcbb2d9cb5a686e7ed200ed417839066bbea4c05209434590daf",context,sizeof(context)));
        bool derive_ok=input_ok && (hprf_tls13_expand_label_ex(HPRF_HASH_SHA384,secret,sizeof(secret),(const uint8_t *)"c e traffic",11,context,sizeof(context),output,sizeof(output))==0);
        bool same=derive_ok && hprf_test_output(output,sizeof(output),"b7af828d2d478d384d2a3c49e4068156de9ecefce3deebf281e2cb0947cd83dd28d1472bcf4b0484a9e2fd3b33d3cb81");
        printf("hcrypto tls13 expand label sha384: %s\r\n",same?"ok":"failed");
        ok=(ok && same);
    }

    /*
     * 空context向量由OpenSSL 3.5.5 TLS13-KDF生成,并经独立Python实现核对。
     */
    {
        uint8_t secret[32];
        uint8_t output[32];
        bool input_ok=hprf_test_hex("153b6394a9c03cf3f5accc6e455a7693281138a1bcfa3803c26735dd1194d216",secret,sizeof(secret));
        bool derive_ok=input_ok && (hprf_tls13_expand_label(HPRF_HASH_SHA256,secret,sizeof(secret),"finished",NULL,0,output,sizeof(output))==0);
        bool same=derive_ok && hprf_test_output(output,sizeof(output),"0d0df0f522789c4d98f0d7d993f13df32ba713dc0b0a9ce11057eeed5176d430");
        printf("hcrypto tls13 expand label empty context sha256: %s\r\n",same?"ok":"failed");
        ok=(ok && same);
    }

    {
        uint8_t secret[48];
        uint8_t output[48];
        bool input_ok=hprf_test_hex("7ee8206f5570023e6dc7519eb1073bc4e791ad37b5c382aa10ba18e2357e716971f9362f2c2fe2a76bfd78dfec4ea9b5",secret,sizeof(secret));
        bool derive_ok=input_ok && (hprf_tls13_expand_label(HPRF_HASH_SHA384,secret,sizeof(secret),"finished",NULL,0,output,sizeof(output))==0);
        bool same=derive_ok && hprf_test_output(output,sizeof(output),"67821fe38fe191a64add771cd551ebe7ca5d291ff5bdaca60c86428d6f7338948611d7b79a4e4cd7999abdf215b02a66");
        printf("hcrypto tls13 expand label empty context sha384: %s\r\n",same?"ok":"failed");
        ok=(ok && same);
    }

    /*
     * 最大输出长度边界(SHA-256为255*32字节),校验首尾分组。
     */
    {
        uint8_t secret[32];
        uint8_t output[255*32];
        uint8_t prefix[32];
        uint8_t suffix[32];
        bool input_ok=hprf_test_hex("153b6394a9c03cf3f5accc6e455a7693281138a1bcfa3803c26735dd1194d216",secret,sizeof(secret));
        bool derive_ok=input_ok && (hprf_tls13_expand_label(HPRF_HASH_SHA256,secret,sizeof(secret),"finished",NULL,0,output,sizeof(output))==0);
        bool edge_ok=input_ok && (hprf_tls13_expand_label(HPRF_HASH_SHA256,secret,sizeof(secret),"finished",NULL,0,output,sizeof(output)+1)!=0);
        bool expected_ok=hprf_test_hex("17cb236e85e869966049eb022cf3feff57b83440fd6dd9c3d265754ab59956d8",prefix,sizeof(prefix));
        expected_ok=(expected_ok && hprf_test_hex("8ac13ac42bbfcb0211928d492305c8a1a52228904c2d6af2bf762ca9bd3ba6de",suffix,sizeof(suffix)));
        bool same=derive_ok && expected_ok && (memcmp(output,prefix,sizeof(prefix))==0) && (memcmp(output+sizeof(output)-sizeof(suffix),suffix,sizeof(suffix))==0);
        printf("hcrypto tls13 expand label max output sha256: %s\r\n",same?"ok":"failed");
        printf("hcrypto tls13 expand label over max output: %s\r\n",edge_ok?"ok":"failed");
        ok=(ok && same && edge_ok);
    }

    /*
     * 参数检查。
     */
    {
        uint8_t secret[32]={0};
        uint8_t context[256]={0};
        uint8_t output[64];
        uint8_t label[251];
        memset(label,'a',250);
        label[250]='\0';
        bool bad_hash_extract=(hprf_tls13_extract((hprf_hash_t)99,NULL,0,secret,sizeof(secret),output,32)!=0);
        bool bad_hash_expand=(hprf_tls13_expand_label((hprf_hash_t)99,secret,sizeof(secret),"finished",NULL,0,output,sizeof(output))!=0);
        bool bad_secret_length=(hprf_tls13_expand_label(HPRF_HASH_SHA256,secret,sizeof(secret)-1,"finished",NULL,0,output,sizeof(output))!=0);
        bool bad_prk_length=(hprf_tls13_extract(HPRF_HASH_SHA256,NULL,0,secret,sizeof(secret),output,sizeof(output))!=0);
        bool null_output=(hprf_tls13_expand_label(HPRF_HASH_SHA256,secret,sizeof(secret),"finished",NULL,0,NULL,sizeof(output))!=0);
        bool null_label=(hprf_tls13_expand_label(HPRF_HASH_SHA256,secret,sizeof(secret),NULL,NULL,0,output,sizeof(output))!=0);
        bool empty_label=(hprf_tls13_expand_label(HPRF_HASH_SHA256,secret,sizeof(secret),"",NULL,0,output,sizeof(output))!=0);
        bool long_label=(hprf_tls13_expand_label(HPRF_HASH_SHA256,secret,sizeof(secret),(const char *)label,NULL,0,output,sizeof(output))!=0);
        bool null_context=(hprf_tls13_expand_label(HPRF_HASH_SHA256,secret,sizeof(secret),"finished",NULL,1,output,sizeof(output))!=0);
        bool long_context=(hprf_tls13_expand_label(HPRF_HASH_SHA256,secret,sizeof(secret),"finished",context,sizeof(context),output,sizeof(output))!=0);
        bool zero_output=(hprf_tls13_expand_label(HPRF_HASH_SHA256,secret,sizeof(secret),"finished",NULL,0,NULL,0)==0);
        bool hash_length=(hprf_tls13_hash_length(HPRF_HASH_SHA256)==32) && (hprf_tls13_hash_length(HPRF_HASH_SHA384)==48) && (hprf_tls13_hash_length((hprf_hash_t)99)==0);
        label[249]='\0';
        bool max_label_ok=(hprf_tls13_expand_label(HPRF_HASH_SHA256,secret,sizeof(secret),(const char *)label,NULL,0,output,sizeof(output))==0);
        bool all_bad=bad_hash_extract && bad_hash_expand && bad_secret_length && bad_prk_length && null_output && null_label
                     && empty_label && long_label && null_context && long_context && zero_output;
        printf("hcrypto tls13 invalid parameters: %s\r\n",(all_bad && zero_output && hash_length && max_label_ok)?"ok":"failed");
        ok=(ok && all_bad && zero_output && hash_length && max_label_ok);
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hprf_test(argc,argv);
}
