/*
 * hbox 单元测试
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include "hbox.h"
#ifdef HBOX_UNITTEST_WITH_RC
#include "hrc.h"
static const uint8_t *hbox_unittest_resource_get(const char *name)
{
    return RCGetHandle(name);
}
static size_t hbox_unittest_resource_size(const char *name)
{
    return RCGetSize(name);
}
#else
static const uint8_t *hbox_unittest_resource_get(const char *name)
{
    (void)name;
    return NULL;
}
static size_t hbox_unittest_resource_size(const char *name)
{
    (void)name;
    return 0;
}
#endif

typedef struct
{
    uint8_t der[8192];
    size_t length;
    char label[HASN1_FILE_PEM_LABEL_MAX_LENGTH+1];
} hrsa_test_pem_block_t;

static bool hrsa_test_pem_callback(void *usr,hasn1_file_pem_event_t event,const char *label,const uint8_t *data,size_t length)
{
    hrsa_test_pem_block_t *current=(hrsa_test_pem_block_t *)usr;
    if(event==HASN1_FILE_PEM_EVENT_BEGIN)
    {
        current->length=0;
        current->label[0]='\0';
        if(label!=NULL)
        {
            strncpy(current->label,label,HASN1_FILE_PEM_LABEL_MAX_LENGTH);
        }
    }
    else if((event==HASN1_FILE_PEM_EVENT_DATA) && (current->length+length<=sizeof(current->der)))
    {
        memcpy(&current->der[current->length],data,length);
        current->length+=length;
    }
    return true;
}

static bool hrsa_test_load_private_crt(const uint8_t *pem,size_t pem_length,hrsa2048_public_key_t *public_key,hrsa2048_private_key_t *private_key,hrsa2048_private_key_crt_t *private_key_crt)
{
    hasn1_file_pem_decode_context_t decoder;
    hrsa_test_pem_block_t block;
    memset(&block,0,sizeof(block));
    hasn1_file_pem_decode_init(&decoder,HASN1_FILE_PEM_MODE_PEM,hrsa_test_pem_callback,&block);
    if(!hasn1_file_pem_decode_update(&decoder,pem,pem_length) || !hasn1_file_pem_decode_finish(&decoder))
    {
        return false;
    }
    hasn1_file_pem_object_t object;
    if(!hasn1_file_pem_parse_object(block.der,block.length,block.label,&object,NULL,NULL))
    {
        return false;
    }
    if(object.type!=HASN1_FILE_PEM_OBJECT_TYPE_PRIVATE_KEY || object.data.pkey.algorithm_type!=HASN1_FILE_PEM_PKEY_ALGORITHM_RSA)
    {
        return false;
    }
    const hasn1_file_pem_rsa_private_key_t *key=&object.data.rsa_private_key;
    hasn1_file_pem_slice_t value;
#define LOAD_FIELD(dst,field) do { if(!hasn1_file_pem_slice_value(&key->field,&value)) return false; huint2048_load_be(dst,value.data,value.length); } while(0)
    LOAD_FIELD(&private_key_crt->n,modulus);
    LOAD_FIELD(&private_key_crt->e,public_exponent);
    LOAD_FIELD(&private_key_crt->d,private_exponent);
    LOAD_FIELD(&private_key_crt->p,prime1);
    LOAD_FIELD(&private_key_crt->q,prime2);
    LOAD_FIELD(&private_key_crt->dp,exponent1);
    LOAD_FIELD(&private_key_crt->dq,exponent2);
    LOAD_FIELD(&private_key_crt->qinv,coefficient);
#undef LOAD_FIELD
    if(!hasn1_file_pem_slice_value(&key->modulus,&value)) return false;
    huint2048_load_be(&public_key->n,value.data,value.length);
    huint2048_load_be(&private_key->n,value.data,value.length);
    if(!hasn1_file_pem_slice_value(&key->public_exponent,&value)) return false;
    huint2048_load_be(&public_key->e,value.data,value.length);
    if(!hasn1_file_pem_slice_value(&key->private_exponent,&value)) return false;
    huint2048_load_be(&private_key->d,value.data,value.length);
    return true;
}

static bool hrsa_test_pkcs1_padding(void)
{
    bool ok=true;
    uint8_t block[128];
    const uint8_t *data=NULL;
    size_t data_length=0;

    memset(block,0,sizeof(block));
    block[0]=HPKCS1_BT_TYPE_0;
    block[1]=HPKCS1_BT_TYPE_2;
    for(size_t i=0; i<48; i++)
    {
        block[3+i]=(uint8_t)(0x30+i);
    }
    ok=ok && !hpkcs1_check_padding_ex(block,sizeof(block),&data,&data_length,HPKCS1_BT_TYPE_2,true);

    memset(block,0,sizeof(block));
    block[0]=HPKCS1_BT_TYPE_0;
    block[1]=HPKCS1_BT_TYPE_1;
    memset(&block[2],0xFF,77);
    block[79]=0;
    for(size_t i=0; i<48; i++)
    {
        block[80+i]=(uint8_t)(0x40+i);
    }
    ok=ok && hpkcs1_check_padding(block,sizeof(block),&data,&data_length);
    ok=ok && !hpkcs1_check_padding_ex(block,sizeof(block),&data,&data_length,HPKCS1_BT_TYPE_2,true);

    memset(block,0,sizeof(block));
    block[0]=HPKCS1_BT_TYPE_0;
    block[1]=HPKCS1_BT_TYPE_2;
    for(size_t i=0; i<77; i++)
    {
        block[2+i]=(uint8_t)(0x50+i);
    }
    block[79]=0;
    for(size_t i=0; i<48; i++)
    {
        block[80+i]=(uint8_t)(0x60+i);
    }
    data=NULL;
    data_length=0;
    ok=ok && hpkcs1_check_padding_ex(block,sizeof(block),&data,&data_length,HPKCS1_BT_TYPE_2,true);
    ok=ok && (data_length==48) && (data==&block[80]) && (memcmp(data,&block[80],48)==0);

    memset(block,0,sizeof(block));
    block[0]=HPKCS1_BT_TYPE_0;
    block[1]=HPKCS1_BT_TYPE_2;
    for(size_t i=0; i<7; i++)
    {
        block[2+i]=0x22;
    }
    block[9]=0;
    ok=ok && hpkcs1_check_padding(block,sizeof(block),&data,&data_length);
    ok=ok && !hpkcs1_check_padding_ex(block,sizeof(block),&data,&data_length,HPKCS1_BT_TYPE_2,true);

    memset(block,0,sizeof(block));
    block[0]=HPKCS1_BT_TYPE_0;
    block[1]=HPKCS1_BT_TYPE_2;
    for(size_t i=0; i<8; i++)
    {
        block[2+i]=0x33;
    }
    block[10]=0;
    ok=ok && hpkcs1_check_padding_ex(block,sizeof(block),&data,&data_length,HPKCS1_BT_TYPE_2,true);

    memset(block,0,sizeof(block));
    block[0]=HPKCS1_BT_TYPE_0;
    block[1]=HPKCS1_BT_TYPE_0;
    block[10]=0x30;
    data=NULL;
    data_length=0;
    ok=ok && hpkcs1_check_padding(block,sizeof(block),&data,&data_length);
    ok=ok && !hpkcs1_check_padding_ex(block,sizeof(block),&data,&data_length,HPKCS1_BT_TYPE_1,true);

    memset(block,0,sizeof(block));
    block[0]=HPKCS1_BT_TYPE_0;
    block[1]=HPKCS1_BT_TYPE_1;
    memset(&block[2],0xFF,7);
    block[9]=0;
    for(size_t i=0; i<48; i++)
    {
        block[10+i]=(uint8_t)(0x70+i);
    }
    ok=ok && !hpkcs1_check_padding_ex(block,sizeof(block),&data,&data_length,HPKCS1_BT_TYPE_1,true);

    memset(block,0,sizeof(block));
    block[0]=HPKCS1_BT_TYPE_0;
    block[1]=HPKCS1_BT_TYPE_1;
    memset(&block[2],0xFF,8);
    block[10]=0;
    for(size_t i=0; i<48; i++)
    {
        block[11+i]=(uint8_t)(0x80+i);
    }
    data=NULL;
    data_length=0;
    ok=ok && hpkcs1_check_padding_ex(block,sizeof(block),&data,&data_length,HPKCS1_BT_TYPE_1,true);
    ok=ok && (data_length==(sizeof(block)-11)) && (data==&block[11]);

    /*
     * BT=1要求PS全部为0xFF。将PS中的字节改为0xFE(非0xFF的非零字节),
     * 即使后面存在合法的0x00结束符也必须拒绝。
     */
    memset(block,0,sizeof(block));
    block[0]=HPKCS1_BT_TYPE_0;
    block[1]=HPKCS1_BT_TYPE_1;
    memset(&block[2],0xFF,77);
    block[79]=0;
    for(size_t i=0; i<48; i++)
    {
        block[80+i]=(uint8_t)(0x90+i);
    }
    block[2]=0xFE;
    data=NULL;
    data_length=0;
    ok=ok && !hpkcs1_check_padding_ex(block,sizeof(block),&data,&data_length,HPKCS1_BT_TYPE_1,true);
    ok=ok && !hpkcs1_check_padding(block,sizeof(block),&data,&data_length);

    block[2]=0xFF;
    block[50]=0xFE;
    data=NULL;
    data_length=0;
    ok=ok && !hpkcs1_check_padding_ex(block,sizeof(block),&data,&data_length,HPKCS1_BT_TYPE_1,true);
    ok=ok && !hpkcs1_check_padding(block,sizeof(block),&data,&data_length);

    printf("hcrypto rsa pkcs1 padding test: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hrsa_test_rsa_block_roundtrip(const hrsa1024_public_key_t *public_key,const hrsa1024_private_key_t *private_key,const uint8_t *block,uint8_t *recovered)
{
    hrsa1024_context_t context;
    hrsa1024_cipher_message_t cipher= {0};
    if(!hrsa1024_encipher(&context,cipher,block,private_key))
    {
        return false;
    }
    return hrsa1024_decipher(&context,recovered,cipher,public_key);
}

static bool hrsa_test_tls_premaster_padding(const hrsa1024_public_key_t *public_key,const hrsa1024_private_key_t *private_key)
{
    bool ok=true;
    uint8_t block[HRSA1024_DATA_BLOCK_BYTES];
    uint8_t recovered[HRSA1024_DATA_BLOCK_BYTES];
    const uint8_t *data=NULL;
    size_t data_length=0;

    memset(block,0,sizeof(block));
    block[0]=HPKCS1_BT_TYPE_0;
    block[1]=HPKCS1_BT_TYPE_2;
    for(size_t i=0; i<48; i++)
    {
        block[3+i]=(uint8_t)(0x70+i);
    }
    ok=ok && hrsa_test_rsa_block_roundtrip(public_key,private_key,block,recovered);
    ok=ok && !hpkcs1_check_padding_ex(recovered,sizeof(recovered),&data,&data_length,HPKCS1_BT_TYPE_2,true);

    memset(block,0,sizeof(block));
    block[0]=HPKCS1_BT_TYPE_0;
    block[1]=HPKCS1_BT_TYPE_1;
    memset(&block[2],0xFF,77);
    block[79]=0;
    for(size_t i=0; i<48; i++)
    {
        block[80+i]=(uint8_t)(0x80+i);
    }
    ok=ok && hrsa_test_rsa_block_roundtrip(public_key,private_key,block,recovered);
    ok=ok && !hpkcs1_check_padding_ex(recovered,sizeof(recovered),&data,&data_length,HPKCS1_BT_TYPE_2,true);

    memset(block,0,sizeof(block));
    block[0]=HPKCS1_BT_TYPE_0;
    block[1]=HPKCS1_BT_TYPE_2;
    for(size_t i=0; i<77; i++)
    {
        block[2+i]=(uint8_t)(0x90+i);
    }
    block[79]=0;
    for(size_t i=0; i<48; i++)
    {
        block[80+i]=(uint8_t)(0xA0+i);
    }
    data=NULL;
    data_length=0;
    ok=ok && hrsa_test_rsa_block_roundtrip(public_key,private_key,block,recovered);
    ok=ok && hpkcs1_check_padding_ex(recovered,sizeof(recovered),&data,&data_length,HPKCS1_BT_TYPE_2,true);
    ok=ok && (data_length==48) && (memcmp(data,&block[80],48)==0);

    printf("hcrypto rsa tls premaster padding test: %s\r\n",ok?"ok":"failed");
    return ok;
}

static bool hrsa_test_crt(void)
{
    const uint8_t *pem=hbox_unittest_resource_get("pem/alt1-key.pem");
    size_t pem_length=hbox_unittest_resource_size("pem/alt1-key.pem");
    if((pem==NULL) || (pem_length==0))
    {
        printf("hcrypto rsa crt test: skipped(no resource)\r\n");
        return true;
    }
    hrsa2048_public_key_t public_key;
    hrsa2048_private_key_t private_key;
    hrsa2048_private_key_crt_t private_key_crt;
    memset(&public_key,0,sizeof(public_key));
    memset(&private_key,0,sizeof(private_key));
    memset(&private_key_crt,0,sizeof(private_key_crt));
    bool load_ok=hrsa_test_load_private_crt(pem,pem_length,&public_key,&private_key,&private_key_crt);
    bool crt_ok=load_ok && hrsa2048_private_key_crt_is_ok(&private_key_crt);
    bool same=false;
    if(crt_ok)
    {
        uint8_t message[32];
        for(size_t i=0; i<sizeof(message); i++)
        {
            message[i]=(uint8_t)(i*13+7);
        }
        hrsa2048_data_block_t data_block= {0};
        hpkcs1_padding(data_block,sizeof(data_block),message,sizeof(message),HPKCS1_BT_TYPE_2);
        hrsa2048_context_t context;
        hrsa_crt_context_t crt_context;
        hrsa2048_cipher_message_t cipher= {0};
        hrsa2048_cipher_message_t cipher_crt= {0};
        hrsa2048_cipher_message_t cipher_crt_legacy= {0};
        bool normal_ok=hrsa2048_encipher(&context,cipher,data_block,&private_key);
        bool crt_op_ok=hrsa2048_encipher_crt(&crt_context,cipher_crt,data_block,&private_key_crt);
        bool crt_legacy_ok=hrsa2048_encipher_crt_legacy(&context,cipher_crt_legacy,data_block,&private_key_crt);
        hrsa2048_data_block_t decrypted= {0};
        bool verify_ok=hrsa2048_decipher(&context,decrypted,cipher_crt,&public_key);
        same=normal_ok && crt_op_ok && crt_legacy_ok && verify_ok && (memcmp(cipher,cipher_crt,sizeof(cipher))==0) && (memcmp(cipher,cipher_crt_legacy,sizeof(cipher))==0) && (memcmp(data_block,decrypted,sizeof(data_block))==0);
    }
    printf("hcrypto rsa crt test: %s\r\n",same?"ok":"failed");
    return same;
}

static bool hrsa_test_keygen(void)
{
    hrsa1024_public_key_t public_key;
    hrsa1024_private_key_t private_key;
    hrsa1024_private_key_crt_t private_key_crt;
    memset(&public_key,0,sizeof(public_key));
    memset(&private_key,0,sizeof(private_key));
    memset(&private_key_crt,0,sizeof(private_key_crt));
    hrsa1024_keygen_context_t keygen_context;
    memset(&keygen_context,0,sizeof(keygen_context));
    bool keygen_ok=hrsa1024_keygen(&keygen_context,&public_key,&private_key,&private_key_crt);
    bool crt_ok=keygen_ok && hrsa1024_private_key_crt_is_ok(&private_key_crt);
    bool same=false;
    if(crt_ok)
    {
        uint8_t message[16];
        for(size_t i=0; i<sizeof(message); i++)
        {
            message[i]=(uint8_t)(i*17+3);
        }
        hrsa1024_data_block_t data_block= {0};
        hpkcs1_padding(data_block,sizeof(data_block),message,sizeof(message),HPKCS1_BT_TYPE_2);
        hrsa1024_context_t context;
        hrsa_crt_context_t crt_context;
        hrsa1024_cipher_message_t cipher= {0};
        hrsa1024_cipher_message_t cipher_crt= {0};
        hrsa1024_cipher_message_t cipher_crt_legacy= {0};
        bool normal_ok=hrsa1024_encipher(&context,cipher,data_block,&private_key);
        bool crt_op_ok=hrsa1024_encipher_crt(&crt_context,cipher_crt,data_block,&private_key_crt);
        bool crt_legacy_ok=hrsa1024_encipher_crt_legacy(&context,cipher_crt_legacy,data_block,&private_key_crt);
        hrsa1024_data_block_t decrypted= {0};
        bool verify_ok=hrsa1024_decipher(&context,decrypted,cipher_crt,&public_key);
        same=normal_ok && crt_op_ok && crt_legacy_ok && verify_ok && (memcmp(cipher,cipher_crt,sizeof(cipher))==0) && (memcmp(cipher,cipher_crt_legacy,sizeof(cipher))==0) && (memcmp(data_block,decrypted,sizeof(data_block))==0);
    }
    printf("hcrypto rsa keygen test: %s\r\n",same?"ok":"failed");
    bool padding_ok=crt_ok && hrsa_test_tls_premaster_padding(&public_key,&private_key);
    return same && padding_ok;
}

static bool hrsa_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static bool hrsa_test_signature_bounds(void)
{
    /*
     * 固定RSA-1024密钥（由OpenSSL生成），用于确定性验签边界测试。
     */
    static const char *n_hex="a2a3fdb4aaa7756aa640d856abb0e8025779b259359a14193f30063aa81dd04f27b530b7f070bc53fb05e237a969e3747a4757985e4ead563f2bd74ac62aefdc0e0dbfc6f43628e202cbc48640c76e1d67de3487a9fe4f0ccd935e0070bb73363628d85dfd2c84be6ee99666d2e24b93ec220242cb9de69fc2d535e5123f1f29";
    static const char *d_hex="3b2f643edfaf4aca41afed4a34f68ea7737fc4c833fa5b0008ff87f4c682faf0232a0b8d9440e237c96c8db2e5c2b3d40a3f75ffeba9c3e853dab760ed96686c5e2ee7ce2cea76daaf6211df9ca934c02e41232b9bb60e769e97cb86584184606bdb6b57068ebdd802e3ef320cd88663fdd79944d7b220128e3845c5df80edf5";
    uint8_t n_bytes[128];
    uint8_t d_bytes[128];
    uint8_t e_bytes[3]={0x01,0x00,0x01};
    bool data_ok=hrsa_test_hex(n_hex,n_bytes,sizeof(n_bytes))
                 && hrsa_test_hex(d_hex,d_bytes,sizeof(d_bytes));
    bool ok=data_ok;
    if(!data_ok)
    {
        printf("hcrypto rsa signature bounds: data parse failed\r\n");
        return false;
    }
    hrsa1024_public_key_t public_key;
    hrsa1024_private_key_t private_key;
    memset(&public_key,0,sizeof(public_key));
    memset(&private_key,0,sizeof(private_key));
    hrsa1024_public_key_load_n(&public_key,n_bytes,sizeof(n_bytes));
    hrsa1024_public_key_load_e(&public_key,e_bytes,sizeof(e_bytes));
    hrsa1024_private_key_load_n(&private_key,n_bytes,sizeof(n_bytes));
    hrsa1024_private_key_load_d(&private_key,d_bytes,sizeof(d_bytes));
    ok=ok && hrsa1024_public_key_is_ok(&public_key) && hrsa1024_private_key_is_ok(&private_key);

    uint8_t message[32];
    for(size_t i=0; i<sizeof(message); i++)
    {
        message[i]=(uint8_t)(i*13+5);
    }
    hrsa1024_data_block_t data_block= {0};
    hrsa1024_cipher_message_t signature= {0};
    hrsa1024_data_block_t recovered= {0};
    hrsa1024_context_t ctx;
    bool sign_ok=hpkcs1_padding(data_block,sizeof(data_block),message,sizeof(message),HPKCS1_BT_TYPE_1)
                 && hrsa1024_encipher(&ctx,signature,data_block,&private_key);
    bool verify_ok=sign_ok && hrsa1024_decipher(&ctx,recovered,signature,&public_key)
                   && (memcmp(recovered,data_block,sizeof(data_block))==0);
    ok=ok && verify_ok;

    hrsa1024_cipher_message_t out_of_range= {0};
    memcpy(out_of_range,n_bytes,sizeof(out_of_range));
    bool reject_equal=!hrsa1024_decipher(&ctx,recovered,out_of_range,&public_key);
    uint8_t n_plus_one[128];
    memcpy(n_plus_one,n_bytes,sizeof(n_plus_one));
    for(size_t i=sizeof(n_plus_one); i>0; i--)
    {
        n_plus_one[i-1]++;
        if(n_plus_one[i-1]!=0)
        {
            break;
        }
    }
    memcpy(out_of_range,n_plus_one,sizeof(out_of_range));
    bool reject_greater=!hrsa1024_decipher(&ctx,recovered,out_of_range,&public_key);
    ok=ok && reject_equal && reject_greater;
    printf("hcrypto rsa signature bounds: valid=%s s=n=%s s=n+1=%s\r\n",
           verify_ok?"ok":"failed",reject_equal?"ok":"failed",reject_greater?"ok":"failed");
    return ok;
}

int hrsa_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;
    ok=(ok && hrsa_test_pkcs1_padding());
    ok=(ok && hrsa_test_crt());
    ok=(ok && hrsa_test_keygen());
    ok=(ok && hrsa_test_signature_bounds());
    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hrsa_test(argc,argv);
}
