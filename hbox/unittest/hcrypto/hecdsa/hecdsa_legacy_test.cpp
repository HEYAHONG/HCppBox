/*
 * hbox 单元测试
 * 测试内容按组件/子组件拆分。
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hbox.h"

static bool hecdsa_legacy_test_hex(const char *hex,uint8_t *value,size_t value_length)
{
    if(strlen(hex) != value_length*2)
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

static bool hecdsa_legacy_test_is_zero(const uint8_t *value,size_t value_length)
{
    for(size_t i=0; i<value_length; i++)
    {
        if(value[i]!=0)
        {
            return false;
        }
    }
    return true;
}

static void hecdsa_legacy_test_report(const char *curve,const char *item,bool pass,bool *ok)
{
    printf("hcrypto ecdsa legacy %s %s: %s\r\n",curve,item,pass?"ok":"failed");
    *ok=(*ok && pass);
}

/*
 * OpenSSL 向量说明：
 * - 私钥、公钥与共享密钥来自 OpenSSL test/recipes/30-test_evp_data/evppkey_ecdh.txt。
 * - 公钥为压缩形式(0x02/0x03 || x)，由向量中的未压缩公钥转换得到。
 * - 签名由 OpenSSL pkeyutl 对固定摘要生成，签名按 r || s 定长编码。
 */
#define HECDSA_LEGACY_CURVE_TEST(SIZE,CURVE,BYTES,PRIVA_HEX,PUBA_HEX,PRIVB_HEX,PUBB_HEX,SHARED_HEX,HASH_HEX,SIG_HEX,BADPUB_HEX,P_HEX,N_HEX,FF_INVALID) \
do \
{ \
    const char *curve_name=#CURVE; \
    const hecdsa##SIZE##_curve_t *curve=&hecdsa##SIZE##_curve_##CURVE; \
    hecdsa##SIZE##_private_key_t priv_a,priv_b,priv_edge; \
    hecdsa##SIZE##_public_key_t pub_a,pub_b,pub_check,pub_bad; \
    hecdsa##SIZE##_public_decompress_key_t decomp; \
    hecdsa##SIZE##_shared_key_t shared_ab,shared_ba,shared_expected,shared_bad; \
    hecdsa##SIZE##_hash_t hash,hash_bad; \
    hecdsa##SIZE##_signature_t signature,signature_bad; \
    bool data_ok=hecdsa_legacy_test_hex(PRIVA_HEX,priv_a,sizeof(priv_a)) \
                 && hecdsa_legacy_test_hex(PUBA_HEX,pub_a,sizeof(pub_a)) \
                 && hecdsa_legacy_test_hex(PRIVB_HEX,priv_b,sizeof(priv_b)) \
                 && hecdsa_legacy_test_hex(PUBB_HEX,pub_b,sizeof(pub_b)) \
                 && hecdsa_legacy_test_hex(SHARED_HEX,shared_expected,sizeof(shared_expected)) \
                 && hecdsa_legacy_test_hex(HASH_HEX,hash,sizeof(hash)) \
                 && hecdsa_legacy_test_hex(SIG_HEX,signature,sizeof(signature)) \
                 && hecdsa_legacy_test_hex(BADPUB_HEX,pub_bad,sizeof(pub_bad)) \
                 && hecdsa_legacy_test_hex(P_HEX,priv_edge,sizeof(priv_edge)); \
    hecdsa_legacy_test_report(curve_name,"vector",data_ok,&ok); \
    if(!data_ok) \
    { \
        break; \
    } \
    { \
        bool pk_ok=hecdsa##SIZE##_public_key_from_private(curve,pub_check,priv_a) \
                   && (memcmp(pub_check,pub_a,sizeof(pub_a))==0); \
        hecdsa_legacy_test_report(curve_name,"public key",pk_ok,&ok); \
    } \
    { \
        bool decomp_ok=hecdsa##SIZE##_public_key_decompress(curve,pub_a,decomp); \
        hecdsa_legacy_test_report(curve_name,"decompress",decomp_ok,&ok); \
    } \
    { \
        bool ecdh_ab=hecdsa##SIZE##_ecdh256_keygen(curve,pub_b,priv_a,shared_ab); \
        bool ecdh_ba=hecdsa##SIZE##_ecdh256_keygen(curve,pub_a,priv_b,shared_ba); \
        bool ecdh_ok=ecdh_ab && ecdh_ba \
                     && (memcmp(shared_ab,shared_expected,sizeof(shared_expected))==0) \
                     && (memcmp(shared_ba,shared_expected,sizeof(shared_expected))==0); \
        hecdsa_legacy_test_report(curve_name,"ecdh",ecdh_ok,&ok); \
    } \
    { \
        memset(shared_bad,0xA5,sizeof(shared_bad)); \
        bool bad_peer=(hecdsa##SIZE##_ecdh256_keygen(curve,pub_bad,priv_a,shared_bad)==0) \
                      && hecdsa_legacy_test_is_zero(shared_bad,sizeof(shared_bad)); \
        memset(priv_edge,0,sizeof(priv_edge)); \
        memset(shared_bad,0xA5,sizeof(shared_bad)); \
        bool zero_private=(hecdsa##SIZE##_ecdh256_keygen(curve,pub_b,priv_edge,shared_bad)==0) \
                          && hecdsa_legacy_test_is_zero(shared_bad,sizeof(shared_bad)); \
        bool n_private=true; \
        if((N_HEX)[0]!='\0') \
        { \
            bool n_decoded=hecdsa_legacy_test_hex(N_HEX,priv_edge,sizeof(priv_edge)); \
            memset(shared_bad,0xA5,sizeof(shared_bad)); \
            bool n_ecdh=(hecdsa##SIZE##_ecdh256_keygen(curve,pub_b,priv_edge,shared_bad)==0) \
                        && hecdsa_legacy_test_is_zero(shared_bad,sizeof(shared_bad)); \
            bool n_pub=(hecdsa##SIZE##_public_key_from_private(curve,pub_check,priv_edge)==0); \
            n_private=n_decoded && n_ecdh && n_pub; \
        } \
        hecdsa_legacy_test_report(curve_name,"ecdh negative",bad_peer && zero_private && n_private,&ok); \
    } \
    { \
        bool ff_private=true; \
        if(FF_INVALID) \
        { \
            memset(priv_edge,0xFF,sizeof(priv_edge)); \
            ff_private=(hecdsa##SIZE##_public_key_from_private(curve,pub_check,priv_edge)==0); \
        } \
        memset(priv_edge,0,sizeof(priv_edge)); \
        bool zero_private=(hecdsa##SIZE##_public_key_from_private(curve,pub_check,priv_edge)==0); \
        hecdsa_legacy_test_report(curve_name,"private boundary",ff_private && zero_private,&ok); \
    } \
    { \
        bool verify_ok=hecdsa##SIZE##_verify(curve,pub_a,hash,signature); \
        memcpy(hash_bad,hash,sizeof(hash)); \
        hash_bad[0]^=0x01; \
        bool hash_rejected=(hecdsa##SIZE##_verify(curve,pub_a,hash_bad,signature)==0); \
        memcpy(signature_bad,signature,sizeof(signature)); \
        signature_bad[0]^=0x01; \
        bool signature_rejected=(hecdsa##SIZE##_verify(curve,pub_a,hash,signature_bad)==0); \
        hecdsa_legacy_test_report(curve_name,"verify kat",verify_ok && hash_rejected && signature_rejected,&ok); \
    } \
    { \
        bool sign_ok=hecdsa##SIZE##_sign(curve,priv_a,hash,signature_bad) \
                     && hecdsa##SIZE##_verify(curve,pub_a,hash,signature_bad); \
        hecdsa_legacy_test_report(curve_name,"sign",sign_ok,&ok); \
    } \
    { \
        bool keygen_ok=true; \
        for(size_t i=0; i<4; i++) \
        { \
            hecdsa##SIZE##_public_key_t gen_pub; \
            hecdsa##SIZE##_private_key_t gen_priv; \
            bool gen=hecdsa##SIZE##_keygen(curve,gen_pub,gen_priv); \
            bool gen_decomp=gen && hecdsa##SIZE##_public_key_decompress(curve,gen_pub,decomp); \
            bool gen_derive=gen && hecdsa##SIZE##_public_key_from_private(curve,pub_check,gen_priv) \
                            && (memcmp(pub_check,gen_pub,sizeof(gen_pub))==0); \
            keygen_ok=keygen_ok && gen && gen_decomp && gen_derive; \
        } \
        hecdsa_legacy_test_report(curve_name,"keygen",keygen_ok,&ok); \
    } \
    { \
        memcpy(pub_bad,pub_a,sizeof(pub_bad)); \
        pub_bad[0]=0x04; \
        bool prefix_rejected=(hecdsa##SIZE##_public_key_decompress(curve,pub_bad,decomp)==0); \
        hecdsa_legacy_test_hex(P_HEX,priv_edge,sizeof(priv_edge)); \
        memset(pub_bad,0,sizeof(pub_bad)); \
        pub_bad[0]=0x02; \
        memcpy(pub_bad+1,priv_edge,sizeof(priv_edge)); \
        bool x_p_rejected=(hecdsa##SIZE##_public_key_decompress(curve,pub_bad,decomp)==0); \
        hecdsa_legacy_test_hex(BADPUB_HEX,pub_bad,sizeof(pub_bad)); \
        memset(shared_bad,0xA5,sizeof(shared_bad)); \
        bool wrong_curve_rejected=(hecdsa##SIZE##_public_key_decompress(curve,pub_bad,decomp)==0) \
                                  && (hecdsa##SIZE##_ecdh256_keygen(curve,pub_bad,priv_a,shared_bad)==0) \
                                  && hecdsa_legacy_test_is_zero(shared_bad,sizeof(shared_bad)); \
        hecdsa_legacy_test_report(curve_name,"point negative",prefix_rejected && x_p_rejected && wrong_curve_rejected,&ok); \
    } \
    { \
        hecdsa##SIZE##_curve_t tampered; \
        memcpy(&tampered,curve,sizeof(tampered)); \
        tampered.b[0]^=0x01; \
        bool tampered_verify=(hecdsa##SIZE##_verify(&tampered,pub_a,hash,signature)==0); \
        memcpy(&tampered,curve,sizeof(tampered)); \
        tampered.a_inv[0]^=0x01; \
        bool tampered_derive=!hecdsa##SIZE##_public_key_from_private(&tampered,pub_check,priv_a) \
                             || (memcmp(pub_check,pub_a,sizeof(pub_a))!=0); \
        hecdsa_legacy_test_report(curve_name,"tamper",tampered_verify && tampered_derive,&ok); \
    } \
} while(0)

static bool hecdsa_legacy_test(void)
{
    bool ok=true;
    HECDSA_LEGACY_CURVE_TEST(112,secp112r1,14,"aca8aa77f4058b0a5bacda16b9ae","029e0d4e0391d71400af733a78ce3a","6921B5FE844AB8F6614F8D4978FF","031b0f3591e6d6971dc35d3889bc08","a6cefb5aa7a352afe818749eb401","a4054b208d21b9f55df7b9b0f54a","2e694b140ebe55e61eb4b16b8fad2668246ead51be54b1a3de6145e2","0392782FB568E74359E55199E27364","DB7C2ABF62E35E668076BEAD208B","DB7C2ABF62E35E7628DFAC6561C5",1);
    HECDSA_LEGACY_CURVE_TEST(112,secp112r2,14,"20cf36e529f13a670a145b415099","0392782fb568e74359e55199e27364","03F681868FE3BCBE3673DCE64D6A","03d64ebf9814cef55b8001e94e0bb7","6bed2c55e233e9214d5898c4c12a","19aa105fec6fdc947d1fddd4101c","35bf1ec6237cd93a06d8754634060a6461d55925065c866302d15927","024BA30AB5E892B4E1649DD0928644","DB7C2ABF62E35E668076BEAD208B","36DF0AAFD8B8D7597CA10520D04B",1);
    HECDSA_LEGACY_CURVE_TEST(128,secp128r1,16,"8fd5cfa5c5f453f8c65667cb86098625","021f69f489ca7cee29efee4518ac4163a5","866C47771E1C2BEFA5DB41E92122B0D3","0334a8d2d07371fe010a61034d69bf6ff3","91ded46ac404afdbd708fdcc1cac6842","b723a1c117c82f931d877edf0f45b3e3","97520b47d0b4cfd2f50a99168dc3b755dd76f5f409263561b69d55ee8bf2c9b8","03055763714A51F9BE8B44F9BA47C7C00F","FFFFFFFDFFFFFFFFFFFFFFFFFFFFFFFF","FFFFFFFE0000000075A30D1B9038A115",1);
    HECDSA_LEGACY_CURVE_TEST(128,secp128r2,16,"2044a4a33ec67be8b0c6200da2b79482","03055763714a51f9be8b44f9ba47c7c00f","02A74D23C390FBA1BBC3989A7BC03B80","0304edc16d5adce52be1bcdf9f9964a1bb","dc32faa978008a694672076b756a1e4b","10b1053c728e2cf9b7b85b84563f668e","1c9c76b788872dc0c8d7facab14c2d1834d9eac69a9a41226b98420854ac3f72","021F69F489CA7CEE29EFEE4518AC4163A5","FFFFFFFDFFFFFFFFFFFFFFFFFFFFFFFF","3FFFFFFF7FFFFFFFBE0024720613B5A3",1);
    HECDSA_LEGACY_CURVE_TEST(160,secp160k1,20,"b9d37760e5cdd2ebb408bd9319974f61e354ffbd","03770eed1d2b6f2d4b25b1612cff12cd96aabe02f9","E5F3620855463CCD5A1EEC1752FBA1C68636C94F","020794cea8b666a9b74ff4b1cfb96dc3e8613e9c7f","5457d367346cc3e82031784f95ebcd856de0c735","e55fc6926abfb2ab26c39fa422028631738d95e6","82abeceaa3dad2977f0b441d116ec8598afd6322c4ad3f092169fbeb0f15e9f6a01b10fe81f782bc","028740DD431815ED772177F818DF21F6D6838D3775","FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFAC73","",0);
    HECDSA_LEGACY_CURVE_TEST(160,secp160r1,20,"d0a0ed6a215459df0d1b494ef532eece32d65c97","028740dd431815ed772177f818df21f6d6838d3775","B01230BF1E990018A786C8BE6C66A20AF7AD8AE5","0209dbe461a4679d9146175223d9fe99475c5072e9","87856536b6a295ea94d3e483d69c6212d5c7afcf","87f2e78d732bdf522e223f87bfd2e09ae6bd450e","9d8144910d28b471999f28d9be111a3371f30399076ba72de1f796bc5d08046c8793978c38451822","03770EED1D2B6F2D4B25B1612CFF12CD96AABE02F9","FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF7FFFFFFF","",0);
    HECDSA_LEGACY_CURVE_TEST(160,secp160r2,20,"8662ce00918db92a195023787f43a72d9eab4524","030f48dbe1250a213047e28d7abe265abb6bd973a2","D749A3CD1D83CB408B9A6FCC4C01D36F90817A73","036acd801c4a28f3028dafce632e2bcb5af2c97f6e","5481e282c47cbd37c84873847c4fc2f31fc15a1a","f89a429e6bb0fdaff6d16d5fd5f84a8057a5581a","f6120d4b27bd5c641ad86df346f6a243db64ec00427a230d7d29af0dca8b358f173b70de07b82306","0252DCB034293A117E1F4FF11B30F7199D3144CE6E","FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFAC73","",0);
    HECDSA_LEGACY_CURVE_TEST(192,secp192k1,24,"b317729e1ccb1a57f28e47fa2d0a674b413daa18dab71e15","02cff8bf521a5dcaeb099ebe42f026790c347a7423945f5ee9","7C0573D51902980B0D2FEC3637C1955A73287252321B5329","02e023b870d8b4a3eae377c8be67bc738e90c88fb5a94aafe0","6a4daca0412284172e8fcaafa0d9df76257d899752bf0f23","1f6f3cd8727fc9947e1cfdd055a9570bec6b256d14079abd","aa7fb3ed6a1b87deec76ba8229ee3c6988165dfd825d97c7968b7da5c1a490812f6f7c4854add1796495c36067baa85f","02CC487C093EAEFAD556B0A516CA2C1DEEB834A783859E14F8","FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFEE37","FFFFFFFFFFFFFFFFFFFFFFFE26F2FC170F69466A74DEFD8D",1);
    HECDSA_LEGACY_CURVE_TEST(192,prime192v2,24,"2d22e2aaa5173bac462e1b1d5a743c5cbeca34340670f9f5","02cc487c093eaefad556b0a516ca2c1deeb834a783859e14f8","204E3A960B5FE21EBBCA47DFEED60C692F6B56264900318B","039ae271bec0b3d31f17e4aa24c82393c12c029799751fe5d3","9b37033a48af7fe1825c062625f8b57d4b3ac48c12bec69c","89091956eea5608f543c63701b0feb42084ec75a17c58972","e63d50ecd0119e2631900b9b1097dcf6f0576fdc00ecb13ba5dc1be579d672f3070bf79e8e6c8c582a753a0e01d70d42","02CFF8BF521A5DCAEB099EBE42F026790C347A7423945F5EE9","FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFFFFFFFFFFFFF","FFFFFFFFFFFFFFFFFFFFFFFE5FB1A724DC80418648D8DD31",1);
    HECDSA_LEGACY_CURVE_TEST(192,prime192v3,24,"3488375c822b1ed7fbf693a8ec52480ac173eac7fb892537","033afe2d2948d1e4f36e173ba32fd22ad07d2bf6cb3190cbe0","9E5B586EAB0554DDEBFBAA0A532C58D810C44F38D38071A2","03976938c12105faf3a05924089d5fe845baf0f2c5b375bc14","7133f1d99b0e03ed9c4d78d3be40598cf419cd588283ac29","6356016514e2515ac8c2449f3f8194cc1852cd1ef77bf33c","1daee7ff5a7a5c79de8aca58da4a539676015b630d130942fac3529a7b3d64011285dadefa1b38768e2148d1e48062b3","02CC487C093EAEFAD556B0A516CA2C1DEEB834A783859E14F8","FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFFFFFFFFFFFFF","FFFFFFFFFFFFFFFFFFFFFFFF7A62D031C83F4294F640EC13",1);
    HECDSA_LEGACY_CURVE_TEST(224,secp224k1,28,"857286245a8e2383f53cb151dcce8c91ea53ff60ed776ec8d40c33c7","02f54dff56fa5476eaed4ea959a3ab51ea89e6f4a058be3dbbfbae0f8f","3A3117628CFC61C5A89127F85398171DB8C37C82CF74F7A3944D13FC","0265c043e027b57ece9f870ac0ff9fe0acd919a259c2306ade30a3ca6b","80b65e65fe29c779213dd31189d371ff57b0b2bf08c6458ed142399a","d1360a6b4bf924e0cc66bf3f721244c2604841448943e762bfd5db84","60262c370f246375c1e61b3c34b16938158b41fde6f37ac5a616de7692948ef01d90f570e20580bc039a12c145a6a4ca4ee6fc2e857589e2","03EF5121EA1C13294AE6CA5D8F76463BF3B1B0C62A2121C6AA07878AD8","FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFE56D","",0);
    HECDSA_LEGACY_CURVE_TEST(239,prime239v1,30,"4668995daaabdeed7586218ad5c1fbe54feb29cd7ef1832ac5c5e1002464","027c82695608025d444e1e05f887987aebfd0f82bfda32d32a1311d03fbcf1","01B191468060A87554045A2DE66F58B66F1153E212900DF756042B1C633F","0375180fb0bfcc8b7b9c25c6226ef1494310c3c8baa0507de2324dbae91007","2ef92070f7a5fa14c8a67a8aa3080b4c4a597eafaa81d3f698599ac0be1e","37fe99b17a23dc91cfae4c28b46538b9d7b02221ce3beb8caf01632a3f87","49b175750eefb0814fe3a0022db1b0ad4705dc2203ab57005f5898cbb6cd3022765c136db00e0b688116308527d1f4fb094639d786ef6709f363e8bb","032EE914A1D090B26C3319547794B106290EAAB8677A9035CD0E38DC32B0DA","7FFFFFFFFFFFFFFFFFFFFFFF7FFFFFFFFFFF8000000000007FFFFFFFFFFF","7FFFFFFFFFFFFFFFFFFFFFFF7FFFFF9E5E9A9F5D9071FBD1522688909D0B",1);
    HECDSA_LEGACY_CURVE_TEST(239,prime239v2,30,"7a6aba4b9a6e1c5f78656fd6e813118a6f87145334cf1559429586f9b7f6","032ee914a1d090b26c3319547794b106290eaab8677a9035cd0e38dc32b0da","004682C3BBA517C1997266E368399CAF0F067B1FA15F4ACDBF0CE80BBFBA","022a1d049985298fa5dbb841b130168f984093f0bfbe8a15169ace316aed11","5bdab282dc371ee88ade318a6aad2b329ec3ea957e0df18b7a691c1bf703","143b841c43543179504dfbe9dfd59f5d8d13110a90f935548eddc5eb59b2","748efc70e440515a3820a149ae548be5bdc0c1d6be795e9d3d1387f959cd3eb8fb667dc80e9aa7c896e1d3b6544bd7670bf7591d939d5da61fa2064e","03165201E1897EE49DAEE092D8BFCCFE8ADC1FF979CE2FF043A8D2B7B91A18","7FFFFFFFFFFFFFFFFFFFFFFF7FFFFFFFFFFF8000000000007FFFFFFFFFFF","7FFFFFFFFFFFFFFFFFFFFFFF800000CFA7E8594377D414C03821BC582063",1);
    HECDSA_LEGACY_CURVE_TEST(239,prime239v3,30,"1a5c123c061f9a23fdaf69c0483e7656a2b266912753e266ca795fd8323b","03165201e1897ee49daee092d8bfccfe8adc1ff979ce2ff043a8d2b7b91a18","5352887C9046BC8B6BF3FFE0916D73A0F92F7A8F65BD70659D4579FF9AC3","027a9734dc010480e9c8fa2be98c6578ca9be7f2c45069501bdd001e204603","78e80ae760061178bd005e9e3634333971468bc6d3f82baee238c5ed32f9","2149d40fda7094788293b68d1e934d7471f317b145fd84fb8da7924c2a1a","4f42757d78200670f54e59e0013b5007a8f1fca5e28e0a9f9928ff67316e364572c4e5b9c7dbfafb306ee38ae17c780fd74374e20c49fc22afd9ba76","027C82695608025D444E1E05F887987AEBFD0F82BFDA32D32A1311D03FBCF1","7FFFFFFFFFFFFFFFFFFFFFFF7FFFFFFFFFFF8000000000007FFFFFFFFFFF","7FFFFFFFFFFFFFFFFFFFFFFF7FFFFF975DEB41B3A6057C3C432146526551",1);
    return ok;
}

int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    return hecdsa_legacy_test()?0:1;
}
