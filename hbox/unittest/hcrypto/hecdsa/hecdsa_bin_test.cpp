/*
 * hbox 单元测试
 * 测试二进制域曲线ECDSA/ECDH。
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <chrono>
#include "hbox.h"

typedef struct hecdsa_bin_vector
{
    const hecdsa_bin_curve_t *curve;
    const char *name;
    const char *alice_private;
    const char *alice_public;
    const char *bob_private;
    const char *bob_public;
    const char *shared_key;
    const char *ecdsa_public;
    const char *ecdsa_hash;
    const char *ecdsa_r;
    const char *ecdsa_s;
} hecdsa_bin_vector_t;

static bool hecdsa_bin_test_hex(const char *hex,uint8_t *value,size_t value_length)
{
    if(strlen(hex) != value_length * 2)
    {
        return false;
    }
    for(size_t i = 0; i < value_length; i++)
    {
        unsigned int byte = 0;
        if(sscanf(&hex[i * 2],"%02x",&byte) != 1)
        {
            return false;
        }
        value[i] = (uint8_t)byte;
    }
    return true;
}

static bool hecdsa_bin_test_hex_padded(const char *hex,uint8_t *value,size_t value_length)
{
    size_t hex_length = strlen(hex);
    if((hex_length > value_length * 2) || ((hex_length % 2) != 0))
    {
        return false;
    }
    memset(value,0,value_length);
    return hecdsa_bin_test_hex(hex,value + value_length - hex_length / 2,hex_length / 2);
}

static bool hecdsa_bin_test_uncompressed(const hecdsa_bin_curve_t *curve,const char *hex,uint8_t *uncompressed)
{
    if(!hecdsa_bin_test_hex(hex,uncompressed,curve->bytes * 2 + 1))
    {
        return false;
    }
    return uncompressed[0] == 0x04;
}

static bool hecdsa_bin_test_compress(const hecdsa_bin_curve_t *curve,const uint8_t *uncompressed,uint8_t *compressed)
{
    hgf2m_field_t field;
    hgf2m_t x;
    hgf2m_t y;
    hgf2m_t inverse;
    hgf2m_t z;

    if(!hgf2m_field_init(&field,curve->p,curve->bytes)
            || !hgf2m_from_bytes(&x,&field,uncompressed + 1)
            || !hgf2m_from_bytes(&y,&field,uncompressed + 1 + curve->bytes))
    {
        return false;
    }
    compressed[0] = 0x02;
    if(!hgf2m_is_zero(&x))
    {
        if(!hgf2m_inv(&inverse,&field,&x))
        {
            return false;
        }
        hgf2m_mul(&z,&field,&y,&inverse);
        if(hgf2m_is_odd(&z))
        {
            compressed[0] = 0x03;
        }
    }
    memcpy(compressed + 1,uncompressed + 1,curve->bytes);
    return true;
}

static bool hecdsa_bin_test_private_is_valid(const hecdsa_bin_curve_t *curve,const uint8_t *private_key)
{
    bool nonzero = false;
    for(size_t i = 0; i < curve->bytes; i++)
    {
        nonzero = nonzero || (private_key[i] != 0);
    }
    return nonzero && (memcmp(private_key,curve->n,curve->bytes) < 0);
}

static bool hecdsa_bin_test_invalid_points(const hecdsa_bin_curve_t *curve,const uint8_t *public_key)
{
    uint8_t bad[HECDSA_BIN_MAX_PUBLIC_KEY_SIZE];
    uint8_t decompressed[HECDSA_BIN_MAX_PUBLIC_DECOMPRESS_KEY_SIZE];
    uint8_t private_key[HECDSA_BIN_MAX_PRIVATE_KEY_SIZE];
    uint8_t shared_key[HECDSA_BIN_MAX_SHARED_KEY_SIZE];
    bool ok = true;

    memcpy(bad,public_key,curve->bytes + 1);
    bad[0] = 0x04;
    ok = ok && !hecdsa_bin_public_key_decompress(curve,decompressed,bad);
    memcpy(bad,public_key,curve->bytes + 1);
    bad[1] |= 0x80;
    ok = ok && !hecdsa_bin_public_key_decompress(curve,decompressed,bad);

    memset(private_key,0,sizeof(private_key));
    private_key[curve->bytes - 1] = 1;
    memset(bad,0,sizeof(bad));
    bad[0] = 0x02;
    bool found_invalid = false;
    for(uint32_t x = 1; (x <= 2048) && !found_invalid; x++)
    {
        memset(bad + 1,0,curve->bytes);
        bad[curve->bytes - 1] = (uint8_t)x;
        bad[curve->bytes - 2] = (uint8_t)(x >> 8);
        if(!hecdsa_bin_public_key_decompress(curve,decompressed,bad))
        {
            found_invalid = true;
            ok = ok && !hecdsa_bin_ecdh(curve,shared_key,bad,private_key);
        }
    }
    ok = ok && found_invalid;
    return ok;
}

static bool hecdsa_bin_test_vector(const hecdsa_bin_vector_t *vector)
{
    const hecdsa_bin_curve_t *curve = vector->curve;
    uint8_t alice_private[HECDSA_BIN_MAX_PRIVATE_KEY_SIZE];
    uint8_t alice_uncompressed[HECDSA_BIN_MAX_PUBLIC_DECOMPRESS_KEY_SIZE + 1];
    uint8_t alice_public[HECDSA_BIN_MAX_PUBLIC_KEY_SIZE];
    uint8_t alice_expected[HECDSA_BIN_MAX_PUBLIC_KEY_SIZE];
    uint8_t bob_private[HECDSA_BIN_MAX_PRIVATE_KEY_SIZE];
    uint8_t bob_uncompressed[HECDSA_BIN_MAX_PUBLIC_DECOMPRESS_KEY_SIZE + 1];
    uint8_t bob_public[HECDSA_BIN_MAX_PUBLIC_KEY_SIZE];
    uint8_t bob_expected[HECDSA_BIN_MAX_PUBLIC_KEY_SIZE];
    uint8_t shared_expected[HECDSA_BIN_MAX_SHARED_KEY_SIZE];
    uint8_t shared_left[HECDSA_BIN_MAX_SHARED_KEY_SIZE];
    uint8_t shared_right[HECDSA_BIN_MAX_SHARED_KEY_SIZE];
    uint8_t decompressed[HECDSA_BIN_MAX_PUBLIC_DECOMPRESS_KEY_SIZE];
    uint8_t ecdsa_uncompressed[HECDSA_BIN_MAX_PUBLIC_DECOMPRESS_KEY_SIZE + 1];
    uint8_t ecdsa_public[HECDSA_BIN_MAX_PUBLIC_KEY_SIZE];
    uint8_t ecdsa_hash[64];
    uint8_t signature[HECDSA_BIN_MAX_SIGNATURE_SIZE];
    uint8_t generated_public[HECDSA_BIN_MAX_PUBLIC_KEY_SIZE];
    uint8_t generated_private[HECDSA_BIN_MAX_PRIVATE_KEY_SIZE];
    uint8_t tampered[HECDSA_BIN_MAX_SIGNATURE_SIZE];
    size_t hash_length = strlen(vector->ecdsa_hash) / 2;
    bool data_ok = true;
    bool ok = true;

    data_ok = data_ok && hecdsa_bin_test_hex_padded(vector->alice_private,alice_private,curve->bytes);
    data_ok = data_ok && hecdsa_bin_test_uncompressed(curve,vector->alice_public,alice_uncompressed);
    data_ok = data_ok && hecdsa_bin_test_hex_padded(vector->bob_private,bob_private,curve->bytes);
    data_ok = data_ok && hecdsa_bin_test_uncompressed(curve,vector->bob_public,bob_uncompressed);
    data_ok = data_ok && hecdsa_bin_test_hex(vector->shared_key,shared_expected,curve->bytes);
    data_ok = data_ok && hecdsa_bin_test_uncompressed(curve,vector->ecdsa_public,ecdsa_uncompressed);
    data_ok = data_ok && (hash_length <= sizeof(ecdsa_hash)) && hecdsa_bin_test_hex(vector->ecdsa_hash,ecdsa_hash,hash_length);
    data_ok = data_ok && hecdsa_bin_test_compress(curve,alice_uncompressed,alice_expected);
    data_ok = data_ok && hecdsa_bin_test_compress(curve,bob_uncompressed,bob_expected);
    data_ok = data_ok && hecdsa_bin_test_compress(curve,ecdsa_uncompressed,ecdsa_public);
    printf("hcrypto hecdsa_bin %s: vector data %s\r\n",vector->name,data_ok ? "ok" : "failed");
    ok = ok && data_ok;
    if(!data_ok)
    {
        return false;
    }

    {
        bool derive_ok = hecdsa_bin_public_key_from_private(curve,alice_public,alice_private)
                         && (memcmp(alice_public,alice_expected,curve->bytes + 1) == 0);
        bool decompress_ok = hecdsa_bin_public_key_decompress(curve,decompressed,alice_public)
                             && (memcmp(decompressed,alice_uncompressed + 1,curve->bytes * 2) == 0);
        printf("hcrypto hecdsa_bin %s: key derivation/decompress %s\r\n",vector->name,(derive_ok && decompress_ok) ? "ok" : "failed");
        ok = ok && derive_ok && decompress_ok;
    }

    {
        bool bob_derive_ok = hecdsa_bin_public_key_from_private(curve,bob_public,bob_private)
                             && (memcmp(bob_public,bob_expected,curve->bytes + 1) == 0);
        bool ecdh_ok = bob_derive_ok
                       && hecdsa_bin_ecdh(curve,shared_left,bob_public,alice_private)
                       && hecdsa_bin_ecdh(curve,shared_right,alice_public,bob_private)
                       && (memcmp(shared_left,shared_expected,curve->bytes) == 0)
                       && (memcmp(shared_right,shared_expected,curve->bytes) == 0)
                       && (memcmp(shared_left,shared_right,curve->bytes) == 0);
        printf("hcrypto hecdsa_bin %s: ecdh %s\r\n",vector->name,ecdh_ok ? "ok" : "failed");
        ok = ok && ecdh_ok;
    }

    {
        size_t r_length = strlen(vector->ecdsa_r) / 2;
        size_t s_length = strlen(vector->ecdsa_s) / 2;
        bool sig_ok = (r_length <= curve->bytes) && (s_length <= curve->bytes);
        memset(signature,0,sizeof(signature));
        if(sig_ok)
        {
            sig_ok = hecdsa_bin_test_hex_padded(vector->ecdsa_r,signature,curve->bytes)
                     && hecdsa_bin_test_hex_padded(vector->ecdsa_s,signature + curve->bytes,curve->bytes);
        }
        bool verify_ok = sig_ok && hecdsa_bin_verify(curve,ecdsa_public,ecdsa_hash,hash_length,signature);
        memcpy(tampered,signature,sizeof(tampered));
        tampered[0] ^= 0x01;
        bool tamper_rejected = sig_ok && !hecdsa_bin_verify(curve,ecdsa_public,ecdsa_hash,hash_length,tampered);
        printf("hcrypto hecdsa_bin %s: ecdsa KAT %s,tamper %s\r\n",vector->name,verify_ok ? "ok" : "failed",tamper_rejected ? "ok" : "failed");
        ok = ok && verify_ok && tamper_rejected;
    }

    {
        bool keygen_ok = hecdsa_bin_keygen(curve,generated_public,generated_private)
                         && hecdsa_bin_test_private_is_valid(curve,generated_private)
                         && ((generated_public[0] == 0x02) || (generated_public[0] == 0x03))
                         && hecdsa_bin_public_key_decompress(curve,decompressed,generated_public);
        uint8_t rederived[HECDSA_BIN_MAX_PUBLIC_KEY_SIZE];
        keygen_ok = keygen_ok && hecdsa_bin_public_key_from_private(curve,rederived,generated_private)
                    && (memcmp(rederived,generated_public,curve->bytes + 1) == 0);
        bool sign_ok = hecdsa_bin_sign(curve,generated_private,ecdsa_hash,hash_length,signature)
                       && hecdsa_bin_verify(curve,generated_public,ecdsa_hash,hash_length,signature);
        ecdsa_hash[0] ^= 0x01;
        bool changed_rejected = sign_ok && !hecdsa_bin_verify(curve,generated_public,ecdsa_hash,hash_length,signature);
        ecdsa_hash[0] ^= 0x01;
        printf("hcrypto hecdsa_bin %s: keygen/sign %s\r\n",vector->name,(keygen_ok && sign_ok && changed_rejected) ? "ok" : "failed");
        ok = ok && keygen_ok && sign_ok && changed_rejected;
    }

    {
        uint8_t private_zero[HECDSA_BIN_MAX_PRIVATE_KEY_SIZE];
        memset(private_zero,0,sizeof(private_zero));
        bool zero_ok = !hecdsa_bin_public_key_from_private(curve,generated_public,private_zero)
                       && !hecdsa_bin_ecdh(curve,shared_left,bob_public,private_zero)
                       && !hecdsa_bin_sign(curve,private_zero,ecdsa_hash,hash_length,signature);
        bool order_ok = !hecdsa_bin_public_key_from_private(curve,generated_public,curve->n)
                        && !hecdsa_bin_ecdh(curve,shared_left,bob_public,curve->n)
                        && !hecdsa_bin_sign(curve,curve->n,ecdsa_hash,hash_length,signature);
        bool points_ok = hecdsa_bin_test_invalid_points(curve,alice_public);
        printf("hcrypto hecdsa_bin %s: invalid inputs %s\r\n",vector->name,(zero_ok && order_ok && points_ok) ? "ok" : "failed");
        ok = ok && zero_ok && order_ok && points_ok;
    }

    {
        memset(signature,0,sizeof(signature));
        bool zero_sig_ok = !hecdsa_bin_verify(curve,alice_public,ecdsa_hash,hash_length,signature);
        memset(signature,0,sizeof(signature));
        memcpy(signature,curve->n,curve->bytes);
        memcpy(signature + curve->bytes,curve->n,curve->bytes);
        bool order_sig_ok = !hecdsa_bin_verify(curve,alice_public,ecdsa_hash,hash_length,signature);
        printf("hcrypto hecdsa_bin %s: invalid signature %s\r\n",vector->name,(zero_sig_ok && order_sig_ok) ? "ok" : "failed");
        ok = ok && zero_sig_ok && order_sig_ok;
    }

    if(curve->cofactor > 1)
    {
        uint8_t private_one[HECDSA_BIN_MAX_PRIVATE_KEY_SIZE];
        uint8_t small_subgroup[HECDSA_BIN_MAX_PUBLIC_KEY_SIZE];
        memset(private_one,0,sizeof(private_one));
        private_one[curve->bytes - 1] = 1;
        memset(small_subgroup,0,sizeof(small_subgroup));
        small_subgroup[0] = 0x02;
        /* x=0对应y^2=b，是余因子为2的曲线上的2阶点，不在n阶子群中 */
        bool rejected = !hecdsa_bin_ecdh(curve,shared_left,small_subgroup,private_one)
                        && hecdsa_bin_test_private_is_valid(curve,private_one);
        printf("hcrypto hecdsa_bin %s: small subgroup %s\r\n",vector->name,rejected ? "ok" : "failed");
        ok = ok && rejected;
    }

    return ok;
}

static bool hecdsa_bin_test_sizes(void)
{
    bool ok = true;
    ok = ok && (hecdsa_bin_private_key_size(&hecdsa_bin_curve_sect163k1) == 21);
    ok = ok && (hecdsa_bin_public_key_size(&hecdsa_bin_curve_sect163k1) == 22);
    ok = ok && (hecdsa_bin_public_decompress_key_size(&hecdsa_bin_curve_sect163k1) == 42);
    ok = ok && (hecdsa_bin_shared_key_size(&hecdsa_bin_curve_sect163k1) == 21);
    ok = ok && (hecdsa_bin_signature_size(&hecdsa_bin_curve_sect163k1) == 42);
    ok = ok && (hecdsa_bin_private_key_size(NULL) == 0);
    printf("hcrypto hecdsa_bin: sizes %s\r\n",ok ? "ok" : "failed");
    return ok;
}

static bool hecdsa_bin_test_curve_check(const hecdsa_bin_vector_t *vector)
{
    bool ok = hecdsa_bin_curve_check(vector->curve);
    printf("hcrypto hecdsa_bin %s: curve check %s\r\n",vector->name,ok ? "ok" : "failed");
    return ok;
}

static bool hecdsa_bin_test_performance(void)
{
    uint8_t private_key[HECDSA_BIN_MAX_PRIVATE_KEY_SIZE];
    uint8_t public_key[HECDSA_BIN_MAX_PUBLIC_KEY_SIZE];
    bool data_ok = hecdsa_bin_test_hex("02bb22fff669f6f79e511615cc66079f8325348c4db7a53abed9933d2fcd6a889a6afc5b3a29a91e0c583c28e9a0f621337dd9d95061ee99766a8456dc605ea4b14ba05f2889068b",private_key,72);
    auto start = std::chrono::steady_clock::now();
    bool derive_ok = data_ok && hecdsa_bin_public_key_from_private(&hecdsa_bin_curve_sect571r1,public_key,private_key);
    auto end = std::chrono::steady_clock::now();
    long long microseconds = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    printf("hcrypto hecdsa_bin sect571r1: scalar multiplication %s,%lld us\r\n",derive_ok ? "ok" : "failed",microseconds);
    return derive_ok && (microseconds < 5000000);
}

static const hecdsa_bin_vector_t hecdsa_bin_vectors[]=
{
    {
        &hecdsa_bin_curve_sect113r1, "sect113r1",
        "0072b3fdbbc06559be249e41956664",
        "0401be24dfeb6fb55787ad25bd83f4b90169d00599d9914bead5237b294d8b",
        "009a112adc0f4a75b290533d45fccc",
        "0400b924413715e32237b3c2b185f15901c5647af60d1425a048200ae974da",
        "015405437add26b8841c62a9016c85",
        "040064795212b1f5042aa364bf6f8777013c121bc1383a16be5dec226396dd",
        "0726db1d7519e9959b24cc3a7c6b1094c6b117d42253835e7a258d4b0210f5df",
        "867d2a9a37347dac41e52b003a2f",
        "e0a5b661e69d30df380bb67b7224",
    },
    {
        &hecdsa_bin_curve_sect113r2, "sect113r2",
        "0006a159e99ec128a8efaf35e1f7d5",
        "04014d04c703db92c5c67c92fb1255450170b4389b8e54d7457054243ea064",
        "0004f1e1674902a744e8710248ba2b",
        "04014a2eeef94afbefa886ca0d088fa50037bd08ccf559c462b9ccfc69eb0a",
        "014231c5e9e28d451aa44a755407e1",
        "0400aeb6e6209b37917b1ec02ac057030058cffcd526488e4823794e4a096c",
        "ff1790cc37f52f2191e887a739cc36fea95cca93eb4e573cffd1dbf92b19cdba",
        "5e5bf3253c727c98d518c9d4d753",
        "4187e11773abd68ffcdcc47db849",
    },
    {
        &hecdsa_bin_curve_sect131r1, "sect131r1",
        "00502143c092cb4e12c7883970fd0727f1",
        "040014fb2c05f623efe8b0e574a38b84b81705123b1296676d73d78549a44163e11c04",
        "03c71333c63c499987d266f5892aaf95bc",
        "0401474366be87e627e4de0bb7422825c55506b7fdc6464d4b4c716e587ed309ddabdb",
        "009e4acc8c1ba3a129a9ad83a733d7d702",
        "04040fccae33081aa3e0b62a02f50d643792032436cd0b771e171886a5a642d184543f",
        "ba1b362450078d891d57ee47464715cc0bb9ec6e3ae5f2a23df483f604228efa",
        "012fd0bff61e85f439e0f228dbdd88b651",
        "0222e44cd1dd18c57cfdd941dab66c4f7e",
    },
    {
        &hecdsa_bin_curve_sect131r2, "sect131r2",
        "031cf3ed40228907c834d6b3244fc4a4f5",
        "04071697667fd6421ce265826d11f8f9cff6078ed10b7d49ca27cabe4c641edd39c778",
        "0347d7b3fd8b52dbd4bbfd1e7ead489754",
        "0402d91cd0484c3a228293b04f373395a37d02c464e49ccc5095d892f044aa3f9820b4",
        "03cbec3a3050c7f13d4801ad692d61c417",
        "040085cbf3c8af3ef242eead645b2ad3194505d6f5c4a4c159fb4a16e6c28c212e2c4b",
        "2f7a5d5cabe70e090ee8959bd1cc13db96b3ba2ab88472c6839be58630c3f79c",
        "035c983a96bb56fb0450c0db34fbda5424",
        "033c14b195f2f4c314948699a0f5304f80",
    },
    {
        &hecdsa_bin_curve_sect163k1, "sect163k1",
        "01c6478639713ce8f0228e993cb6b37f7f7925e149",
        "0403d61ac3089d8c485299e90d757139655ff9791d8d078395d90b13050bce0069ccf03ed34960d0b17c29",
        "02509e6422d49f5e27475ec82891c4bb9f33c56ce4",
        "0406ad8349d6a81d6f703d2123a64ee8df4be59814ac015d7ac9125b8091e361de35e70eaf17f97041d24f",
        "07bfdf00759b383aa7741ae4634400f8ddf2047092",
        "0406279053fd0708de686cf471268a3b048d4ab789b0002d1172d553ff5db6e01893750fe69ef1cb81ad48",
        "8c32b8811d4b0416f22462eee3899ae69514cfda8e53d870ceeb200fd308dffe",
        "020ad05bdaafb1f5dda317f43693f12e337854da27",
        "02435d087129879561abacb34ba4d91b0d3a4548ce",
    },
    {
        &hecdsa_bin_curve_sect163r1, "sect163r1",
        "0197dce694f985179bfd87520810d031d5bf2d8f4f",
        "0404de3f099f9f020ad103c2f399e43c20606058bc8102cf5ccdf14c0f7d31527578d359072bf605b134c0",
        "00fe7ccde7209abef6655f20c6122856af01b7eb4f",
        "0403b7a5d91dfcd70014939c68737e83ed7dd2d981aa0684175e5b3fb7d7cbcd982e803093fe3e7b47cec0",
        "02355c765bbc07fcc44bb1496e490912f6df56e6d4",
        "04001eb3d56bc6305768dd23fbc8dd32b16b1e58e3cf03a8e5de8a82f9cf0ced2fcb42df4640e047dd411a",
        "cba5b9fcc4a14f3dba746ceadf7d0de98c98e6546cc9126878bae6e553590c71",
        "0176a17250a9d8d3136f20083fe21a7fba09fc8717",
        "01b920a12518e203eaf4eb39c7f3c7dee24042d0f8",
    },
    {
        &hecdsa_bin_curve_sect233k1, "sect233k1",
        "5a47ba9a2a6d6f99958ad9b1ac275ad7987e81a53916e2dd4be3349ffc",
        "0400dc0e2bfe6d3bcf5558aa60b373d3a54ee70a1daf2fac1a2e9f9c922b4100937d9f5de7086222c6d8e53865726ec8d00fdc206a12840ffa2ee98e54",
        "286b906bcd8c66ea69f9d57ca9867e973948ca73da0c0c70a8c00c874d",
        "04018a885b8525541eca61d84559edd8b345d8c49a4cc70bf491923e7db33b0062b39312e2480415a916425ecaa468b2def4bcf709a96e5bc72c9ffe21",
        "00a5e5f2e992f4360d530dd365d14f5c6013212e14f4ea258c91c71f1512",
        "0400ca0bbc3f67ec92e76f6012c6dcf98bcb7d0e0c60c5bd16288f907af84e00aa18cefc2eea0be31a85c76703ad0ebbe1ce169d167d427f521300d4f3",
        "8995f24341ad6c3bf291abf5735b21d7aa71a1949c24fb1a66d7379536a2d3c1",
        "1c00c5943f5fe430398a68c8221e7b998aadd649fd265bee6c91da90d8",
        "603d20401041608e299d9cca947fcd608ae515308a871b4ed6773498c3",
    },
    {
        &hecdsa_bin_curve_sect233r1, "sect233r1",
        "0010de9f78f476822cf25f353a9088141a28e9e7e210017a0d05f2a755e0",
        "0401d24130bb67f0416a35bf58fb5d0f2e253de2330442f30f9cc60c71190e01fc5ca3ae1214a440d668ca9f576dcc719e9675b2147b7319ecae691b7f",
        "005c758e792e9f1b45c21f71671c3b9221c10b51e0c6f8060d35e2d565de",
        "04006114581f4d7bbb171a30f17718eb0be1bbe8756d7264b12d2f7a660a47007ea248ff89e20abf2e1ca8748016b62418c158c575bbc3297fad2ebe89",
        "01625f3fcd367ee7cd74c67cca02dccfce6c3b19ef07e358ed943d17a8e2",
        "0400233cb020ba6b4cb980ae4c4449cc3d8493efbd04fd934ddfc990ddf994002f0bf650c86eb802399d7ea263d987c4a3fab5b49b1e2f22c13647e30e",
        "7c3f679ae28809f3f525faf4b8524169a879fc674ce0b44750ddcc9e888ce7df",
        "65ff4598c7df4cb4b77fa95653e8382fd4e0f5ea0284a31e2b185e139f",
        "c5619cf8f6990f78af398ff0bb368709e747224513817536e4638e50fc",
    },
    {
        &hecdsa_bin_curve_sect283k1, "sect283k1",
        "006867b26676503295dd02a6ab793edf72d0ea7e5a098bca5dc3208999414bf46b560211",
        "040528293b0e533137383bc1c7870e5ab499799ab9d6b82ea85956116290f520cbcf35346c018a384984663c87e0cd5bff11255c1d5683d653cda3e7aad07375aa1bd15fee2b9863bb",
        "0002572307d68d86e23398c470dc3cf3fd646c49e15635868af3bbcc33edb3b02e292324",
        "0403902eb1ee69747ea4b3b3ddc8f7a83db600933e950f9bfc2935756fdecf8989993437a8058efc150c87452bdd4a8fa845ec3645a729682027b51a22587c8dd6701d0d2ce308dfe6",
        "02f2e682c2f60d7261624f3661a5e85fca920443b72aa4dd5a540082e65e552302d8f825",
        "04075920da90db1f41032cd65f709f9dcdef2ce37e22fca066948b839b2a507ebb3c36ae42046e92b54c64020247cb5f1c0cd25d62742456dfa4a3bf8b0a6613ebe4f4b00c158591bc",
        "cc525c2f49edc13d80b3794133f50477267dccf100ba97b6b9f5a59836f458d4",
        "333642d70742bcecab0503eb796d0eb93e771f437d52dde73623c8d2deddce634f7f79",
        "9025a82941c36369fcc6e6fb011a683b1a04b04f19ccb3305bc6046c574c0faab68bfb",
    },
    {
        &hecdsa_bin_curve_sect283r1, "sect283r1",
        "022e09ae1bb5f64b7b1fc8f0d453bb5730b187aa74a48d28825deaf5ebf934592e7d9919",
        "04007c7a7309d6c3ef65de8647a71f91f27bbb48ba944b8d13536b8bd16e954cd00d22f7090756fefb7a241f414980501a85b6a8b5a7d84f27ea0a8635d556b19d5a94e7f684ee3b03",
        "0020f4e2025a55f5712bf0e96f18eaaf365673a07be9adb730afc8403d6332518f433cf1",
        "04035de621832f8a4d760c1a7c2647444cc0757b03b0db60bfc619f32c41e682b1b47b0c5e00d540a08672daebf9b74554248a783d874b35aa8882e37ef6fe94efc3b895ab2c22ae48",
        "05778bc1afcf38d7dddb2150cacbfe4d38dc588968fd8b2e859c28ae2629d3435f89f6cc",
        "040224ff213576c0de4e3195fc1ad6194a72b7b96b20531dafdfbe7deecf47e35b395da0c205f63701698cedb9b216abd3d6d5cb185274e8184577ff3c3f6f60d96a6a558a427b8a32",
        "a5fcb7f248fd2a45961e91345fcbf421ccd3272e8df4bcf3bc7adb2db1f7625a",
        "03dd02368371904830e63691dd55442c6e6a8a4a90e2f3d403b7c3452626afa7e608dad7",
        "64288f2e7121acf473765f67800d38f94470b16f505c7afe6b46e213e453aea77c4531",
    },
    {
        &hecdsa_bin_curve_sect409k1, "sect409k1",
        "20d6f57bc223ded68bd7fae93355fc0f668aafca3fef7627f4e0ea62f4f72357998f044660485060f216eeb4dc5925d54baf14",
        "040009ed482798a54a4d693cbbdb723119204e9a6c2f4b67d5a61ee349c4cf4b016d4eb8bbc91a2ef602c19850e1a95f458698ae820186aa65bd9079e76aff25089630c7622eba27edbaa30625ee538ca51cd9f54d900c9ad9ed362ec5e314ba2eab7b407e26e65d63",
        "0860119965c673e2a09d84057dbeaa5f7bcbd5faf2448636b0479d89515d6bba658404f031d28e84fa06b11c1af98735469082",
        "040001028ab3ad024d452496db13fa5201ba48f3f39d2990618b96d27879a667e24f40b4dfe51530aae9582a7b6b03ae30376f8e6a01d5a37f5bd168fd306b0275dd28c0a499b25e0e61424b3a77466acf63876211841a2335e7d56d4e54ad2b4ebb7557b57c65437a",
        "01523ec40ad40226a57281a4c423801ae9495dcf736eddd667023b1390977d018ce79313fb99c503f39cbee80f5c1968f3bd02e0",
        "0400a7f2811307eb1dcc4a9a5f82052c3163f863467c4a31b156f25331af95f261e5ce427f2b3204499110a7e0d7659f072640a8fc019075137cba5668f1761f1b113393ee24eb1c4eb02f91fe4ec8c5c856d32f904944f50811363ff7cac403c4d18ec6aff83cd75e",
        "e14a1364accb12f55496728057ae435a650cc0468d69c7dd9030e62d27e15436",
        "2014c70c2a2b11fb0143340139f316597e167c67bd6b05fe4c742db5988729558a1e41a623df166987e501f7f548539b17b21f",
        "05d4adfe70fb70bbc9a012993b828fc381946ef33f8ca6392dd118fea8cabb31e7b8c4952405940734966d9f316e5d9ee08def",
    },
    {
        &hecdsa_bin_curve_sect409r1, "sect409r1",
        "0061332c4e97b2e750f650b9dda4df800169c92f2f694deaf389a9218e28bc3b258aa5455fa4314d9de082776a104c370f5f9bdd",
        "040187e4dd97a3c69558086edd6074d586172a20b1324d8a106b861e8463f129c6e6829a96e167afd6d103548dc9228c08098194a301d75f38035e825e47bf7081bef2480957257810f0589cafb8b409aab202e229170f455894f78e1785c276e90d3bc8788a3395fe",
        "00b02b359d18305bded374a2073d172caa62b57bc4c8674d1eeaba8b6f79c3e2c21ef86c3f7c685250447d6a443b94096e1149df",
        "0401f3367ef04489cfbb8d5e280bebfc19fb2e9c3f59a7daf3360329ddd27e654eebe81a7e647ddd2fd52fbfc914881f3d5250e52f0066fd6e939731ae875167cd760a5678675e9cd2951650b0f09c78aba46d5e3a02c97c3b6ddbdbe0cf26040119b31f5ac80af8a0",
        "019dc849870dc6f79978aca8e1fc6aa6836c8fcb25bbfe3d5ab41ea53eae2c7329952280efb30f9097a31a774191e476dbd842d5",
        "04003ec3241e1267c21fb364763a70cc46a90a2082705ba5de9dc8f43a599b8079581fa057e328a64946e14264dcc5bcca558ca13f0164c265abcebaa53ff406c859da4b759e210be6279ee25b6fd3c8f2ff926cc4f976c7aee6d4874936aa127f0996e52974541d33",
        "2bea692d3929c4ee9e1212e0a46fa2effec89c64f27544d260174d43b39bacd5",
        "a73f8e4a0adda5cd774b36fabc04a9c86b4844e4b1d24591afba60a14439efe20e2cfc2cc67de11bb21e1a5cd23f0553046f2b",
        "beb92b98e19580051fa32c4c0e8fda6489e6bb00f3b45aa95b4e757b93d19fa4d48c85376c771bff0d9585c52cf53996ca2ccc",
    },
    {
        &hecdsa_bin_curve_sect571k1, "sect571k1",
        "0113bc848f23e93679e7afdd45c74662f75b96700b0f65d908abb67370b9c9021e03c4e2762f9ff27e9c0a76f916d24d4d82aa3fcb517c7970019b56fe08978bfe321792b6b704b7",
        "0400b62b946f3eefea78e1ba39c385a9c3e2257ce0ad0b41df703f5fa4bf4067f37de72ad16b642a2682b8a9d92c1468460e13a21c3f2089e3cbd638abc847a7d4d75b56c2c1513d4d0272dd12a956c0340273c0bd6e9b0b8a34f6e527a644c1c05d830ee15852fab21fb46b2010ddaf333a2ce156224f0a768a47f3a802d694a4258b4931c317580ae3f926970131fbca",
        "015653e2d9d7f5d3164ba55d602a18465f68fe3fc7cfb286a85e148e4f67f5be3e9976c9dfbb686e98e7a4da8a9497c8d38c3cd093e9f8dc69a01477f29d5b71cf622f84a6878f18",
        "0400473031f725641cbf296ded66ca8b082c88612cb5116110c79a8a4e2228cb4264c04d5f6960eec2ac504f06368a3518cfa70fdc54eb3cf57f49773c7f6e89641aa540b232cdd6db02aea113df51789a99dfb0fc1c33acdba7a944e0dda02f971a90a326c8f34ce1dde6f319757fa7b9e8b0587dac4e6aa718cdb5c243f0228a3d771f4eaa2a1b853388a207fd03d7ae",
        "05a423515fcc91b3171c83edd5c4085ff729a8ff0a3fa1578ebf769523ded0f5c1e387cf63109f2fbd95e117345b788b4577fdc6b6e727230bfc73eae0d4e851cb6f6e616eddb13e",
        "04040b43dc15ccb51aec33b8df8dd79c9f296d160a71f443be8493ee02f01c882501117d360b1de9160f32b3b63eaa98ae24db57eef9e5e56315c844e08adc50c659d3bb0bed5365e50655e830933f8cf5d7a5d57694e267a980e0cd10443feac4bac42b70a52c6a494eb320eb58631bbe246518c32fccd4fd0b539224b4f959f99bb65eaab4abb14b132ad06476e8949e",
        "d54a9518cc462c0e5dfa667691f02347c701808571ed5f544ac761ca41661907",
        "3f671ced45cf9017598aa756ecbe581c2e03334b8d2b38110d0ca9bc82659c2d2a814baea339221caddc4782a70a9b08091e3b7828582184f6212535aaf4dff3096a8cee466c0d",
        "650e6caa72eae42b93eed691aac3e5a3f2e2b652d672d888737b0bcad981ef866d345e74cbc49167c7c789d8a5aa8cd1178d79bc002b0e5dab31f5807d43e4ec091fd0a542c3b4",
    },
    {
        &hecdsa_bin_curve_sect571r1, "sect571r1",
        "02bb22fff669f6f79e511615cc66079f8325348c4db7a53abed9933d2fcd6a889a6afc5b3a29a91e0c583c28e9a0f621337dd9d95061ee99766a8456dc605ea4b14ba05f2889068b",
        "0403446d9beca09429b1834d65605b4aaa342de861ccf87ff0304c79a8512d66cdd4598ff49fe8853eee62131a743a960d449136acfd7e932b584d315eed02349ea3074def9c3377c605df64851cc21c59ec39839ea817deb5aafdc8bc80999d100e996c861de1dd6301f13014813cd82e6b8d901a8273e89e9d60051ebc4f85dcddbda7fb5104637330522aa03756f8d0",
        "0188fae4de5725342eb27fa167dc63fdd819e2a4751830b5223ee362ea30f93bc6ac6db0cff593efafe52cdb6508b7c35b690e0c35260c025e2bf7be54c3bbb2e2535c69eb1851e2",
        "0406c72918171ab3ee36717016e23cb61f24485795fd9262630abdeef8b6b393faa8c89b7e7eb9401c83692b3b31fb5fff301fa6d54a7fd4286fe4dbbc19ac09d6cd9e5729df1023bd07f1a1ef2e0ac2a0ca2a3a7a3e87a2784e0be50eaec520667c7ef0da33b609f1d1cf5f9142f15ca986ef364dc35d9cd01306aa26e960d673b453159e2c8a32f9cb0561a2fc09d600",
        "004b397e564055e2c7d87648183c948655ccb0ebb20bd441f9b11635cf461cb5815ff060eab33091b9f7aed67bec8ba1bb7b22437ece3c92c7cf76124408fb951595dfb4a512b2ae",
        "04053a19554249018e3050371c2eb1945c566ac1742f1423395e23a19b7b668879876d8f486906a660ddc3930f4687776ef25890258128e75d83801eca0e2a57d016c55768e7fa82c605a3a7ede54cc255a776f3a33de2b104fa3ce39f294b1a26f19c7696d691bb17939569145a390f218c5299efd2a8a4aff7957e3ec4151ff2a046d90ad4eeb6e721fa2fed60a26bf7",
        "910a9fb4944ee73066e05050fcb20d69abc237d2f3b733b26eb00b0fc4a38222",
        "c2270f08a431b527b7dbcc49e667e0484ec7c130c288980577749d50df77c7d1e9ee7cb0b86d7fb513338778bddeeaa2c24ebba183e75aa71f85ffb88dc70efd6b0e34ce546342",
        "0326270e2922a942d84f20c2a026ed7ce8475c1c52569ab01466fb32ea9d4770c722378945b209742270ab211240a82aa2442feb90ad498b2321365b2dc22a47f68d27ef0c7ae2ee",
    },
};


int main(int argc,const char *argv[])
{
    (void)argc;
    (void)argv;
    bool ok = hecdsa_bin_test_sizes();
    for(size_t i = 0; i < sizeof(hecdsa_bin_vectors) / sizeof(hecdsa_bin_vectors[0]); i++)
    {
        ok = hecdsa_bin_test_curve_check(&hecdsa_bin_vectors[i]) && ok;
    }
    for(size_t i = 0; i < sizeof(hecdsa_bin_vectors) / sizeof(hecdsa_bin_vectors[0]); i++)
    {
        ok = hecdsa_bin_test_vector(&hecdsa_bin_vectors[i]) && ok;
    }
    ok = hecdsa_bin_test_performance() && ok;
    return ok ? 0 : 1;
}
