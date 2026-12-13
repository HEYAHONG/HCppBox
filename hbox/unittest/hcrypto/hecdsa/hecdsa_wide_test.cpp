/*
 * hbox 单元测试
 * ECDSA secp160k1/r1/r2 与 secp224k1 宽阶向量测试：
 * 曲线阶n为161/225位，r/s需要21/29字节编码。
 * 向量来源: OpenSSL 3.5.5(pkeyutl/dgst)生成，签名按r||s定长编码；
 * highs向量由ECDSA签名方程构造(s=n-1)并经OpenSSL验签确认。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"

static bool hecdsa_wide_test_hex(const char *hex,uint8_t *value,size_t value_length)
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

static void hecdsa_wide_test_report(const char *curve,const char *item,bool pass,bool *ok)
{
    printf("hcrypto ecdsa wide %s %s: %s\r\n",curve,item,pass?"ok":"failed");
    *ok=(*ok && pass);
}

/*
 * SIZE      : 160/224
 * SWIDTH    : HECDSAxxx_MAX_BYTES(21/29)
 * 每个向量均为r||s定长编码，各SWIDTH字节。
 */
#define HECDSA_WIDE_TEST(SIZE,SWIDTH,CURVE,PRIVA_HEX,PUBA_HEX,SHA1_HASH_HEX,SHA1_SIG_HEX,SHA256_HASH_HEX,SHA256_SIG_HEX,HIGHS_HASH_HEX,HIGHS_SIG_HEX) \
do \
{ \
    const char *curve_name=#CURVE; \
    const hecdsa##SIZE##_curve_t *curve=&hecdsa##SIZE##_curve_##CURVE; \
    hecdsa##SIZE##_private_key_t priv_a; \
    hecdsa##SIZE##_public_key_t pub_a; \
    hecdsa##SIZE##_signature_ex_t sha1_sig,sha256_sig,highs_sig,signature; \
    hecdsa##SIZE##_signature_t legacy_sig; \
    uint8_t sha1_hash[20],sha256_hash[32],highs_hash[SWIDTH-1],legacy_hash[SWIDTH-1]; \
    bool data_ok=hecdsa_wide_test_hex(PRIVA_HEX,priv_a,sizeof(priv_a)) \
                 && hecdsa_wide_test_hex(PUBA_HEX,pub_a,sizeof(pub_a)) \
                 && hecdsa_wide_test_hex(SHA1_HASH_HEX,sha1_hash,sizeof(sha1_hash)) \
                 && hecdsa_wide_test_hex(SHA1_SIG_HEX,sha1_sig,sizeof(sha1_sig)) \
                 && hecdsa_wide_test_hex(SHA256_HASH_HEX,sha256_hash,sizeof(sha256_hash)) \
                 && hecdsa_wide_test_hex(SHA256_SIG_HEX,sha256_sig,sizeof(sha256_sig)) \
                 && hecdsa_wide_test_hex(HIGHS_HASH_HEX,highs_hash,sizeof(highs_hash)) \
                 && hecdsa_wide_test_hex(HIGHS_SIG_HEX,highs_sig,sizeof(highs_sig)); \
    hecdsa_wide_test_report(curve_name,"vector",data_ok,&ok); \
    if(!data_ok) \
    { \
        break; \
    } \
    /* 公钥与私钥一致 */ \
    { \
        hecdsa##SIZE##_public_key_t pub_check; \
        bool pk_ok=hecdsa##SIZE##_public_key_from_private(curve,pub_check,priv_a) \
                   && (memcmp(pub_check,pub_a,sizeof(pub_a))==0); \
        hecdsa_wide_test_report(curve_name,"public key",pk_ok,&ok); \
    } \
    /* OpenSSL固定签名验签: SHA-1(160/224位)与SHA-256(截断到n位数) */ \
    { \
        bool sha1_ok=hecdsa##SIZE##_verify_ex(curve,pub_a,sha1_hash,sizeof(sha1_hash),sha1_sig)!=0; \
        bool sha256_ok=hecdsa##SIZE##_verify_ex(curve,pub_a,sha256_hash,sizeof(sha256_hash),sha256_sig)!=0; \
        hecdsa_wide_test_report(curve_name,"openssl verify",sha1_ok && sha256_ok,&ok); \
    } \
    /* 高s向量: s=n-1需要SWIDTH字节，必须完整参与验证 */ \
    { \
        bool high_bit_set=(highs_sig[SWIDTH]!=0) && (highs_sig[SWIDTH-1]!=0); \
        bool high_ok=hecdsa##SIZE##_verify_ex(curve,pub_a,highs_hash,sizeof(highs_hash),highs_sig)!=0; \
        hecdsa_wide_test_report(curve_name,"high s verify",high_bit_set && high_ok,&ok); \
    } \
    /* 高s值被截断(丢弃最高字节)后必须验证失败，不能静默截断 */ \
    { \
        hecdsa##SIZE##_signature_ex_t truncated; \
        for(size_t i=0; i<SWIDTH-1; i++) \
        { \
            truncated[i]=highs_sig[i+1]; \
            truncated[(SWIDTH-1)+i]=highs_sig[SWIDTH+i+1]; \
        } \
        memset(truncated+2*(SWIDTH-1),0,2); \
        bool rejected=hecdsa##SIZE##_verify_ex(curve,pub_a,highs_hash,sizeof(highs_hash),truncated)==0; \
        hecdsa_wide_test_report(curve_name,"high s truncation rejected",rejected,&ok); \
    } \
    /* 旧接口(固定字节宽度)对合法固定签名仍然正确 */ \
    { \
        memset(legacy_hash,0,sizeof(legacy_hash)); \
        memcpy(legacy_hash+sizeof(legacy_hash)-sizeof(sha1_hash),sha1_hash,sizeof(sha1_hash)); \
        for(size_t i=0; i<SWIDTH-1; i++) \
        { \
            legacy_sig[i]=sha1_sig[i+1]; \
            legacy_sig[(SWIDTH-1)+i]=sha1_sig[SWIDTH+i+1]; \
        } \
        bool legacy_ok=hecdsa##SIZE##_verify(curve,pub_a,legacy_hash,legacy_sig)!=0; \
        hecdsa_wide_test_report(curve_name,"legacy verify",legacy_ok,&ok); \
    } \
    /* 旧接口无法表示高s：截断后的固定签名必须失败 */ \
    { \
        for(size_t i=0; i<SWIDTH-1; i++) \
        { \
            legacy_sig[i]=highs_sig[i+1]; \
            legacy_sig[(SWIDTH-1)+i]=highs_sig[SWIDTH+i+1]; \
        } \
        bool legacy_rejected=hecdsa##SIZE##_verify(curve,pub_a,highs_hash,legacy_sig)==0; \
        hecdsa_wide_test_report(curve_name,"legacy high s rejected",legacy_rejected,&ok); \
    } \
    /* 扩展签名/验签往返 */ \
    { \
        bool sign_sha1=hecdsa##SIZE##_sign_ex(curve,priv_a,sha1_hash,sizeof(sha1_hash),signature)!=0 \
                       && hecdsa##SIZE##_verify_ex(curve,pub_a,sha1_hash,sizeof(sha1_hash),signature)!=0; \
        bool sign_sha256=hecdsa##SIZE##_sign_ex(curve,priv_a,sha256_hash,sizeof(sha256_hash),signature)!=0 \
                         && hecdsa##SIZE##_verify_ex(curve,pub_a,sha256_hash,sizeof(sha256_hash),signature)!=0; \
        hecdsa_wide_test_report(curve_name,"sign_ex roundtrip",sign_sha1 && sign_sha256,&ok); \
    } \
    /* 旧接口签名/验签往返仍使用固定宽度 */ \
    { \
        bool sign_ok=hecdsa##SIZE##_sign(curve,priv_a,legacy_hash,legacy_sig)!=0 \
                     && hecdsa##SIZE##_verify(curve,pub_a,legacy_hash,legacy_sig)!=0; \
        hecdsa_wide_test_report(curve_name,"legacy sign roundtrip",sign_ok,&ok); \
    } \
    /* 参数与非法值 */ \
    { \
        hecdsa##SIZE##_signature_ex_t bad; \
        memcpy(bad,sha1_sig,sizeof(bad)); \
        memset(bad,0,SWIDTH); \
        bool zero_r=hecdsa##SIZE##_verify_ex(curve,pub_a,sha1_hash,sizeof(sha1_hash),bad)==0; \
        memcpy(bad,sha1_sig,sizeof(bad)); \
        memset(bad+SWIDTH,0,SWIDTH); \
        bool zero_s=hecdsa##SIZE##_verify_ex(curve,pub_a,sha1_hash,sizeof(sha1_hash),bad)==0; \
        bool null_hash=hecdsa##SIZE##_verify_ex(curve,pub_a,NULL,sizeof(sha1_hash),sha1_sig)==0; \
        bool zero_length=hecdsa##SIZE##_verify_ex(curve,pub_a,sha1_hash,0,sha1_sig)==0; \
        bool sign_reject=hecdsa##SIZE##_sign_ex(curve,priv_a,NULL,sizeof(sha1_hash),signature)==0 \
                          && hecdsa##SIZE##_sign_ex(curve,priv_a,sha1_hash,0,signature)==0; \
        hecdsa_wide_test_report(curve_name,"negative",zero_r && zero_s && null_hash && zero_length && sign_reject,&ok); \
    } \
} while(0)

static bool hecdsa_wide_test(void)
{
    bool ok=true;
    HECDSA_WIDE_TEST(160,HECDSA160_MAX_BYTES,secp160k1,
                     "1F2E3D4C5B6A798897A6B5C4D3E2F10011223344",
                     "0239CD9A5FC80D5C66269E08F5EF0288A386C4671A",
                     "889B8813219E7B3FA03BF52087503B60EDDFF09A",
                     "0096C1428A8BBFC105E9783FEAA4A65EA6BEF6117A0053D5A4A8E7BA6F5C23CE8219499728C83FCD08A0",
                     "590B850B157745F5F2C10FF2216DACFD6D2A90131320E29EB471F59DD5F9C758",
                     "00C66331CF3822F35DD285AC250196C8E5B772DBA10025F965785610DCB2B1CE1C3BE8C4A6355B5F6BA4",
                     "6EB200154ED08B35919C2B2B1DBF6CB39D77F0C0",
                     "000B3A3D064E94959C757569E122A96951F8049CD70100000000000000000001B8FA16DFAB9ACA16B6B2");
    HECDSA_WIDE_TEST(160,HECDSA160_MAX_BYTES,secp160r1,
                     "0A1B2C3D4E5F60718293A4B5C6D7E8F900112233",
                     "02F1D6CAB7FDF66376ECEE4064D281F695E3FD0EBD",
                     "889B8813219E7B3FA03BF52087503B60EDDFF09A",
                     "003A42166CE28487D28E7C2134F629F55ACD17FBE50042F1DB3D1FDCBBE972FCA12F1E2F7B113722C3AD",
                     "590B850B157745F5F2C10FF2216DACFD6D2A90131320E29EB471F59DD5F9C758",
                     "00472A994DB461F27B6B55009393DE62F0ECA48BAE002CDFAD68B2F25C7F120727C5DE59DDC2D1A2DC43",
                     "EEEFE10709ADC3A4B1C7B4B0658BE0993E65FE81",
                     "00C5433B32AF70EB548D7FFDB9F39BDABA6A00A4060100000000000000000001F4C8F927AED3CA752256");
    HECDSA_WIDE_TEST(160,HECDSA160_MAX_BYTES,secp160r2,
                     "778899AABBCCDDEEFF00112233445566778899AA",
                     "02707B7FCF16B2B15D2188112FF0F291B5ADD4F06A",
                     "889B8813219E7B3FA03BF52087503B60EDDFF09A",
                     "007335DBBEADBA64A3E57DF70FB349CE0EEBC64C45000D408F70F556B927824D1E4481AC8B666160913F",
                     "590B850B157745F5F2C10FF2216DACFD6D2A90131320E29EB471F59DD5F9C758",
                     "0097C3A8E8BC0CA8476DDE819A4825F6C42F52D92500B3F94F50052EF90692FB07205481224787638DBF",
                     "5FE3620F88BCCEECCF443425B126D3434D99C260",
                     "009E0A4D6899A7A013ADB359B648D155483D3C54630100000000000000000000351EE786A818F3A1A16A");
    HECDSA_WIDE_TEST(224,HECDSA224_MAX_BYTES,secp224k1,
                     "0102030405060708090A0B0C0D0E0F101112131415161718191A1B1C",
                     "03D5A80B38F666C504380969227AC0A719E44EDF12D90BEA6BA4F6573E",
                     "889B8813219E7B3FA03BF52087503B60EDDFF09A",
                     "003C790DF0D5B2670C4DC0E4A9AD911B32B86EEEC392419144ADA8ACEE008C0FCAFDD59A6EBA18E3BF6B1D56B406A3F574A7AE0DBCECA126E49C",
                     "590B850B157745F5F2C10FF2216DACFD6D2A90131320E29EB471F59DD5F9C758",
                     "00C57F40D51FAD73CEAB46EF9C3FD7CBB7AB5953876A389FFAFB603A1100A54E7AF6A625D98E770C2AEFA3F067250359E6B534C6E098557A29C9",
                     "2FA061D1A3A9F9F999C358E57F30A601483663D65546B649D2FB2BD5",
                     "006BEE02FBD150DC3B58F5CC0DBC11BAB5A780E84494370737E942615D010000000000000000000000000001DCE8D2EC6184CAF0A971769FB1F6");
    return ok;
}

/*
 * 哈希截断一致性: SHA-256(32字节)在160/224位曲线下取最左侧n位。
 * 同一摘要对同一个签名，扩展接口与OpenSSL向量结果一致(已在上方验证)，
 * 此处补充哈希长度多1字节时结果必须不同，防止按字节简单填充。
 */
static bool hecdsa_wide_test_hash_truncation(void)
{
    bool ok=true;
    static const char *pub_hex="0239CD9A5FC80D5C66269E08F5EF0288A386C4671A";
    static const char *sig_hex="00C66331CF3822F35DD285AC250196C8E5B772DBA10025F965785610DCB2B1CE1C3BE8C4A6355B5F6BA4";
    hecdsa160_public_key_t pub;
    hecdsa160_signature_ex_t sig;
    uint8_t digest[32];
    bool data_ok=hecdsa_wide_test_hex(pub_hex,pub,sizeof(pub))
                 && hecdsa_wide_test_hex(sig_hex,sig,sizeof(sig))
                 && hecdsa_wide_test_hex("590B850B157745F5F2C10FF2216DACFD6D2A90131320E29EB471F59DD5F9C758",digest,sizeof(digest));
    bool base_ok=data_ok && hecdsa160_verify_ex(&hecdsa160_curve_secp160k1,pub,digest,sizeof(digest),sig);
    /* 在摘要前补充1字节：取最左侧161位，前导位变化必须导致验证失败 */
    uint8_t extended[33];
    extended[0]=0x01;
    memcpy(extended+1,digest,sizeof(digest));
    bool extended_rejected=data_ok && !hecdsa160_verify_ex(&hecdsa160_curve_secp160k1,pub,extended,sizeof(extended),sig);
    hecdsa_wide_test_report("secp160k1","hash truncation",base_ok && extended_rejected,&ok);
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool wide=hecdsa_wide_test();
    bool truncation=hecdsa_wide_test_hash_truncation();
    return (wide && truncation)?0:1;
}
