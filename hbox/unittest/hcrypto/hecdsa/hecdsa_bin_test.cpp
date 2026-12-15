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

    size_t p_length = curve->bytes + (((curve->m & 7u) == 0) ? 1 : 0);
    if(!hgf2m_field_init(&field,curve->p,p_length)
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
    if(curve->bytes * 8 > curve->m)
    {
        memcpy(bad,public_key,curve->bytes + 1);
        bad[1] |= 0x80;
        ok = ok && !hecdsa_bin_public_key_decompress(curve,decompressed,bad);
    }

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
    {
        &hecdsa_bin_curve_c2pnb163v1, "c2pnb163v1",
        "0314212e3b4855626f7c87b093e83bae1097434e4a",
        "04026086573415230f1899e5d51a6931c32bc368074402409033eed6d819430b01085cd142700f236417e6",
        "021b2835424f5c6976838aeb7b5e3e7b8902ebf5cf",
        "0404ab228d5b3397c65c8097cd3f9d49b89b6a89a55c037818dcb86822cc77452b9c19826dabbac9850308",
        "06bc43d47bfcd6dfd2824578c35fe4f87a579477d3",
        "04068d2d45c29c08550483d823843e1f625695b6b18706648d0734fefa9afae4a74ffc8559790ed749e02e",
        "5972ea585522717e76fefb47281a95b583ff9d29928f9871240577aa6b22147f",
        "03587af8fa5443f418e40d7272cac4e36f2c2f049f",
        "03cb2eda4039ba9509801faca0cc777f88732564fd",
    },
    {
        &hecdsa_bin_curve_c2pnb163v2, "c2pnb163v2",
        "0314212e3b4855626f7c8ba055cfa8affc2d62ed64",
        "0404748e03bf1b77f647824ee56e046e09d7585dbc5304fbd8ee2b936d5f73ac56c237c0fb0ef238b5b64d",
        "021b2835424f5c69768396bac11485814bc54ad31d",
        "04011e3361b8632972eb80d61718918cfaf4a378f9aa02b1c0078ee985783c8690c5945b3ab17d8742d72a",
        "03ee24ef16539209c61adbd7207e366aa0a7d15873",
        "04033c1d57d06fd909659c4371d11eddb90762f6a54101222d5b2d02a2bb4abab6b4e804301152ae3a1c23",
        "5972ea585522717e76fefb47281a95b583ff9d29928f9871240577aa6b22147f",
        "02215c2e97990156ba7406f501cd73031aad054a46",
        "012f4534bb43b8f9a5cb60b68f4a23bc01f187725b",
    },
    {
        &hecdsa_bin_curve_c2pnb163v3, "c2pnb163v3",
        "0314212e3b4855626f7c8b7bb59caeb9cce55beb02",
        "04058b2a45576ae29fb8ef0c76161267504b41ca509601b5b0ddeb8ece724ff6761f546cd73240e06c2aea",
        "021b2835424f5c697683964ce07b979ebded35cbf7",
        "04011cda7fcdb6d4e7065835a9a5a9baaa9ca65ed10000f8eae9cdbc611798854ded7503dcaf9ee741756f",
        "073a3b758028ad7d677ba5a8079eaa5196c6331997",
        "0401b36255d3ebe9ee40b13b6410c2d5c89368a42367079e36c657283448d4d452a574d016e00b12554c34",
        "5972ea585522717e76fefb47281a95b583ff9d29928f9871240577aa6b22147f",
        "02ce814a09f75e3aa1b691c9878c6ed27a582479cc",
        "03f84df4471df28f6fa377dd892a82ab35a542b7bb",
    },
    {
        &hecdsa_bin_curve_c2pnb176v1, "c2pnb176v1",
        "000017c0dae75e15658cdee82b20c67498d38f0ce548",
        "04aca88561de45ca1a7efb7bb53b7ae2aa0563375b5b2a49f5c86c117227afbfc7a3ea0586dec14b6b1b69ebef",
        "00001cc8be6c24d3c32343b3897805a8b03f8d0abd48",
        "04c0f6cf75830051009b422b8e45850db437e4fb8ebdf723c01203cd6933a4a01a192703ed83c258c2ebf81cf6",
        "ad7e0f0c33435a3518dd9f4e74434b905d4cf3a2fe21",
        "041c816832456b191e1ec09221d8a9246a570cbb4363098d6821cfda094afffc4bbee660e3faf16fa664ad31f2",
        "5972ea585522717e76fefb47281a95b583ff9d29928f9871240577aa6b22147f",
        "000092a1c41c44da88025f921ca5d420dc127ae3a9f5",
        "0000edcd2e9f8f9a7755b4325444ed57b682d7c92e1a",
    },
    {
        &hecdsa_bin_curve_c2tnb191v1, "c2tnb191v1",
        "0714212e3b4855626f7c8996a3b0bdcad7e4f1fe0b182532",
        "04510690c5e8c3efc296de33c010b44dece5323c09215f799775f04f58a864f63844ce76105bdce90aef78989a066e4700",
        "0e1b2835424f5c697683909daab7c4d1deebf805121f2c39",
        "043d82b1fad5ecd9de2aceb06c29eab8fa6690c4f4676f3a0b295e8428ca13ec5ce940b98bea23c6ab314839b7249e42d7",
        "0d91209ceb4389b8d366fbc44017bd722ebe489d1d7a9dcd",
        "046aec142a96e9fe28ea4205e928bcb02c5ba1496f0b588c7716b4a33168b98334e6458aba5d984924b1c8d7180feccce4",
        "5972ea585522717e76fefb47281a95b583ff9d29928f9871240577aa6b22147f",
        "0181aebb6ee065a94a432cbcd563f6f7994efc0b0a9eef69",
        "1d540ca00e25a642123b5ce071ad1284823428dbee2f93f1",
    },
    {
        &hecdsa_bin_curve_c2tnb191v2, "c2tnb191v2",
        "0714212e3b4855626f7c8996a3b0bdcad7e4f1fe0b182532",
        "0432e5231c48bd3b22d6cdec46d3c12bb109804f4c79a36eec138b186210b6df1b047f02090444a4e1c15d31435c41ea11",
        "0e1b2835424f5c697683909daab7c4d1deebf805121f2c39",
        "040e17af5c3541127eac7373df4e62cc8a6a6805b185ed31f606c9a46d11511880bd5aebaf9bd444d16c5e1b44f6edac74",
        "1064ef1847e89ebf43a4ed06cedff2611b42e7fd965388f0",
        "04241e87c15b15d1f490724bb31de231f3359b1c3143bfbb043735849725cefd99cb83607e391ec4e762ebca62da1dd32c",
        "5972ea585522717e76fefb47281a95b583ff9d29928f9871240577aa6b22147f",
        "1d077280a33c39524f986d3e6c932d9ec0914464625faae0",
        "0c1240d5389f7424bf5886aad6ccd1d9365a43c74ab44fd8",
    },
    {
        &hecdsa_bin_curve_c2tnb191v3, "c2tnb191v3",
        "0714212e3b4855626f7c8996a3b0bdcad7e4f1fe0b182532",
        "0465111baeaeaca23705f97d57e7bf085ac77f79ed2550c69b56fbb1e26bf70996d937701c78cb0feeb26aec71f553ccfd",
        "0e1b2835424f5c697683909daab7c4d1deebf805121f2c39",
        "0464570eb1145cbd4351e02eb325fe074d6f68a5621403956d6b6cdc4748d092cedae5a784685fd782917481e799e766ae",
        "2b519fd673ea3054223512dcb8eb9d90402f9c00a84c5931",
        "0427cbe178aba481f6bce778be0ea497a81516d8eb0c648293789569eccb14b84b50d772d03d80ad69f542138f1a2deebd",
        "5972ea585522717e76fefb47281a95b583ff9d29928f9871240577aa6b22147f",
        "0d54443a439cb26abcb05abba9586b6e08fb90573348f672",
        "0ae0f0059f83d1c084c2ce0e7cfb71afbf5a20bd47d20e08",
    },
    {
        &hecdsa_bin_curve_c2pnb208w1, "c2pnb208w1",
        "0000f83fe19e3901a927a7b2636d85f5695103f71a8ac9fca701",
        "04a4e6ea51a3d45a6bc054a118ac13679d4cc26a79a042864a9bc5d2da4de671ed9eb63b17c151c842f0f3f7bd57415ae41c5686b4",
        "0000eb1c3f5239552ba2de6b64654b4773c684dd32565f5c5119",
        "041754d7c313bdef68f8bc08b174fc81b8b8fd200ba20947c7d871d956fe10c60aa9db943cb074ae1eae4e269e5722c546f9188a39",
        "0d00870620a32cf079375842526091131741a45bf3e513f94aba",
        "0437e6c9cb8f15e9c64d80dc6a87145beafd38e81525b5110d88cf51e42b3c5d5bbcabfd6bbeed2a56c704e2a7f972cba692b2aca4",
        "5972ea585522717e76fefb47281a95b583ff9d29928f9871240577aa6b22147f",
        "0000be765118ada89383c9c506ac0a69d8907aed1b0828f34c3d",
        "0000fc3025fc493806b08e86be9d5224d931926d760ad597e63b",
    },
    {
        &hecdsa_bin_curve_c2tnb239v1, "c2tnb239v1",
        "0714212e3b4855626f7c8996a3b0bdcad7e4f1fe0b1825323f4c59667380",
        "04664439e258b5db900546b07b15fc29e92318498bbf20738e363f639b689937c2cccd5f810ab06254793da8992b3b16fef958cd1e40c54ccfcd5527b9",
        "0e1b2835424f5c697683909daab7c4d1deebf805121f2c394653606d7a87",
        "0414f4298472f42750c983365072375a666f0af95cbcbb0026c83b10b00b9a3599c182ac2b0a743b11baf3bfbce19ceee3c7b170336cddef729de53422",
        "61cfe22a185cc51a69cdf9b1f52596162f231115017f90b497294ce03495",
        "042777b0e0801d78f09f4db9a73365d7e664ae2cb43f5dba7056449668d6a66c8a0d1b7724598ea8a1303dbedc0901fa155884707e61790476ec9281f0",
        "5972ea585522717e76fefb47281a95b583ff9d29928f9871240577aa6b22147f",
        "01ccdded8a885fd707d8a785aaf3f9007205022ed6a21fed0a7b0b3918af",
        "019b93a70d551b4f878d3e8cdf3343944904d5c6aaa5f78aa9fa771d3b7b",
    },
    {
        &hecdsa_bin_curve_c2tnb239v2, "c2tnb239v2",
        "0714212e3b4855626f7c8996a3b0bdcad7e4f1fe0b1825323f4c59667380",
        "04208cc7202c5bb5eecabad587c83a45343ad8e14a7cb7a0e8e5a0c8a723200af57ac078e9262d6bc65fa742b0abb7daf14108c007595a4588269f0322",
        "0e1b2835424f5c697683909daab7c4d1deebf805121f2c394653606d7a87",
        "047cee5ecd9b22407814f3561041f1429fc4334b88e29d4270f687a687bae64b494a1ad7cdb00af71be74234acd0c1c50a02dc72bbfbd7dcb74e7ed4b6",
        "2838e6260d52df9833a5bfe6a194df98dd0dfe5cd1599b8951fab85626e8",
        "04297dcf0ff892fdce1dbfb7a4983baccce9d65db6a49b34fd6a27e41c8b5879486150721acedd729e5459be3d8baae471b9f5afc6bf803be3dac0519b",
        "5972ea585522717e76fefb47281a95b583ff9d29928f9871240577aa6b22147f",
        "0b4ae6396538d07a0e0d0ee8ece7ef3e9216098c4b2ea456420e0dd4f9c3",
        "014b3571b6e23bc056f3a67972e437119732aa464595f689d4b013c6b41d",
    },
    {
        &hecdsa_bin_curve_c2tnb239v3, "c2tnb239v3",
        "0714212e3b4855626f7c8996a3b0bdcad7e4f1fe0b1825323f4c59667380",
        "0457d7d9306288c19d7aab31b6313e20609399542f5798e09bfedfcc90f7556d3e933c7869bd73f9d87206c529cf69b95c8eaa66592df1a3e2def6f35b",
        "014e5b6875828f9ca9b6c3d0ddeaf82595d9252b328eed3fbdc7d65f2d88",
        "043cefd1774b6cdab7c11e55880e28921b3a3270d459adba20797e30b730545ebc9b82eccafb54771567a2abb30c74b5fa44bee5d1ddb2189c13c56f0f",
        "7ed0510dfb38a1daa12bc8191ea0337a2820078191a96f30845ad95d2096",
        "0469f31cfcfc920a326f8a7da72e817b408edb822369345e2b9ddc8988e44c759d6e0c8f9f597110cc0783c283875c1f51f769086221a3f39aaf99f39c",
        "5972ea585522717e76fefb47281a95b583ff9d29928f9871240577aa6b22147f",
        "0b8feb3d60cdba2c3c30844a59ecd0df438ad052419e38e90c07b66ca16c",
        "07f134d2009a46b93eccc299ef4df9fae2bbc2e4f0e4a2df279158acf578",
    },
    {
        &hecdsa_bin_curve_c2pnb272w1, "c2pnb272w1",
        "000037bc41fadfbd8c76d60547bcf1b58b2138c3ff7af228c5b9b8e1436750852e07",
        "048707f83552b38f7bed000d46759e978566e9f6d1f28dac941de0a2a7fdaf8386742a95a71d5ac7862279b9bc2402b7ea1262468cc306f2d7ebbecc5c09e58d88d1621fca",
        "0000620fc1afc08b3f81d8f04b68b199198da4af2e9a4fce99fa22876099a5784e0e",
        "043d18dd3496bf47e5b2f909967a9ec31ecdc0144d0e58b7ee650ba49ad0cd02453d572efdf8c1cf237eba860c416216d16ccbf7980d80fc5fffee4c8fe53574e4bc82dbd6",
        "3a1a410903154f533f135eeaba3274050ae0fcf091f6edbf0cc1c840f6f2c0a6e36a",
        "04390cb6d2769d42ab1575a0124de9477eecf646bb167a7bf558022f573d22e91be47815d72a880c87d92430db0c8f3cdb5479a9aa1ebc966fbff4ea2c0d5d9508cf38b2ff",
        "5972ea585522717e76fefb47281a95b583ff9d29928f9871240577aa6b22147f",
        "0000fd91cd3958082ad54b37e4d337a043617b1c2e97a2f07eefdce03298c9b00b8a",
        "00002b1ead62ef6669947b911f82c84d8f2513e199372e89919a264eaa9e814105a6",
    },
    {
        &hecdsa_bin_curve_c2pnb304w1, "c2pnb304w1",
        "00003efc7cbb78f937f575b471f230ee6ead6ae7be52a02990ecae82d0dab88edc3b0ed5ed1d",
        "04a7dc114d44e3379b60a0467c083b00bee64989c0931a2396622b9ee0fc182eb3b8d59ad106e3cede35fcf75bdecb2bf7aead51d3e0175cb9ea8f7a6414be6a4ddf13d869b431655565bc4a6e",
        "00007ba727a2ce4ec9f575f11c9d1843c43f69e594e1d59023c244f26b3401d9dde9da4b47d2",
        "043f60b85e31760beb6ab090b964302ed3b7978654ebd1ccea1fb4ede13a52373d96720adf7753c3c3cd42ee08322be2aea37bb874aff408f761dde72e0f6e389d0a7e2dd322215bc20c9910f3",
        "49f2100d91a482455f482c736567881754b8956d0c0c936c31d7824e6de67d8cf7369aeb0f19",
        "04ce0747a098170981e95d27af79094d43a7e6f7c9e6e211d6eec4d214dd508a965227e653e6869dac8738c0a592835aa5e95f6cd95f7f17fdc46cf264480ea88f529db37e4d61db386628a2a0",
        "5972ea585522717e76fefb47281a95b583ff9d29928f9871240577aa6b22147f",
        "0000b9825f5cfbfe03458294cf872b4c523b16da90202031938e2dbc120c7798d38ad601336e",
        "0000b3015a2227b411bcf268293a0cbe111d51a682e46775d1cf3a452d9259e66051e16408f7",
    },
    {
        &hecdsa_bin_curve_c2tnb359v1, "c2tnb359v1",
        "00577f7f12dc8b477cf5ccf4f4885200bcf26b416968fd44019e4251195bdd180806688f3e227b2e3cda530157",
        "044e9d60cf961fea9ca39a87cc46b55b17311cbe0a6600fee8a12e0530a58791e7a8edaaf00dd4c02d96f9db1fe6593e1f2c28044a5656f6ede40d8254b3871724861abda905fdd619f5325d10702c191503bcd61f325be54305cf",
        "00a1e4d6f177c8339176175a4c66ed3da906ea8bcec0dc5ccaf73242c63e339c6f5f1656a7630861719f83d372",
        "040574778b062b25d7bc6c6017f918e4b5f79e00e7e816743dd405281637b6ac8cc1f81a6db7103b51600edac4b101f7237ebd935a15c038c46912528d4add13e8741b389f8c007341bbc39d8a9e5391c2fb19ae6d02934e8ac9ce",
        "240d9b6d9c28f7861b47aedf2723e6e8c71af3fdacaac78bce1e5450f207b344d13190b3a08502cbe718c29f2d",
        "046774736eb74556819f8201066acb1c7f010655bcfbad015cc5f889bbb8e819fc7ded9831bee4b2d5f60febf6df65e70d9c41ab500150e14c2e14c4d959f903488c406e148f59a73f53bae9d3faf9959bb6d758084ff7e4474e27",
        "5972ea585522717e76fefb47281a95b583ff9d29928f9871240577aa6b22147f",
        "0049fe6c32f20798e1a01b3c040e37997c3ee2bab7bcc9c5c274a26ec950b249b00b1e8166f488ec49e8c73892",
        "009f4d9697b9cc5a8071575d16f03ea9a6ab3b568aed5dfd4030bfdb68b4e1db1c9abb0c0eb47f062921fc508e",
    },
    {
        &hecdsa_bin_curve_c2pnb368w1, "c2pnb368w1",
        "000025f0e8c9ee4870dd5006427a0f088a997789295929c05ad0c55360d4c30ac9e0632640e1847ec37ac086dbe0",
        "048a53e8d7582c773a797c5f425c34ad8c52076b8053e6eb6c38d2b661bc8ce2a639be01418a06e3cb4b23fc84dbf1876a6adc2e8d42568784c1d83f1d0c21cca312630b4b942ddf7df8e78c360661440590272a25a0e8e527e870342a",
        "0000390ebca42c1e4c3bc83cf4512b1b68493c7b94c8ab8801f9fe4c91372e21d9e8895df55b5a8b5e6dd98885b2",
        "046cda62fd2c841e0c635c15eac7d81eb3632b4a7bd50e569db21150897679d811f77d938cb5cc419c01fb46ba5a0dc1948b1522f5b0f4ac143b162ff483b8236183d9e79aa3a3de537adbe16f3c7b2101dfbd0b8006efcbbec84f57dd",
        "5f65c61c893ccce8a20e41f7113682082da8318fed33306d87f3db5a27dd0171b61df3a1c59338f871c8009012bd",
        "0419b1ca980e1c890ab550328db4ed02dd9dc301bd52dae52072e2ace3d916d498ec07a07aa3323452e607dc214bdf8c87013fe65e6652d92d03319e2912b5dbc873649ddeb7662036a60d4ba37dfae3817afe3dfc31a8149a1f911580",
        "5972ea585522717e76fefb47281a95b583ff9d29928f9871240577aa6b22147f",
        "000072beb966afb930d5bb8c3ee82d37729d024d4f77e788da3910014476752f591dc87cac1d6047eb92af4f0586",
        "0000daecd30efca89caab7412a7d960f1957e4d839b1e7f268d4221285385d6095000f85c22da87e6d8c7c4a5d37",
    },
    {
        &hecdsa_bin_curve_c2tnb431r1, "c2tnb431r1",
        "0001700328972a4fbe5176e5789e0c9fc533c6eb59ed12811439a83b9eb11b222bd7b5c5aabbbf00d1a343e158d740d9ea0a2b936e3b",
        "0460cef89ba5ca7be1de9c068e290bbf88fe0ef905e4496072836fe5c6ed4723153f946ed1d09ec09687b795635cf8c0723388b2dc88c952de2a15efe576f202762a23e64695ec368908cc251cf40db3b6083752fbead096c80a5064789158fff47bd3140318838bf49dbe459e",
        "0002c6af29edd65114fd783c249f634bc68a71ecb09913d7c03afee7dd77bc00a1d5c6e941830b20d007858e8d9983c368bdd3446209",
        "0428c7908c32e9156d2564116e75296b3ea4e62f1ff46d5a3e2d8acdc57edbee9203c47bc32d17a2f2bac24eb9029b2a8dcc2e82fb24a643e87806df12a2caaa05d44c26c871acbb6a25ecdbd49defd32ea9e200ffd12c9826e8ee1bbb8ace152a211507cfffe5d94d5aceac51",
        "11be48122990c2f0ff027010fbfd316762dc65fe3331265d6851484695ce2f32c783c6945a503ceb1a571580930d965fea40612d1cd6",
        "040f88a5f4afb2ba9dc100d459e9b615945296f91b8510d04c427218082d21df55b286fc4a382326d7524337ebdf17ef4f3a7c5713c16b764a4bd93d353b6e351d8a1951930b1533962061232b35a624dd4374e6898f62662a2529b2312600ea72365b554886c580cab22d6c1f",
        "5972ea585522717e76fefb47281a95b583ff9d29928f9871240577aa6b22147f",
        "00031bd25546b6b5d64d501923e159ffb06862e0daffda48b602d91dd66cdefdc73324dd3a077450a1071f10723f8a52e15be8e8bb1f",
        "0002a9641bb20b6749bae8a7aabb06ee5dea804a5faa66c0226b8930b276488b9a45ce5f5519b93672381eab7388f36ea0141721084a",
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
