/*
 * hbox 单元测试
 * PKCS#12/PKCS#8解析健壮性测试。
 */
#include <initializer_list>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "hbox.h"

static const char pkcs8_keylength_mismatch[]=
    "3081a6306206092a864886f70d01050d3055303406092a864886f70d01050c30270410000102030405060708090a0b0c"
    "0d0e0f02020800020110300c06082a864886f70d02090500301d060960864801650304012a0410101112131415161718"
    "191a1b1c1d1e1f04406481597b3a281d190f569681b1aec41d039d0e47e41d879c3a37a615835c7b1c7142ec81e364b3"
    "b00fa4376e4ae0042fc5d289e2cf5d1d7d0a4e0ce6b78ef94e"
;
static const size_t pkcs8_keylength_mismatch_length=169;
static const char pkcs8_keylength_plain[]=
    "302e020100300506032b657004220420fcb49b2f6225c425aa46a86167c508393650ded2aeb62719a9c953a7934dcb5a"
;
static const size_t pkcs8_keylength_plain_length=48;

static const char empty_p12_hex[]=
    "308206af0201033082066506092a864886f70d010701a0820656048206523082064e3082030a06092a864886f70d0107"
    "06a08202fb308202f7020100308202f006092a864886f70d010701305f06092a864886f70d01050d3052303106092a86"
    "4886f70d01050c302404106c1d6adb1f7efba9c2e00c8736b5ba3302020800300c06082a864886f70d02090500301d06"
    "0960864801650304012a041095a475e37bb52e88ee07216ec8d4817c8082028064a59490fc64a44af5cecb2cab9be02a"
    "23d8bf3ff9f4d294ae1d08a558d873f4e282a8d60a96129fa355fe096e08c5c788bb1655e82009dc89acfb8b29530c99"
    "23065671f9171c3a5bfc423d2896fbe98ac1e8edbb85f105ec39125634138c665d1ccbb117fe72a719180c713e36a0da"
    "1027ea32b4ce1e8ed4e324e984b22b8c0eb6122f8660f64803a99d0479ed94b4bca3d76ea8162bc87165f9c35c515156"
    "6812315790ecb25b1c3c89a43ecebae0e69265c6c430c677e47edb84dece71a269c9303a3a44e20d9ef9f754069f0039"
    "980c42ab3e17a89ed8623014b9e2dba186928871a935a3cfa985d3469078b9c37b8d8cec486f93b8566f83bb482ce53d"
    "67c2935975e36febd8cf62ac0d5a494b70d8556e4c1ec91ac9445c909f2f3a979a23fc3b5c5fb0c99a163488ab095ce4"
    "0aede4e749ed5fbb59f06fd81977453137eeb57abd9df52ba9df4dd2c9de52220190e45dd80d57f18af385162b53bbd9"
    "058a4414985f2fe25b7094ba889c43b435390381e9ae2fc3505e65b9822617e2ad1698bca4c0e3f485638d6c71ceb23d"
    "79d7575c968119edb253d03a81b6e55a25948275045086874b6b3080ed8f0336e3e039d731f130abed2d97c984d261eb"
    "09e1f58e8a5443f867f7d96d55a40d6826d0a1447658965cf6891518ba321c96f6e075bb618facc90e3153f703998e61"
    "a9f942de4bb18ae215455698dff208bd268f421f9b2a02ee8358d7ca6aa3c0f6d2d0a4ccd03108e9c8bb46926726f547"
    "13f98c34b72cbb38eff13eb6a7589b76d23a15a291498c69f0ca9de22b427a0ce000faada2d01e8faec8774dc48c033e"
    "d77d264ac96682052f293443e662e902f3512ae96341e260f75b0e1c13cf2c1dae9284f56887a9370e24195287e50650"
    "3082033c06092a864886f70d010701a082032d048203293082032530820321060b2a864886f70d010c0a0102a08202e9"
    "308202e5305f06092a864886f70d01050d3052303106092a864886f70d01050c30240410fbf772c69c872411617cfccb"
    "c32b484302020800300c06082a864886f70d02090500301d060960864801650304012a041044b7bfc746e77dfab1c77b"
    "b92e5cdc5804820280e30b5c8b3b855c4aa00b8ba0073cd92f9e85976dca0990d2b8bcb27c67faf98b90e8ababffd89f"
    "a7f5d9c0a7ba86f4429f92bc6e7d7eff7eb063c202f58f33e50d7802ceaac040c8a462565b4ceea8527d26a9bc244752"
    "92cae3d3129ee8a7e747bccf14fc5763794038f4264e92f1ac648bc6637d81ac0a6861fd4cb221c582c37eb485cf56fd"
    "d31797bcbd72fb98d0a2680fe254e42dd59862246a9fa392a23748edd76b7dcb9d3d33ab2be401473085c49efb39f3ad"
    "d636c5b5f7db5b050d8ae43e0fefe89b8bef067ab2ad8ec94111afbe673b46598d192e07ff5a196b7636c5dd17394a67"
    "e897bd80e8d12a5ceb166ab6c8f8d4a204ea608cf09d7decb0d4f453acbd1cfe1d89a15d027def28243a657aedc311ce"
    "f18c1049fc89f88e90b2f33434c73faaf686f47eefd295e34316ae843fe712ccf0ecb68cd48d1bc21fa7dacb8fa61317"
    "e677b2eb89b6f35354025eb80fc2fe635f89c000ce135ef5612fe35f2d676a6c2071975c5c2a5b14a63ef848ba482c54"
    "8b9119ab7ee51dbd8214c38652ef77d61f8a11758c3b06328175ae2f0e648f4abeca0463d0f8a766ecc391e04a0f4a64"
    "33613be6835a07925f33fc69da8aa6cb7a18556a053907aabba9fd127d857aa49194b14fd09e2d5e66aeac1690e2bce5"
    "af714a0f8d87b31f7deace31ea287b1bc5af7625452e7385f2c150f1f813e499846ab9a4c2c4bdcb5506e418079ef897"
    "771fcc90a45d624f6e0f138b3e837cc7faf36c97f80563c1bb98cc5979c3aa08aa3d22dcffe97b3890bc50de7acb1b02"
    "696b8ee180b6601ad383214a59b27cc0113724c660792facddfc19bd75347367ade19413e2c29d275e71169feb19edd0"
    "a1124bdd3a2c207427b91a07b462245bf1ccd4ac1fd8a60d453125302306092a864886f70d010915311604144159e0e6"
    "e967dfe345eef4f372e920473558bec130413031300d06096086480165030402010500042051e9898ed8893a3152a6d0"
    "c83c204620d8c88e0f0dd922705c1b6cb6212b687a040820a670a137771c7f02020800"
;
static const size_t empty_p12_hex_length=1715;

static bool hp_test_decode(const char *hex,size_t hex_length,std::vector<uint8_t> &out)
{
    if(strlen(hex)!=(hex_length*2))
    {
        return false;
    }
    out.resize(hex_length);
    for(size_t i=0; i<hex_length; i++)
    {
        unsigned int byte=0;
        if(sscanf(&hex[i*2],"%02x",&byte)!=1)
        {
            return false;
        }
        out[i]=(uint8_t)byte;
    }
    return true;
}

static void hp_test_push_length(std::vector<uint8_t> &out,size_t length)
{
    if(length<128)
    {
        out.push_back((uint8_t)length);
        return;
    }
    size_t bytes=0;
    size_t value=length;
    while(value>0)
    {
        value>>=8;
        bytes++;
    }
    out.push_back((uint8_t)(0x80|bytes));
    for(size_t i=0; i<bytes; i++)
    {
        out.push_back((uint8_t)(length>>(8*(bytes-1-i))));
    }
}

static std::vector<uint8_t> hp_test_tlv(uint8_t tag,const std::vector<uint8_t> &content)
{
    std::vector<uint8_t> out;
    out.push_back(tag);
    hp_test_push_length(out,content.size());
    out.insert(out.end(),content.begin(),content.end());
    return out;
}

static std::vector<uint8_t> hp_test_concat(const std::vector<uint8_t> &left,const std::vector<uint8_t> &right)
{
    std::vector<uint8_t> out=left;
    out.insert(out.end(),right.begin(),right.end());
    return out;
}

static std::vector<uint8_t> hp_test_oid(std::initializer_list<uint8_t> content)
{
    std::vector<uint8_t> value(content);
    return hp_test_tlv(0x06,value);
}

static std::vector<uint8_t> hp_test_pfx(size_t cert_count,bool pbmac1)
{
    static const std::vector<uint8_t> oid_data=hp_test_oid({0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x01});
    static const std::vector<uint8_t> oid_cert_bag=hp_test_oid({0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x0A,0x01,0x03});
    static const std::vector<uint8_t> oid_x509=hp_test_oid({0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x16,0x01});
    std::vector<uint8_t> cert_der={0x30,0x03,0x02,0x01,0x00};
    std::vector<uint8_t> cert_bag=hp_test_tlv(0x30,hp_test_concat(oid_x509,hp_test_tlv(0xA0,hp_test_tlv(0x04,cert_der))));
    std::vector<uint8_t> safe_bag=hp_test_tlv(0x30,hp_test_concat(oid_cert_bag,hp_test_tlv(0xA0,cert_bag)));
    std::vector<uint8_t> safe_contents_content;
    for(size_t i=0; i<cert_count; i++)
    {
        safe_contents_content.insert(safe_contents_content.end(),safe_bag.begin(),safe_bag.end());
    }
    std::vector<uint8_t> safe_contents=hp_test_tlv(0x30,safe_contents_content);
    std::vector<uint8_t> authenticated_safe=hp_test_tlv(0x30,
            hp_test_tlv(0x30,hp_test_concat(oid_data,hp_test_tlv(0xA0,hp_test_tlv(0x04,safe_contents)))));
    std::vector<uint8_t> pfx_content=hp_test_concat(hp_test_tlv(0x02,{0x03}),
            hp_test_tlv(0x30,hp_test_concat(oid_data,hp_test_tlv(0xA0,hp_test_tlv(0x04,authenticated_safe)))));
    if(pbmac1)
    {
        std::vector<uint8_t> pbmac1_oid=hp_test_oid({0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x05,0x0E});
        std::vector<uint8_t> algorithm=hp_test_tlv(0x30,hp_test_concat(pbmac1_oid,hp_test_tlv(0x05,{})));
        std::vector<uint8_t> digest(32,0);
        std::vector<uint8_t> digest_info=hp_test_tlv(0x30,hp_test_concat(algorithm,hp_test_tlv(0x04,digest)));
        std::vector<uint8_t> salt={0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08};
        std::vector<uint8_t> iterations={0x08,0x00};
        std::vector<uint8_t> mac_data=hp_test_tlv(0x30,hp_test_concat(digest_info,hp_test_concat(hp_test_tlv(0x04,salt),hp_test_tlv(0x02,iterations))));
        pfx_content=hp_test_concat(pfx_content,mac_data);
    }
    return hp_test_tlv(0x30,pfx_content);
}

int hpkcs12_hardening_test(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok=true;

    {
        std::vector<uint8_t> pfx=hp_test_pfx(16,false);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
        bool parsed=hpkcs12_parse_ex(pfx.data(),pfx.size(),NULL,0,&result,&status);
        bool count_ok=parsed && (result.certificate_count==16) && (status==HPKCS12_PARSE_STATUS_OK);
        printf("hcrypto pkcs12 hardening: 16 certificates=%d status=%d\r\n",(int)count_ok,(int)status);
        hpkcs12_result_free(&result);
        ok=count_ok && ok;
    }
    {
        std::vector<uint8_t> pfx=hp_test_pfx(HPKCS12_MAX_CERTIFICATES+1,false);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_OK;
        bool parsed=hpkcs12_parse_ex(pfx.data(),pfx.size(),NULL,0,&result,&status);
        bool reject=(!parsed) && (status==HPKCS12_PARSE_STATUS_ERROR) && (result.certificate_count==0);
        printf("hcrypto pkcs12 hardening: overflow certificates reject=%d status=%d\r\n",(int)reject,(int)status);
        ok=reject && ok;
    }
    {
        std::vector<uint8_t> pfx=hp_test_pfx(1,true);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_OK;
        bool parsed=hpkcs12_parse_ex(pfx.data(),pfx.size(),NULL,0,&result,&status);
        bool unsupported=(!parsed) && (status==HPKCS12_PARSE_STATUS_UNSUPPORTED_PBMAC1);
        printf("hcrypto pkcs12 hardening: PBMAC1 unsupported=%d status=%d\r\n",(int)unsupported,(int)status);
        ok=unsupported && ok;
    }
    {
        std::vector<uint8_t> pfx;
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
        bool decode_ok=hp_test_decode(empty_p12_hex,empty_p12_hex_length,pfx);
        bool valid=decode_ok && hpkcs12_parse_ex(pfx.data(),pfx.size(),NULL,0,&result,&status) && (status==HPKCS12_PARSE_STATUS_OK);
        hpkcs12_result_free(&result);
        std::vector<uint8_t> tampered=pfx;
        if(tampered.size()>=46)
        {
            tampered[tampered.size()-46]^=0x01;
        }
        status=HPKCS12_PARSE_STATUS_OK;
        bool tampered_reject=(tampered.size()==pfx.size())
                              && (!hpkcs12_parse_ex(tampered.data(),tampered.size(),NULL,0,&result,&status))
                              && (status==HPKCS12_PARSE_STATUS_ERROR);
        printf("hcrypto pkcs12 hardening: MAC valid=%d tampered-reject=%d\r\n",(int)valid,(int)tampered_reject);
        ok=valid && tampered_reject && ok;
    }
    {
        std::vector<uint8_t> encrypted;
        std::vector<uint8_t> plain_expected;
        static const uint8_t password[]="testpass";
        uint8_t *plain=NULL;
        size_t plain_length=0;
        bool decode_ok=hp_test_decode(pkcs8_keylength_mismatch,pkcs8_keylength_mismatch_length,encrypted)
                       && hp_test_decode(pkcs8_keylength_plain,pkcs8_keylength_plain_length,plain_expected);
        bool rejected=decode_ok && (!hpkcs8_decrypt(encrypted.data(),encrypted.size(),password,sizeof(password)-1,&plain,&plain_length));
        printf("hcrypto pkcs12 hardening: PBKDF2 keyLength mismatch reject=%d\r\n",(int)rejected);
        if(plain!=NULL)
        {
            hfree(plain);
        }
        ok=rejected && ok;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpkcs12_hardening_test(argc,argv);
}
