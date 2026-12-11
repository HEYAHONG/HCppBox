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

/* OpenSSL生成的PKCS#12样本,密码为"testpass",MAC分别使用sha384与sha512。 */
static const char mac_sha384_p12_hex[]=
    "308204850201033082042b06092a864886f70d010701a082041c04820418308204143082029a06092a864886f70d0107"
    "06a082028b308202870201003082028006092a864886f70d010701305f06092a864886f70d01050d3052303106092a86"
    "4886f70d01050c302404108eedb9558bd564ee8ce862749e1d338c02020800300c06082a864886f70d02090500301d06"
    "0960864801650304012a041060f419b0a5fcb2a3e09673572c47ba5f808202102910002d5527456552696f34c0582c4f"
    "d9cd113939294ad634c1da89ace3c17e8b0be5064472dd4a4fb004424c40f9106bc04d00fd4d5949b92e001b3779b6c7"
    "ce521be53ad6597ac69093dd0c451a81890a58f41773afdc64d5ffaed9724e3811ab4758e68d5f20cb5ee912eb1f4c40"
    "66f084a564ae675e829731db5f90d465fd2840404f8091f64d7e27d2111d5453a6e765f2ccccdc10a383d8ef631daea1"
    "d646290d460beb2b4bf393b38e5f7df723134fbaa2c2a3eb984482c1f8ff5835c4ca80cc95713b6e8ab3846491abb7f1"
    "3a50cef9daa67318ae97ba1475fdba1cd120ce4d360cb92278f3e76075ef5d5cd2cb43165cbfe21f10cbed8c48b3e217"
    "a637bb373b5fb8b324392e8b0079d153f93558b357e86d432c48853adee161eb0031233634d2373ecdd77bd4a587378c"
    "9cb7687c6d6b239958590f07a95081c0604c8a83f4ea23c53c3b4f59c7aa9e7a4d921e734fc681d1b077230e45bbde73"
    "d07a68530a59ff8bcb110ed39ed9a4d9106de2bf9fc381df42a8345620c90f1beda3cd89f2b36f4f060f08ec13064f3c"
    "0dbf1cce1cf41f67bb5cb872857ca055058a0169affc983bb51ef30132bbc677991560843553dd553626f5be3bd524d5"
    "b2f2265cee90258449cb0f7adfe64a3724bbbc21cb8d18cf6ff5afc1b39db28f3e82c98fe62f1686b92f71af4ceae80a"
    "ad0e1ddcda3f6e88650b525ee1cf92b7e79bd146114fa765a822928df0b912e63082017206092a864886f70d010701a0"
    "8201630482015f3082015b30820157060b2a864886f70d010c0a0102a081f73081f4305f06092a864886f70d01050d30"
    "52303106092a864886f70d01050c30240410c684ea7d8e896ab2fcfcb538c3dd3bbf02020800300c06082a864886f70d"
    "02090500301d060960864801650304012a0410241698e629ea0c39c7d617777984d3c7048190cb708039d5ceca597f93"
    "3ac8cd42029f9a39c8ea716a2f442484920a5880e068158fcfaa04e40991fbdc2c662db80ce72605bce1143d55567f6e"
    "497d1f16f9b6dfb39fec14eaf0d66e8517ecdc5148c08e63756ad2d9001ca5a226b789cd4a12d2bedd335a9a7e2998c9"
    "3ddb645c1f85d3a088e33a64fec689371d484487abd16402461f527e66e2a82c2a2fd885de6b314e302306092a864886"
    "f70d010915311604146c39e77980d1be3c8ac4f66652610f9912342430302706092a864886f70d010914311a1e180070"
    "003100320020006d006100630020007400650073007430513041300d0609608648016503040202050004302d7ada921e"
    "de41c179810ab3649dbcaabfbd9294af2c345dc06375f8fa815bf98b76bda46f82aa06a62f83a9bbbc95ee04088252cf"
    "3c2e895f3d02020800"
;
static const size_t mac_sha384_p12_hex_length=1161;

static const char mac_sha512_p12_hex[]=
    "308204950201033082042b06092a864886f70d010701a082041c04820418308204143082029a06092a864886f70d0107"
    "06a082028b308202870201003082028006092a864886f70d010701305f06092a864886f70d01050d3052303106092a86"
    "4886f70d01050c30240410c16e50e8e1fc4e150c6634b6f597437602020800300c06082a864886f70d02090500301d06"
    "0960864801650304012a041039c81cf483276773d43aba1d929c9ae5808202103b80508b6961a3939f218fd71258b266"
    "1c0ba911985d3fc33f75727536a760deb97ca401a9c2d371479ddba80d6e58b095fba85c151f3bc55ffb5807fe402684"
    "af752ecc859873da2fc6fb71579f837e313d8b4e97773f0f7a1c8158b5ac0a240f69a6be838d3ce88b1d1bed34f7b124"
    "2afc0e299830c09786e4efd264d39dbb6e74900dd942eb428dc5d6a6b67792515cebc8c24ef41a7462e7546232d112a5"
    "985aa00d607a22623d9a3426fd047d542f17f98c845965e1d4dd7c6a34c7cc2146205989a3721eda61c71530754965fb"
    "965509764aafda89eeefc998fa488209387ec8cdf8a10fb83e44699cf5f9a6289b03d59dba4b8b75a2f91203660cdace"
    "3fee3991677a94e19f8dff5eabea02689ae333aca3aed8e1e4f0f4b739bb9c53c979961628f4b7d0f4b642c5d7de97ac"
    "65ae86b318142096d6b7129a81552f713684e1e83e41e6d637bb1e7513eacef916ea9557ce398daff04961d831f52aa4"
    "8254b71ffe3fe7793d98aa3729632ed915f7721d3fa9d2a158b3939c7b3420011243e54ed81ca622f7159db437f70557"
    "c27cc681249a05bf0c54a93a9f8a0112e15f6f98d93d6c3b54875c78ba19b016d607ab7720ca825645e6150b203b608d"
    "799bc73a93620f1c9969f27c6ebb4712af1e0580740a5a3c5a99a6f34c6787388aa06367a7c4063e1e2cd6136e581994"
    "639286d8f6d775a0b150ff1bdcc9f951f495d2caef78ab68c3bcdaa3d8042f253082017206092a864886f70d010701a0"
    "8201630482015f3082015b30820157060b2a864886f70d010c0a0102a081f73081f4305f06092a864886f70d01050d30"
    "52303106092a864886f70d01050c302404107b4d180369388bcb047d95810a16445602020800300c06082a864886f70d"
    "02090500301d060960864801650304012a041043420bfedfb7c3a2d77d937ed4771e460481907fa4bff312147d31395e"
    "349521c4dea8cc67da0708d978afc57105a4d7bd28e5d613864f419788fd5d78c50b61a7d9f558f8273e3be346a49d7b"
    "86615b11f653b960cc7f867b97f8b2dcfaa318fa7fa2dfc049ac9f0c200bf937eeb1e2299ea1cc41b91eaf4e3dd6eef7"
    "08fe06b3a2a2c397fb2d6f93dd518493625e686f075088765a343510b53431eb62eb07ad6ed6314e302306092a864886"
    "f70d010915311604146c39e77980d1be3c8ac4f66652610f9912342430302706092a864886f70d010914311a1e180070"
    "003100320020006d006100630020007400650073007430613051300d0609608648016503040203050004408c5205b645"
    "4865413a6f4df138ac34cfc5aabda33ea2d8b2338442ae98fca3a0f036d376747b13e66fd8555924c6c8c89a9258ac5a"
    "3a07d32d033fa720a5d6e204089be5f2a8403c7ed702020800"
;
static const size_t mac_sha512_p12_hex_length=1177;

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

static std::vector<uint8_t> hp_test_pfx(size_t cert_count,bool pbmac1,bool with_key=false)
{
    static const std::vector<uint8_t> oid_data=hp_test_oid({0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x07,0x01});
    static const std::vector<uint8_t> oid_key_bag=hp_test_oid({0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x0A,0x01,0x01});
    static const std::vector<uint8_t> oid_cert_bag=hp_test_oid({0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x0C,0x0A,0x01,0x03});
    static const std::vector<uint8_t> oid_x509=hp_test_oid({0x2A,0x86,0x48,0x86,0xF7,0x0D,0x01,0x09,0x16,0x01});
    std::vector<uint8_t> cert_der={0x30,0x03,0x02,0x01,0x00};
    std::vector<uint8_t> cert_bag=hp_test_tlv(0x30,hp_test_concat(oid_x509,hp_test_tlv(0xA0,hp_test_tlv(0x04,cert_der))));
    std::vector<uint8_t> safe_bag=hp_test_tlv(0x30,hp_test_concat(oid_cert_bag,hp_test_tlv(0xA0,cert_bag)));
    std::vector<uint8_t> safe_contents_content;
    if(with_key)
    {
        std::vector<uint8_t> key_bag=hp_test_tlv(0x30,hp_test_concat(oid_key_bag,hp_test_tlv(0xA0,cert_der)));
        safe_contents_content.insert(safe_contents_content.end(),key_bag.begin(),key_bag.end());
    }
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
        std::vector<uint8_t> pfx=hp_test_pfx(HPKCS12_MAX_CERTIFICATES+1,false,true);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_OK;
        bool parsed=hpkcs12_parse_ex(pfx.data(),pfx.size(),NULL,0,&result,&status);
        bool keep=(!parsed) && (status==HPKCS12_PARSE_STATUS_TOO_MANY_CERTS)
                  && (result.certificate_count==HPKCS12_MAX_CERTIFICATES)
                  && (result.key_der!=NULL) && (result.key_length==5);
        printf("hcrypto pkcs12 hardening: overflow keep key/certs=%d status=%d\r\n",(int)keep,(int)status);
        hpkcs12_result_free(&result);
        ok=keep && ok;

        hpkcs12_result_t legacy_result;
        bool legacy=hpkcs12_parse(pfx.data(),pfx.size(),NULL,0,&legacy_result);
        bool legacy_ok=(!legacy) && (legacy_result.certificate_count==0) && (legacy_result.key_der==NULL);
        printf("hcrypto pkcs12 hardening: overflow legacy parse=%d\r\n",(int)legacy_ok);
        hpkcs12_result_free(&legacy_result);
        ok=legacy_ok && ok;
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
        static const uint8_t password[]="testpass";
        static const uint8_t wrong_password[]="wrongpass";
        std::vector<uint8_t> pfx;
        bool decode_ok=hp_test_decode(mac_sha384_p12_hex,mac_sha384_p12_hex_length,pfx);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
        bool parsed=decode_ok && hpkcs12_parse_ex(pfx.data(),pfx.size(),password,sizeof(password)-1,&result,&status);
        bool sha384_ok=parsed && (status==HPKCS12_PARSE_STATUS_OK)
                       && (result.key_der!=NULL) && (result.certificate_count==1);
        printf("hcrypto pkcs12 hardening: MAC sha384=%d status=%d\r\n",(int)sha384_ok,(int)status);
        hpkcs12_result_free(&result);
        status=HPKCS12_PARSE_STATUS_OK;
        bool wrong=decode_ok && (!hpkcs12_parse_ex(pfx.data(),pfx.size(),wrong_password,sizeof(wrong_password)-1,&result,&status));
        bool sha384_wrong=wrong && (status==HPKCS12_PARSE_STATUS_ERROR);
        printf("hcrypto pkcs12 hardening: MAC sha384 wrong-password=%d\r\n",(int)sha384_wrong);
        ok=sha384_ok && sha384_wrong && ok;
    }
    {
        static const uint8_t password[]="testpass";
        static const uint8_t wrong_password[]="wrongpass";
        std::vector<uint8_t> pfx;
        bool decode_ok=hp_test_decode(mac_sha512_p12_hex,mac_sha512_p12_hex_length,pfx);
        hpkcs12_result_t result;
        hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_ERROR;
        bool parsed=decode_ok && hpkcs12_parse_ex(pfx.data(),pfx.size(),password,sizeof(password)-1,&result,&status);
        bool sha512_ok=parsed && (status==HPKCS12_PARSE_STATUS_OK)
                       && (result.key_der!=NULL) && (result.certificate_count==1);
        printf("hcrypto pkcs12 hardening: MAC sha512=%d status=%d\r\n",(int)sha512_ok,(int)status);
        hpkcs12_result_free(&result);
        status=HPKCS12_PARSE_STATUS_OK;
        bool wrong=decode_ok && (!hpkcs12_parse_ex(pfx.data(),pfx.size(),wrong_password,sizeof(wrong_password)-1,&result,&status));
        bool sha512_wrong=wrong && (status==HPKCS12_PARSE_STATUS_ERROR);
        printf("hcrypto pkcs12 hardening: MAC sha512 wrong-password=%d\r\n",(int)sha512_wrong);
        ok=sha512_ok && sha512_wrong && ok;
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
    {
        static const uint8_t wrapped_length_32[]={0x30,0x84,0xFF,0xFF,0xFF,0xFA};
        static const uint8_t wrapped_length_64[]={0x30,0x88,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xF6};
        const uint8_t *vectors[]={wrapped_length_32,wrapped_length_64};
        const size_t vector_lengths[]={sizeof(wrapped_length_32),sizeof(wrapped_length_64)};
        bool rejected=true;
        for(size_t i=0; i<(sizeof(vectors)/sizeof(vectors[0])); i++)
        {
            std::vector<uint8_t> content=hp_test_tlv(0x02,{0x03});
            content.insert(content.end(),vectors[i],vectors[i]+vector_lengths[i]);
            std::vector<uint8_t> pfx=hp_test_tlv(0x30,content);
            hpkcs12_result_t result;
            hpkcs12_parse_status_t status=HPKCS12_PARSE_STATUS_OK;
            bool parsed=hpkcs12_parse_ex(pfx.data(),pfx.size(),NULL,0,&result,&status);
            rejected=rejected && (!parsed) && (status==HPKCS12_PARSE_STATUS_ERROR);
            hpkcs12_result_free(&result);
        }
        printf("hcrypto pkcs12 hardening: wrapped length reject=%d\r\n",(int)rejected);
        ok=rejected && ok;
    }

    return ok?0:1;
}

int main(int argc,const char *argv[])
{
    return hpkcs12_hardening_test(argc,argv);
}
