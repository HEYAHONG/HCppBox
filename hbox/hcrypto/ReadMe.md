# 说明

hcrypto 是纯软件密码学算法与协议基础组件，算法均使用 C 实现，具体接口、参数与行为以各头文件注释为准。

# 大数计算

## hbignum

本组件主要用于软件实现大数计算，与硬件架构无关。

- [hbignum.h](hbignum.h)
- [hbignum.c](hbignum.c)
- [hbignum](hbignum)

## GOST

纯软件实现 GOST 系列摘要、分组密码、MAC/KDF、VKO 与椭圆曲线签名验签。

- [hgost.h](hgost.h)
- [hgost.c](hgost.c)
- [hgost_ecc.c](hgost_ecc.c)

## hgf2m

GF(2^m)多项式基有限域运算，支持加/减、乘法、平方、求逆、平方根与二次方程求解。

- [hgf2m.h](hgf2m.h)
- [hgf2m.c](hgf2m.c)

# 数据编码/解码

## base16

16进制字符串编解码。

- [hbase16.h](hbase16.h)
- [hbase16.c](hbase16.c)

## base64

Base64编解码。

- [hbase64.h](hbase64.h)
- [hbase64.c](hbase64.c)

## ASN.1

ASN.1 BER/DER与PEM编解码，支持BOOLEAN原始值保留、DER规范化校验与无模板TLV重编码（含已排序SET的递归规范化）。

- [hasn1.c](hasn1.c)
- [hasn1.h](hasn1.h)
- [hasn1](hasn1)

# 数据校验

## BCC

块校验字符（BCC）计算。

- [hbcc.h](hbcc.h)
- [hbcc.c](hbcc.c)

## LRC

纵向冗余校验（LRC）计算。

- [hlrc.h](hlrc.h)
- [hlrc.c](hlrc.c)

## CRC

CRC校验计算，包含多种预置参数表。

- [hcrc.h](hcrc.h)
- [hcrc.c](hcrc.c)
- [hcrc](hcrc)

# 对称加密

## 分组密码

### AES

支持AES-CBC、AES-GCM、AES-CCM/CCM8等模式及TLS CBC-HMAC。

`haes_xts_context_t`与`hsm4_xts_context_t`末尾追加`key_set`字段（ABI变化，下游需重新编译）；未设置密钥或设置失败时XTS加解密失败并清零输出。

- [haes.h](haes.h)
- [haes.c](haes.c)
- [hccm.h](hccm.h)
- [hccm.c](hccm.c)

### ASCON-AEAD128

支持NIST SP 800-232 ASCON-AEAD128与ASCON-HASH256。

- [hascon.h](hascon.h)
- [hascon.c](hascon.c)

### DES / 3DES

支持DES、3DES-EDE3-CBC、DESX-CBC/ECB与RFC 3217 3DES密钥封装。

- [hdes.h](hdes.h)
- [hdes.c](hdes.c)
- [hdesx.h](hdesx.h)
- [hdesx.c](hdesx.c)
- [hdes3_wrap.h](hdes3_wrap.h)
- [hdes3_wrap.c](hdes3_wrap.c)

### Blowfish

支持32~448位密钥的ECB/CBC。

- [hblowfish.h](hblowfish.h)
- [hblowfish.c](hblowfish.c)

### CAST5

支持40~128位密钥的ECB/CBC。

- [hcast5.h](hcast5.h)
- [hcast5.c](hcast5.c)

### IDEA

支持128位密钥的ECB/CBC。

- [hidea.h](hidea.h)
- [hidea.c](hidea.c)

### RC5

支持RC5-32/12的可变长度密钥ECB/CBC。

- [hrc5.h](hrc5.h)
- [hrc5.c](hrc5.c)

### SEED

支持128位密钥的ECB/CBC。

- [hseed.h](hseed.h)
- [hseed.c](hseed.c)

### SM4

SM4分组密码实现。

- [hsm4.h](hsm4.h)
- [hsm4.c](hsm4.c)

### ARIA

支持128/192/256位密钥的ECB/CBC/CTR/CFB/OFB以及GCM/CCM。

- [haria.h](haria.h)
- [haria.c](haria.c)

### Camellia

支持128/192/256位密钥的ECB/CBC/CTR/CFB/OFB以及GCM。

- [hcamellia.h](hcamellia.h)
- [hcamellia.c](hcamellia.c)

### RC2

RC2分组密码实现。

- [hrc2.h](hrc2.h)
- [hrc2.c](hrc2.c)

### Serpent

支持128/192/256位密钥的ECB/CBC/CTR/CFB/OFB。

- [hserpent.h](hserpent.h)
- [hserpent.c](hserpent.c)

### Twofish

支持128/192/256位密钥的ECB/CBC/CTR/CFB/OFB。

- [htwofish.h](htwofish.h)
- [htwofish.c](htwofish.c)

## 流加密

### RC4

RC4流密码实现。

- [hrc4.h](hrc4.h)
- [hrc4.c](hrc4.c)

### RC4-HMAC-MD5

支持OpenSSL RC4-HMAC-MD5拼接模式，可用于TLS与兼容性测试。

- [hrc4_hmac_md5.h](hrc4_hmac_md5.h)
- [hrc4_hmac_md5.c](hrc4_hmac_md5.c)

### NULL

NULL密码不做任何变换，直接将输入复制到输出。

- [hnull.h](hnull.h)
- [hnull.c](hnull.c)

### ChaCha20

支持ChaCha20与ChaCha20-Poly1305 AEAD。

- [hchacha20.h](hchacha20.h)
- [hchacha20.c](hchacha20.c)

### Salsa20

支持256位密钥、64位nonce与64位计数器的Salsa20/20流密码。

- [hsalsa20.h](hsalsa20.h)
- [hsalsa20.c](hsalsa20.c)

# 消息摘要

## MD4

MD4消息摘要。

- [hmd4.h](hmd4.h)
- [hmd4.c](hmd4.c)

## MD5

MD5消息摘要。

- [hmd5.h](hmd5.h)
- [hmd5.c](hmd5.c)

## MD5-SHA1

OpenSSL兼容的MD5-SHA1拼接摘要。

- [hmd5sha1.h](hmd5sha1.h)
- [hmd5sha1.c](hmd5sha1.c)

## MD2

RFC 1319 MD2消息摘要。

- [hmd2.h](hmd2.h)
- [hmd2.c](hmd2.c)

## MDC2

ISO 10118-2 MDC2摘要，按OpenSSL legacy语义使用DES构造。

- [hmdc2.h](hmdc2.h)
- [hmdc2.c](hmdc2.c)

## Whirlpool

ISO 10118-3 Whirlpool 512-bit消息摘要。

- [hwhirlpool.h](hwhirlpool.h)
- [hwhirlpool.c](hwhirlpool.c)

## SHA-1 / SHA-2 / SHA-3 / SHAKE

支持SHA-1/SHA-2/SHA-3与SHAKE系列摘要。

- [hsha.h](hsha.h)
- [hsha.c](hsha.c)

## BLAKE2

支持BLAKE2b/BLAKE2s（RFC 7693）及带密钥模式。

- [hblake2.h](hblake2.h)
- [hblake2.c](hblake2.c)

## cSHAKE

NIST SP 800-185 cSHAKE128/256，支持函数名N与自定义字符串S。

- [hcshake.h](hcshake.h)
- [hcshake.c](hcshake.c)

## TurboSHAKE

RFC 9861 TurboSHAKE128/256，支持1~127域分隔字节。

- [hturboshake.h](hturboshake.h)
- [hturboshake.c](hturboshake.c)

## KangarooTwelve

RFC 9861 KT128/256，支持自定义字符串。

- [hkt.h](hkt.h)
- [hkt.c](hkt.c)

## NULL摘要

兼容OpenSSL NULL digest：丢弃输入，输出长度固定为0。

- [hnull.h](hnull.h)
- [hnull.c](hnull.c)

## RIPEMD160

RIPEMD-160消息摘要。

- [hripemd160.h](hripemd160.h)
- [hripemd160.c](hripemd160.c)

## SM3

SM3消息摘要。

- [hsm3.h](hsm3.h)
- [hsm3.c](hsm3.c)

# 消息认证码

## HMAC

基于哈希运算的消息认证码，支持组件内各摘要算法。

- [hhmac.h](hhmac.h)
- [hhmac.c](hhmac.c)

# 密钥派生函数

## HKDF

RFC 5869，支持Extract、Expand与一次性计算，摘要为SHA-256/SHA-384/SHA-512。

- [hkdf.h](hkdf.h)
- [hkdf.c](hkdf.c)

## TLS PRF

实现TLS1.0~1.2 PRF与TLS1.3 HKDF-Extract/HKDF-Expand-Label。

- [hprf.h](hprf.h)
- [hprf.c](hprf.c)

## KBKDF

SP 800-108，支持Counter、Feedback与Double-Pipeline模式，PRF为HMAC-SHA2。

- [hkbkdf.h](hkbkdf.h)
- [hkbkdf.c](hkbkdf.c)

## SSKDF

SP 800-56C，支持Hash与HMAC两种单步密钥派生方式。

- [hsskdf.h](hsskdf.h)
- [hsskdf.c](hsskdf.c)

## X963KDF

ANSI X9.63密钥派生，摘要为SHA-256/SHA-384/SHA-512。

- [hx963kdf.h](hx963kdf.h)
- [hx963kdf.c](hx963kdf.c)

## X942KDF

ANSI X9.42密钥派生，摘要为SHA-256/SHA-384/SHA-512并支持OtherInfo组件。

- [hx942kdf.h](hx942kdf.h)
- [hx942kdf.c](hx942kdf.c)

## PBKDF1

PKCS#5 PBKDF1，摘要为MD5/SHA-1。

- [hpbkdf1.h](hpbkdf1.h)
- [hpbkdf1.c](hpbkdf1.c)

## PBKDF2

RFC 8018 PBKDF2，PRF支持HMAC-SHA1/SHA2/SHA3系列。

- [hpbkdf2.h](hpbkdf2.h)
- [hpbkdf2.c](hpbkdf2.c)

## scrypt

RFC 7914 scrypt，支持N/r/p参数并限制内存用量。

- [hscrypt.h](hscrypt.h)
- [hscrypt.c](hscrypt.c)

## Argon2

RFC 9106 Argon2d/Argon2i/Argon2id，支持memory/time/parallelism等参数。

- [hargon2.h](hargon2.h)
- [hargon2.c](hargon2.c)

## SSHKDF

RFC 4253 SSH密钥派生，支持A/B/C/D/E/F六种派生类型。

- [hsshkdf.h](hsshkdf.h)
- [hsshkdf.c](hsshkdf.c)

## IKEv2KDF

RFC 7296 IKEv2密钥派生，支持SKEYSEED生成、密钥材料(DKM)与重密钥派生。

- [hikev2kdf.h](hikev2kdf.h)
- [hikev2kdf.c](hikev2kdf.c)

## KRB5KDF

RFC 3961 Kerberos 5密钥派生，支持DES-EDE3-CBC与AES-128/192/256-CBC。

- [hkrb5kdf.h](hkrb5kdf.h)
- [hkrb5kdf.c](hkrb5kdf.c)

## SNMPKDF

RFC 3414 SNMP密钥派生。

- [hsnmpkdf.h](hsnmpkdf.h)
- [hsnmpkdf.c](hsnmpkdf.c)

## SRTPKDF

RFC 3711 SRTP密钥派生，支持AES-128/192/256-CTR。

- [hsrtpkdf.h](hsrtpkdf.h)
- [hsrtpkdf.c](hsrtpkdf.c)

## PVKKDF

微软PVK私钥文件密钥派生，摘要为MD4/MD5/SHA-1。

- [hpvkkdf.h](hpvkkdf.h)
- [hpvkkdf.c](hpvkkdf.c)

## HMAC-DRBG KDF

SP 800-90A HMAC-DRBG派生接口，支持SHA-1/SHA-2系列。

- [hhmacdrbg_kdf.h](hhmacdrbg_kdf.h)
- [hhmacdrbg_kdf.c](hhmacdrbg_kdf.c)

## CTR-DRBG

SP 800-90A CTR-DRBG，支持AES-128/192/256、可选派生函数、重播种与附加输入。

- [hctrdrbg.h](hctrdrbg.h)
- [hctrdrbg.c](hctrdrbg.c)

## Hash-DRBG

SP 800-90A Hash-DRBG，支持SHA-1/SHA-2系列、重播种与附加输入。

- [hhashdrbg.h](hhashdrbg.h)
- [hhashdrbg.c](hhashdrbg.c)

## HMAC-DRBG

SP 800-90A HMAC-DRBG，支持SHA-1/SHA-2系列、重播种与附加输入。

- [hhmacdrbg.h](hhmacdrbg.h)
- [hhmacdrbg.c](hhmacdrbg.c)

## POLY1305

Poly1305消息认证码。

- [hpoly1305.h](hpoly1305.h)
- [hpoly1305.c](hpoly1305.c)

## CMAC

AES-CMAC（RFC 4493）与DES3-CMAC。

- [hcmac.h](hcmac.h)
- [hcmac.c](hcmac.c)

## GMAC

基于AES-GCM的GMAC，仅认证附加数据，支持AES-128/256。

- [hgmac.h](hgmac.h)
- [hgmac.c](hgmac.c)

## KMAC

NIST SP 800-185 KMAC128/KMAC256，支持自定义字符串。

- [hkmac.h](hkmac.h)
- [hkmac.c](hkmac.c)

## SipHash

SipHash-2-4与SipHash-1-3，128位密钥与64位标签。

- [hsiphash.h](hsiphash.h)
- [hsiphash.c](hsiphash.c)

## UMAC

RFC 4418 UMAC（默认AES-128），支持UMAC-32/64/96/128。

- [humac.h](humac.h)
- [humac.c](humac.c)

# 密钥封装 / 后量子

## HPKE

支持X25519、X448与P-256/P-384/P-521 KEM、HKDF-SHA2与AES-GCM/ChaCha20-Poly1305 AEAD及base/psk/auth/auth_psk模式。

- [hhpke.h](hhpke.h)
- [hhpke.c](hhpke.c)

## ML-KEM

支持ML-KEM-512/768/1024（FIPS 203）。

- [hmlkem.h](hmlkem.h)
- [hmlkem.c](hmlkem.c)
- [hmlkem](hmlkem)

## FrodoKEM

支持FrodoKEM-640/976/1344的AES与SHAKE共6个标准参数集，包含对称盐与隐式拒绝。

- [hfrodokem.h](hfrodokem.h)
- [hfrodokem.c](hfrodokem.c)

## Streamlined NTRU Prime

支持Streamlined NTRU Prime的sntrup761与sntrup857两个标准参数集，包含多项式编码、哈希确认与隐式拒绝。

- [hsntrup.h](hsntrup.h)
- [hsntrup.c](hsntrup.c)

## 混合KEM

实现X25519、P-256/P-384/P-521、SM2与X448同ML-KEM组合的混合KEM。

- [hmlxkem.h](hmlxkem.h)
- [hmlxkem.c](hmlxkem.c)

# 常量时间与侧信道加固

密钥相关运算提供纯可移植C的常量时间/统一执行路径加固，并可通过编译期宏按总开关或算法独立开关启用/禁用。

- [hconstanttime.h](hconstanttime.h)
- [hconstanttime_ecc.h](hconstanttime_ecc.h)

# 数字签名

## 证书

X.509证书解析、签名与验证，支持RFC 3779地址扩展与RSA/ECDSA/EdDSA/SM2/DSA/PQ等签名算法。

- [hx509.h](hx509.h)
- [hx509.c](hx509.c)
- [hx509](hx509)

## ECDSA

支持prime域与二进制域曲线的密钥生成、公钥压缩/解压、ECDH与ECDSA。

- [hecdsa.h](hecdsa.h)
- [hecdsa.c](hecdsa.c)
- [hecdsa](hecdsa)

## SM2

支持SM2签名/验签、ECDH与公钥加密，密钥派生使用SM3计数器KDF。

- [hsm2.h](hsm2.h)
- [hsm2.c](hsm2.c)
- [hsm2](hsm2)

## EdDSA

当前支持Ed25519与Ed448，并提供RFC 8032的Ed25519ctx、Ed25519ph与Ed448ph接口。

- [heddsa.h](heddsa.h)
- [heddsa.c](heddsa.c)
- [heddsa](heddsa)

## ECDH KEM

支持NIST P-256/P-384/P-521的DHKEM接口，公钥与密文均为SEC1未压缩编码。

- [hecdh.h](hecdh.h)
- [hecdh.c](hecdh.c)

## X25519

当前支持X25519 ECDHE与X25519 KEM。

- [hx25519.h](hx25519.h)
- [hx25519.c](hx25519.c)

## X448

当前支持X448 ECDHE与X448 KEM。

- [hx448.h](hx448.h)
- [hx448.c](hx448.c)

## PKCS#12 / 加密私钥

支持PKCS#8 EncryptedPrivateKeyInfo与PKCS#12 PFX解析/写出，以及RFC 7292 PKCS#12 KDF。

- [hpkcs12.h](hpkcs12.h)
- [hpkcs12.c](hpkcs12.c)

## PKCS#7 / CMS

支持CMS/PKCS#7 ContentInfo、SignedData签名/验签、EnvelopedData/AuthEnvelopedData/EncryptedData加解密与严格DER/BER/PEM编解码，支持附加/分离内容、多签名者/接收者、属性、证书/CRL、RSA/ECDH/X25519/X448/SM2/DH/GOST/KEM/HPKE、KEK/口令/OtherRecipientInfo(id-ori-kem)接收者及HSM密钥绑定；RSA-OAEP支持独立hash/MGF1摘要，KeyAgree校验originator证书私钥匹配，SignedData按RFC 5652计算版本；KEMRecipientInfo按RFC 9629支持ML-KEM-512/768/1024、HKDF与AES密钥包装，`hpkcs7_recipient_info_t`联合体末尾追加`other`字段（ABI变化）；其余内容类型以不透明DER容器保留。

- [hpkcs7.h](hpkcs7.h)
- [hpkcs7.c](hpkcs7.c)

## DSA

支持DSA签名/验签与参数生成，并校验参数合法性。

- [hdsa.h](hdsa.h)
- [hdsa.c](hdsa.c)
- [hdsa](hdsa)

## ML-DSA

支持ML-DSA-44/65/87（FIPS 204）签名/验签、上下文、external-mu与HashML-DSA接口。

- [hmldsa.h](hmldsa.h)
- [hmldsa.c](hmldsa.c)
- [hmldsa](hmldsa)

## SLH-DSA

支持SLH-DSA全部12个参数集（FIPS 205）的密钥生成、签名与验签。

- [hslhdsa.h](hslhdsa.h)
- [hslhdsa.c](hslhdsa.c)
- [hslhdsa](hslhdsa)

## LMS/HSS

支持LMS单层签名与HSS多层签名（RFC 8554），为有状态签名算法。

- [hlms.h](hlms.h)
- [hlms.c](hlms.c)

## XMSS

支持RFC 8391的12个标准参数集，为有状态签名算法。

- [hxmss.h](hxmss.h)
- [hxmss.c](hxmss.c)

## Falcon

支持Falcon-512与Falcon-1024参数集，提供随机/确定性密钥生成、签名与验签。

- [hfalcon.h](hfalcon.h)
- [hfalcon.c](hfalcon.c)
- [hfalcon](hfalcon)

# 不对称加密

## RSA

支持PKCS#1 v1.5、PSS与OAEP填充（OAEP支持独立hash与MGF1摘要）及RSASVE，私钥运算默认启用纯软件盲化。

- [hrsa.h](hrsa.h)
- [hrsa.c](hrsa.c)
- [hrsa](hrsa)
- [hpss.h](hrsa/hpss.h)
- [hpss.c](hrsa/hpss.c)
- [hoaep.h](hrsa/hoaep.h)
- [hoaep.c](hrsa/hoaep.c)
- [hrsa_kem.h](hrsa/hrsa_kem.h)
- [hrsa_kem.c](hrsa/hrsa_kem.c)

## DH

支持RFC 7919 FFDHE组与自定义p/g参数，提供密钥对生成、共享密钥派生及FIPS 186风格参数生成。

- [hdh.h](hdh.h)
- [hdh.c](hdh.c)

# 随机数生成

## RNG

提供多种随机数生成器实现及统一接口。

- [hrng.h](hrng.h)
- [hrng.c](hrng.c)
- [hrng](hrng)

# HSM

`hhsm` 提供纯 C 的 HSM 公共 API、provider 运行时、软件/mock 参考后端、可选 PKCS#11 适配后端、对象/持久化、对称/非对称、密钥协商/KEM/HPKE、后量子/有状态签名及密钥包装能力，并通过 `hx509_private_key_t` 支持 hx509 密钥句柄绑定，默认不依赖硬件、外部库或 pthread。详见 [hhsm/ReadMe.md](hhsm/ReadMe.md)。

# 可外部配置的宏定义

可外部配置的宏定义如下:

| 宏定义 | 说明 | 备注 |
|---|---|---|
| `HAES_AESNI` | 启用/禁用 x86/x86-64 AES-NI 硬件加速 | 默认 `1`；无 AES-NI/非 x86 自动回退纯软件 |
| `HCRYPTO_CONSTANT_TIME` | 常量时间/侧信道加固总开关 | 默认 `1`；设为 `0` 回退可变时间路径 |
| `HECDSA_CONSTANT_TIME` | ECDSA prime 域常量时间开关 | 默认跟随总开关 |
| `HECDSA_BIN_CONSTANT_TIME` | 二进制域 ECDSA/GF(2^m) 常量时间开关 | 默认跟随 ECDSA 开关 |
| `HSM2_CONSTANT_TIME` | SM2 常量时间开关 | 默认跟随总开关 |
| `HEDDSA_CONSTANT_TIME` | Ed448 常量时间开关 | 默认跟随总开关 |
| `HGOST_CONSTANT_TIME` | GOST ECC 常量时间开关 | 默认跟随总开关 |
| `HCRYPTO_ENABLE_INTERNAL_TEST_API` | 启用内部测试辅助接口 | 默认 `0`，不进入公共符号表 |
| `HRSA_BLINDING` | RSA 私钥运算盲化开关 | 默认 `1`；设为 `0` 关闭盲化 |
| `HRSA_RSA_MIN_MODULUS_BITS` | RSA 模数最小位长策略 | 默认 `512` |
| `HRSA_RSA_MAX_MODULUS_BITS` | RSA 模数最大位长策略 | 默认 `16384` |
| `HRSA_RSA_MAX_EXPONENT_BITS` | RSA 公钥指数最大位长 | 默认 `256` |
| `HRSA_KEY_MAX_BYTES` | RSA 密钥字段缓冲上限 | 默认 `512` |
| `HRSA_KEYGEN_CONTEXT_TEMP_COUNT` | RSA 密钥生成上下文临时大数个数 | 默认 `16` |
| `HX509_RFC3779_MAX_FAMILIES` | RFC 3779 地址族数量上限 | 默认 `32` |
| `HX509_RFC3779_MAX_ADDRESS_RANGES` | RFC 3779 地址范围数量上限 | 默认 `256` |
| `HX509_RFC3779_MAX_AS_RANGES` | RFC 3779 AS 范围数量上限 | 默认 `256` |
| `HPKCS12_MAX_CERTIFICATES` | PKCS#12 最大证书数 | 默认 `16` |
| `HPKCS12_MAX_SECRET_BAGS` | PKCS#12 最大 secretBag 数 | 默认 `16` |
| `HPKCS12_MAX_KDF_ITERATIONS` | PKCS#12 KDF 最大迭代次数 | 默认 `10000000` |
| `HPKCS12_KDF_MAX_OUTPUT_LENGTH` | PKCS#12 KDF 最大输出长度 | 默认 `1024` |
| `HPKCS12_KDF_MAX_SALT_LENGTH` | PKCS#12 KDF 最大盐长度 | 默认 `256` |
| `HPKCS12_KDF_MAX_PASSWORD_LENGTH` | PKCS#12 KDF 最大口令长度 | 默认 `256` |
| `HPKCS7_MAX_INPUT_LENGTH` | PKCS#7/CMS 输入数据最大长度 | 默认 `16MiB` |
| `HPKCS7_MAX_DEPTH` | PKCS#7/CMS ASN.1嵌套深度上限 | 默认 `32` |
| `HPKCS7_MAX_ELEMENTS` | PKCS#7/CMS ASN.1元素总数上限 | 默认 `4096` |
| `HPKCS7_MAX_CONTENT_LENGTH` | PKCS#7/CMS 内容/属性值最大长度 | 默认 `8MiB` |
| `HPKCS7_MAX_OID_LENGTH` | PKCS#7/CMS OID内容长度上限 | 默认 `128` |
| `HPKCS7_MAX_ALGORITHM_PARAMETERS_LENGTH` | PKCS#7/CMS 算法参数最大DER长度 | 默认 `4096` |
| `HPKCS7_MAX_ATTRIBUTES` | PKCS#7/CMS 属性数量上限 | 默认 `64` |
| `HPKCS7_MAX_ATTRIBUTE_VALUES` | PKCS#7/CMS 单属性值数量上限 | 默认 `64` |
| `HPKCS7_MAX_CERTIFICATES` | PKCS#7/CMS 证书数量上限 | 默认 `64` |
| `HPKCS7_MAX_CRLS` | PKCS#7/CMS CRL数量上限 | 默认 `64` |
| `HPKCS7_PEM_MAX_LABEL_LENGTH` | PKCS#7/CMS PEM标签最大长度 | 默认 `64` |
| `HPKCS7_PEM_MAX_LINE_LENGTH` | PKCS#7/CMS PEM输入行最大长度 | 默认 `255` |
| `HPKCS7_PEM_LINE_LENGTH` | PKCS#7/CMS PEM编码每行字符数 | 默认 `64` |
| `HPKCS7_MAX_SIGNERS` | PKCS#7/CMS SignedData签名者数量上限 | 默认 `16` |
| `HPKCS7_MAX_SIGNATURE_LENGTH` | PKCS#7/CMS 单签名值长度上限 | 默认 `65536` |
| `HPKCS7_MAX_RECIPIENTS` | PKCS#7/CMS EnvelopedData接收者数量上限 | 默认 `16` |
| `HPKCS7_MAX_ENCRYPTED_KEY_LENGTH` | PKCS#7/CMS 单接收者加密密钥长度上限 | 默认 `4096` |
| `HPKCS7_MAX_KDF_ITERATIONS` | PKCS#7/CMS 基于口令的密钥派生最大迭代次数 | 默认 `10000000` |
| `HPKCS7_MAX_SALT_LENGTH` | PKCS#7/CMS 盐值长度上限 | 默认 `1024` |
| `HPKCS7_MAX_IV_LENGTH` | PKCS#7/CMS IV/Nonce长度上限 | 默认 `64` |
| `HPKCS7_MAX_PASSWORD_LENGTH` | PKCS#7/CMS 口令长度上限 | 默认 `1024` |
| `HPKCS7_ALLOW_WEAK_ALGORITHMS` | PKCS#7/CMS 默认是否允许MD5/SHA-1等弱摘要 | 默认 `0` |
| `HHKDF_MAX_HASH_LENGTH` | HKDF 最大摘要长度 | 默认 `64` |
| `HHKDF_MAX_OUTPUT_LENGTH` | HKDF 最大输出长度 | 默认 `255*HHKDF_MAX_HASH_LENGTH` |
| `HPRF_MAX_OUTPUT_LENGTH` | TLS PRF 最大输出长度 | 默认 `64*1024` |
| `HPRF_TLS13_MAX_CONTEXT_LENGTH` | TLS1.3 PRF 最大 context 长度 | 默认 `255` |
| `HPRF_TLS13_MAX_LABEL_LENGTH` | TLS1.3 PRF 最大 label 长度 | 默认 `249` |
| `HKBKDF_MAX_OUTPUT_LENGTH` | KBKDF 最大输出长度 | 默认 `1MiB` |
| `HSSKDF_MAX_OUTPUT_LENGTH` | SSKDF 最大输出长度 | 默认 `1MiB` |
| `HX963KDF_MAX_OUTPUT_LENGTH` | X9.63 KDF 最大输出长度 | 默认 `1MiB` |
| `HX942KDF_MAX_OUTPUT_LENGTH` | X9.42 KDF 最大输出长度 | 默认 `1MiB` |
| `HX942KDF_MAX_OTHER_INFO_LENGTH` | X9.42 KDF 最大 OtherInfo 长度 | 默认 `1MiB` |
| `HPBKDF1_MAX_ITERATIONS` | PBKDF1 最大迭代次数 | 默认 `10000000` |
| `HPBKDF2_MAX_ITERATIONS` | PBKDF2 最大迭代次数 | 默认 `10000000` |
| `HPBKDF2_MAX_SALT_LENGTH` | PBKDF2 最大盐长度 | 默认 `1024` |
| `HPBKDF2_MAX_OUTPUT_LENGTH` | PBKDF2 最大输出长度 | 默认 `1MiB` |
| `HSPSCRYPT_MAX_N` | scrypt 最大 N 参数 | 默认 `1<<20` |
| `HSPSCRYPT_MAX_MEMORY` | scrypt 最大内存限制 | 默认 `1GiB` |
| `HSPSCRYPT_MAX_OUTPUT_LENGTH` | scrypt 最大输出长度 | 默认 `1024` |
| `HARGON2_MIN_SALT_LENGTH` | Argon2 最小盐长度 | 默认 `8` |
| `HARGON2_MAX_INPUT_LENGTH` | Argon2 最大输入长度 | 默认 `65536` |
| `HARGON2_MAX_MEMORY` | Argon2 最大内存限制 | 默认 `1048576` |
| `HARGON2_MAX_ITERATIONS` | Argon2 最大迭代次数 | 默认 `65535` |
| `HARGON2_MAX_PARALLELISM` | Argon2 最大并行度 | 默认 `64` |
| `HARGON2_MAX_OUTPUT_LENGTH` | Argon2 最大输出长度 | 默认 `1024` |
| `HSSHKDF_MAX_OUTPUT_LENGTH` | SSH KDF 最大输出长度 | 默认 `1MiB` |
| `HIKEV2KDF_MAX_DKM_LENGTH` | IKEv2 KDF 最大 DKM 长度 | 默认 `2048` |
| `HIKEV2KDF_MAX_NONCE_LENGTH` | IKEv2 KDF 最大 nonce 长度 | 默认 `2048` |
| `HIKEV2KDF_MIN_SECRET_LENGTH` | IKEv2 KDF 最小共享秘密长度 | 默认 `28` |
| `HIKEV2KDF_MAX_SECRET_LENGTH` | IKEv2 KDF 最大共享秘密长度 | 默认 `1024` |
| `HSNMPKDF_MAX_PASSWORD_LENGTH` | SNMP KDF 最大口令长度 | 默认 `1MiB` |
| `HSNMPKDF_MIN_PASSWORD_LENGTH` | SNMP KDF 最小口令长度 | 默认 `8` |
| `HSRTPKDF_MIN_SALT_LENGTH` | SRTP KDF 最小盐长度 | 默认 `14` |
| `HHMACDRBG_KDF_MAX_OUTPUT_LENGTH` | HMAC-DRBG KDF 最大输出长度 | 默认 `1MiB` |
| `HCTR_DRBG_MAX_OUTPUT_LENGTH` | CTR-DRBG 最大单次输出长度 | 默认 `64KiB` |
| `HCTR_DRBG_RESEED_INTERVAL` | CTR-DRBG 重播种间隔 | 默认 `1<<48` |
| `HHASH_DRBG_MAX_SEED_LENGTH` | Hash-DRBG 最大种子材料长度 | 默认 `111` |
| `HHASH_DRBG_MAX_OUTPUT_LENGTH` | Hash-DRBG 最大单次输出长度 | 默认 `64KiB` |
| `HHASH_DRBG_RESEED_INTERVAL` | Hash-DRBG 重播种间隔 | 默认 `1<<48` |
| `HHMAC_DRBG_MAX_OUTPUT_LENGTH` | HMAC-DRBG 最大单次输出长度 | 默认 `64KiB` |
| `HHMAC_DRBG_RESEED_INTERVAL` | HMAC-DRBG 重播种间隔 | 默认 `1<<48` |
| `HASN1_BER_TYPE_TAG_MAX_LENGTH` | ASN.1 BER 标签最大编码长度 | 默认 `10` |
| `HASN1_BER_DER_MAX_DEPTH` | ASN.1 TLV/DER 递归深度上限 | 默认 `64` |
| `HASN1_BER_DER_MAX_ELEMENTS` | ASN.1 TLV/DER 元素总数上限 | 默认 `4096` |
| `HASN1_FILE_PEM_LABEL_MAX_LENGTH` | PEM 标签最大长度 | 默认 `64` |
| `HASN1_FILE_PEM_LINE_MAX_LENGTH` | PEM 输入行最大长度 | 默认 `255` |
| `HASN1_FILE_PEM_LINE_LENGTH` | PEM 编码每行字符数 | 默认 `64` |
| `HASN1_FILE_PEM_DECODE_BUFFER_SIZE` | PEM 解码缓冲区长度 | 默认 `64` |
| `HRNG_MT_N` | Mersenne Twister 状态数组长度 | 默认 `624` |
| `HRNG_MT_M` | Mersenne Twister 参数 M | 默认 `397` |
| `HRNG_LINEARCONGRUENTIAL_RAND48_RANDMAX` | rand48 最大返回值 | 默认 `INT_MAX` |
| `HSM4_BLOCK_SIZE` | SM4 分组大小 | 默认 `16` |
| `HED25519_GETRANDOM` | 自定义 Ed25519 随机字节读取钩子 | 默认 `hgetrandom(buffer,buffer_length,flags)` |
| `HHSM_PROVIDER_NAME_MAX` | HSM provider 名称最大长度 | 默认 `64` |
| `HHSM_MANUFACTURER_MAX` | HSM 厂商字符串长度 | 默认 `32` |
| `HHSM_MODEL_MAX` | HSM 模型字符串长度 | 默认 `32` |
| `HHSM_VERSION_MAX` | HSM 版本字符串长度 | 默认 `16` |
| `HHSM_LABEL_MAX` | HSM 令牌标签长度 | 默认 `64` |
| `HHSM_DESCRIPTION_MAX` | HSM 槽位描述长度 | 默认 `64` |
| `HHSM_OBJECT_LABEL_MAX` | HSM 对象标签长度 | 默认 `64` |
| `HHSM_OBJECT_ID_MAX` | HSM 对象ID字节长度上限 | 默认 `32` |
| `HHSM_OBJECT_MAX_MECHANISMS` | 单对象允许机制数量上限 | 默认 `8` |
| `HHSM_SOFT_MAX_MECHANISM_OPERATIONS` | 软件后端并发机制操作上下文上限 | 默认 `16` |
| `HHSM_MOCK_MAX_MECHANISM_OPERATIONS` | mock provider 并发机制操作上下文上限 | 默认 `16` |
| `HHSM_SOFT_MAX_HPKE_CONTEXTS` | 软件后端并发HPKE上下文上限 | 默认 `8` |
| `HHSM_MOCK_MAX_HPKE_CONTEXTS` | mock provider并发HPKE上下文上限 | 默认 `8` |
| `HHSM_MAX_DH_PARAM_BYTES` | 静态DH参数p/g/q字节上限 | 默认 `1024` |
| `HHSM_MECHANISM_MAX_INPUT_LENGTH` | 单次机制输入/缓冲长度上限 | 默认 `1048576` |
| `HHSM_MECHANISM_MAX_OUTPUT_LENGTH` | 单次机制输出长度上限 | 默认 `1048576` |
| `HHSM_MECHANISM_MAX_AAD_LENGTH` | AEAD AAD 长度上限 | 默认 `1048576` |
| `HHSM_SOFT_MAX_SLOTS` | 软件后端最大槽位数 | 默认 `4` |
| `HHSM_SOFT_MAX_SESSIONS` | 软件后端最大会话数 | 默认 `32` |
| `HHSM_SOFT_MAX_OBJECTS` | 软件后端单令牌最大对象数 | 默认 `32` |
| `HHSM_SOFT_MAX_OBJECT_BYTES` | 软件后端单对象材料字节上限 | 默认 `65536` |
| `HHSM_SOFT_MAX_STATES` | 软件后端单令牌最大原子状态数 | 默认 `16` |
| `HHSM_SOFT_MAX_STATE_BYTES` | 软件后端原子状态blob字节上限 | 默认 `65536` |
| `HHSM_SOFT_PIN_MIN_LENGTH` | 默认 PIN 最小长度 | 默认 `4` |
| `HHSM_SOFT_PIN_MAX_LENGTH` | PIN 最大长度 | 默认 `64` |
| `HHSM_SOFT_PIN_MAX_TRIES` | 默认 PIN 最大失败次数 | 默认 `5` |
| `HHSM_SOFT_PIN_LOCKOUT_MS` | 默认 PIN 锁定时间 | 默认 `60000` ms |
| `HHSM_SOFT_PIN_FAILURE_DELAY_MS` | 默认 PIN 失败退避基数 | 默认 `0` ms |
| `HHSM_SOFT_SESSION_TIMEOUT_MS` | 默认会话空闲超时 | 默认 `300000` ms |
| `HHSM_SOFT_PIN_HASH_ITERATIONS` | 默认 PIN 哈希迭代次数 | 默认 `10000` |
| `HHSM_SOFT_PIN_HASH_ITERATIONS_MAX` | PIN 哈希迭代次数上限 | 默认 `10000000` |
| `HHSM_SOFT_PIN_SALT_LENGTH` | PIN 盐长度 | 默认 `16` |
| `HHSM_SOFT_PIN_HASH_LENGTH` | PIN 哈希长度 | 默认 `32` |
| `HHSM_SOFT_PERSIST_PASSPHRASE_MAX` | 持久化/备份口令最大长度 | 默认 `128` |
| `HHSM_SOFT_PERSIST_SALT_LENGTH` | 持久化/备份盐长度 | 默认 `16` |
| `HHSM_SOFT_PERSIST_NONCE_LENGTH` | 持久化/备份AEAD nonce长度 | 默认 `12` |
| `HHSM_SOFT_PERSIST_TAG_LENGTH` | 持久化/备份AEAD标签长度 | 默认 `16` |
| `HHSM_SOFT_PERSIST_KDF_ITERATIONS` | 默认持久化PBKDF2迭代次数 | 默认 `10000` |
| `HHSM_SOFT_PERSIST_KDF_ITERATIONS_MAX` | 允许的最大PBKDF2迭代次数 | 默认 `10000000` |
| `HHSM_PERSIST_MAX_PLAINTEXT_BYTES` | 持久化/备份明文长度上限 | 默认 `4194304` |
| `HHSM_STORAGE_KEY_MAX` | 持久化存储键最大长度 | 默认 `64` |
| `HHSM_MOCK_MAX_SLOTS` | mock provider 最大槽位数 | 默认 `8` |
| `HHSM_MOCK_MAX_SESSIONS` | mock provider 最大会话数 | 默认 `16` |
| `HHSM_MOCK_MAX_OPERATIONS` | mock provider 最大异步操作数 | 默认 `8` |
| `HHSM_MOCK_MAX_OBJECTS` | mock provider 单槽位最大对象数 | 默认 `16` |
| `HHSM_MEMORY_STORE_MAX_ENTRIES` | 内存存储默认最大条目数 | 默认 `16` |
| `HHSM_MEMORY_STORE_MAX_VALUE_BYTES` | 内存存储默认单条目最大字节数 | 默认 `1048576` |
| `HHSM_MEMORY_STORE_MAX_KEY_LENGTH` | 内存存储键最大长度 | 默认 `HHSM_STORAGE_KEY_MAX` |
| `HHSM_MECHANISM_POLICY_DEFAULT` | 默认机制策略标志 | 默认 `0`；弱/旧算法默认关闭 |
| `HHSM_PKCS11_ENABLE` | 启用/禁用可选 PKCS#11 适配后端 | 默认 `0` |
| `HHSM_PKCS11_MAX_SLOTS` | PKCS#11 provider 缓存最大槽位数 | 默认 `16` |
| `HHSM_PKCS11_MAX_SESSIONS` | PKCS#11 provider 最大会话数 | 默认 `32` |
| `HHSM_PKCS11_MAX_OBJECTS` | PKCS#11 provider 单上下文最大对象映射数 | 默认 `128` |
| `HHSM_PKCS11_MAX_MECHANISM_OPERATIONS` | PKCS#11 provider 并发机制操作上下文上限 | 默认 `16` |
| `HHSM_PKCS11_MAX_MECHANISM_MAPS` | PKCS#11 provider 自定义机制映射条目上限 | 默认 `8` |
