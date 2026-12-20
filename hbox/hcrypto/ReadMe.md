# 说明

本组件主要实现一些软件实现的加密算法，用于在没有硬件专门支持的情况下使用相关算法。

# 大数计算

大数计算是很多算法的基础。

## hbignum

本组件主要用于软件实现大数计算,与硬件架构无关，但效率一般不高。

- [hbignum.h](hbignum.h)
- [hbignum.c](hbignum.c)
- [hbignum](hbignum)

## GOST

纯软件实现 GOST R 34.10-2012、GOST R 34.11-2012 Streebog 256/512、GOST R 34.12-2015
Magma/Kuznyechik、GOST 28147-89（id-tc26-gost-28147-param-Z、CNT/IMIT 与 CryptoPro key meshing）、
OMAC/CTR-ACPKM/MGM、KDF/KDF_TREE/PRF、TLSTREE、VKO 2012 256/512、椭圆曲线 ECDH 与签名验签
（GC256A-D、GC512A-C 及测试参数集）。

- [hgost.h](hgost.h)
- [hgost.c](hgost.c)
- [hgost_ecc.c](hgost_ecc.c)

## hgf2m

GF(2^m)多项式基有限域运算，支持加/减、乘法、平方、求逆、平方根与二次方程求解，
元素采用大端、固定`ceil(m/8)`字节编码，可用于二进制域椭圆曲线。

- [hgf2m.h](hgf2m.h)
- [hgf2m.c](hgf2m.c)

# 数据编码/解码

## base16

16进制字符串，类似base64，可用于将二进制编码为字符串。

- [hbase16.h](hbase16.h)
- [hbase16.c](hbase16.c)

## base64

- [hbase64.h](hbase64.h)
- [hbase64.c](hbase64.c)

## ASN.1

- [hasn1.c](hasn1.c)
- [hasn1.h](hasn1.h)
- [hasn1](hasn1)

# 数据校验

## BCC

- [hbcc.h](hbcc.h)
- [hbcc.c](hbcc.c)

## LRC

- [hlrc.h](hlrc.h)
- [hlrc.c](hlrc.c)

## CRC

- [hcrc.h](hcrc.h)
- [hcrc.c](hcrc.c)
- [hcrc](hcrc)

# 对称加密

## 分组密码

### AES

支持AES-CBC、AES-GCM与AES-CCM/CCM8。

haes_cbc_hmac提供TLS CBC记录接口，仅支持Encrypt-then-MAC(EtM，RFC 7366)，
可用于HMAC-SHA1/SHA256/SHA512(AES-128/192/256-CBC)。MAC-then-Encrypt(MtE)
因Lucky13类时序泄漏不再提供，请求关闭EtM将失败。

AES-EAX基于CTR与OMAC(0/1/2)，支持AES-128/192/256、任意长度nonce/AAD与16字节标签。

AES-SIV最多支持125个附加认证数据组件（明文作为最后一个组件，总组件数不超过126，RFC 5297）。

AEAD上下文必须先成功调用对应的密钥设置接口；未设置有效密钥或密钥设置失败后，加解密/标签操作
返回失败并清零输出/标签。`haes_gcm_context_t`、`haes_ocb_context_t`、`hccm_context_t` 末尾追加
`bits` 字段，`hascon_aead128_context_t`、`haria_gcm_context_t`、`haria_ccm_context_t`、
`hsm4_gcm_context_t`、`hsm4_ccm_context_t`、`hcamellia_gcm_context_t` 末尾追加 `key_set` 字段
（ABI变化，下游需重新编译）。

可选AES-NI硬件加速（仅x86/x86-64）：

| 宏 | 默认值 | 说明 |
|---|---|---|
| `HAES_AESNI` | `1` | 启用/禁用x86/x86-64 AES-NI密钥扩展与块加解密加速；外部可 `-DHAES_AESNI=0` 关闭回退纯软件 |

- 硬件路径位于 `haes_set_encrypt_key`/`haes_set_decrypt_key`（`aeskeygenassist`/`aesimc`）与
  `haes_encrypt`/`haes_decrypt`（`aesenc`/`aesenclast`/`aesdec`/`aesdeclast`）底层，ECB/CBC/CTR/
  CFB/OFB/GCM/CCM/SIV/GCM-SIV/EAX/OCB/XTS/CTS/密钥包装/GMAC/CMAC/CBC-HMAC及TLS/DTLS/QUIC记录层
  等所有调用方自动受益，输出与软件路径逐字节一致。
- 运行时通过CPUID检测AES-NI/SSSE3/SSE2并检查OSXSAVE/XGETBV的XMM状态（GCC/Clang使用函数级
  `target("aes,ssse3")`属性，MSVC使用intrinsics；无需全局 `-maes`，默认编译一般x86/x86-64、32位
  与MSVC均可编译）；CPU不支持或非x86平台自动回退原有纯软件实现。ARM/aarch64、RISC-V、MIPS、
  WASM、嵌入式等平台仅编译纯软件路径，即使宏为1也不包含或依赖x86 intrinsics；32位MSVC在
  未启用SSE2代码生成时同样回退纯软件。
- `haes_key_t` 结构与ABI不变（`rd_key`仍为大端字表示的软件密钥调度，硬件路径加载轮密钥时
  在寄存器中转换字节序），软件回退与硬件路径的密钥调度逐字节相同，公共API与符号表无变化。
- 内部测试构建定义 `HCRYPTO_ENABLE_INTERNAL_TEST_API=1`（默认 `0`，不进入公共符号表）时，
  提供 `haes_aesni_test_get_state()`/`haes_aesni_test_reset_counts()`/`haes_aesni_test_set_path()`
  查询编译/CPU状态与硬件/软件路径计数，并可强制选择自动/软件/硬件路径；单元测试目标为
  `haes_aesni_test`。
- 性能（x86-64 AES-NI宿主，AES-128-CTR，MinSizeRel）实测硬件路径约630 MB/s、强制软件约240 MB/s，
  约2.6倍加速；实际比例依CPU与编译器优化选项而异，基准仅报告不作为正确性断言。GCM的GHASH仍由
  纯软件实现，未引入性能退化；安全边界与常量时间实现协调，软件回退始终可用。

- [haes.h](haes.h)
- [haes.c](haes.c)
- [hccm.h](hccm.h)
- [hccm.c](hccm.c)

### ASCON-AEAD128

支持NIST SP 800-232 ASCON-AEAD128，密钥、nonce与标签均为16字节。
同时提供ASCON-HASH256（一次性与增量接口，输出32字节）。

- [hascon.h](hascon.h)
- [hascon.c](hascon.c)

### DES / 3DES

- [hdes.h](hdes.h)
- [hdes.c](hdes.c)
- [hdesx.h](hdesx.h)
- [hdesx.c](hdesx.c)
- [hdes3_wrap.h](hdes3_wrap.h)
- [hdes3_wrap.c](hdes3_wrap.c)

支持 DES、3DES-EDE3-CBC与DESX-CBC/ECB。

hdes3_wrap提供RFC 3217 3DES密钥封装，使用DES-EDE3-CBC、随机IV与SHA-1完整性校验。

### Blowfish

- [hblowfish.h](hblowfish.h)
- [hblowfish.c](hblowfish.c)

支持32~448位密钥的ECB/CBC。

### CAST5

- [hcast5.h](hcast5.h)
- [hcast5.c](hcast5.c)

支持40~128位密钥的ECB/CBC。

### IDEA

- [hidea.h](hidea.h)
- [hidea.c](hidea.c)

支持128位密钥的ECB/CBC。

### RC5

- [hrc5.h](hrc5.h)
- [hrc5.c](hrc5.c)

支持RC5-32/12的可变长度密钥ECB/CBC。

### SEED

- [hseed.h](hseed.h)
- [hseed.c](hseed.c)

支持128位密钥的ECB/CBC。

### SM4

- [hsm4.h](hsm4.h)
- [hsm4.c](hsm4.c)

### ARIA

支持128/192/256位密钥的ECB/CBC/CTR/CFB/OFB，以及GCM/CCM。

- [haria.h](haria.h)
- [haria.c](haria.c)

### Camellia

支持128/192/256位密钥的ECB/CBC/CTR/CFB/OFB，以及GCM。

- [hcamellia.h](hcamellia.h)
- [hcamellia.c](hcamellia.c)

### RC2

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

- [hmd4.h](hmd4.h)
- [hmd4.c](hmd4.c)

## MD5

- [hmd5.h](hmd5.h)
- [hmd5.c](hmd5.c)

## MD5-SHA1

- [hmd5sha1.h](hmd5sha1.h)
- [hmd5sha1.c](hmd5sha1.c)

## MD2

RFC 1319 MD2消息摘要。

- [hmd2.h](hmd2.h)
- [hmd2.c](hmd2.c)

## MDC2

ISO 10118-2 MDC2，按OpenSSL legacy语义使用DES构造，支持`pad_type=1/2`。

- [hmdc2.h](hmdc2.h)
- [hmdc2.c](hmdc2.c)

## Whirlpool

ISO 10118-3 Whirlpool 512-bit消息摘要。

- [hwhirlpool.h](hwhirlpool.h)
- [hwhirlpool.c](hwhirlpool.c)

## SHA-1 / SHA-2 / SHA-3 / SHAKE

- [hsha.h](hsha.h)
- [hsha.c](hsha.c)

## BLAKE2

支持BLAKE2b/BLAKE2s（RFC 7693）及带密钥模式，密钥长度分别不超过64/32字节。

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

- [hripemd160.h](hripemd160.h)
- [hripemd160.c](hripemd160.c)

## SM3

- [hsm3.h](hsm3.h)
- [hsm3.c](hsm3.c)

# 消息认证码

## HMAC

基于哈希运算的消息认证码，支持MD4/MD5/SHA-1/SHA-2（含SHA-512/224、SHA-512/256）/SHA-3/SM3/RIPEMD-160。

注意：仅仅实现了本组件支持的消息摘要算法的HMAC算法。

- [hhmac.h](hhmac.h)
- [hhmac.c](hhmac.c)

# 密钥派生函数

## HKDF

RFC 5869，支持Extract、Expand与一次性计算，摘要为SHA-256/SHA-384/SHA-512。

- [hkdf.h](hkdf.h)
- [hkdf.c](hkdf.c)

## TLS PRF

TLS1.0/1.1 PRF（P_MD5 xor P_SHA1）与TLS1.2 PRF（P_SHA256/P_SHA384），支持label与seed分段及任意输出长度（上限检查）。

TLS1.3 KDF提供HKDF-Extract与HKDF-Expand-Label（`tls13 `前缀、length字段、label/context），支持SHA-256/SHA-384及最大255*HashLen输出。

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

ANSI X9.42密钥派生，摘要为SHA-256/SHA-384/SHA-512，支持partyUInfo、partyVInfo、suppPubInfo、suppPrivInfo与预编码OtherInfo。

- [hx942kdf.h](hx942kdf.h)
- [hx942kdf.c](hx942kdf.c)

## PBKDF1

PKCS#5 PBKDF1，摘要为MD5/SHA-1。

- [hpbkdf1.h](hpbkdf1.h)
- [hpbkdf1.c](hpbkdf1.c)

## PBKDF2

RFC 8018 PBKDF2，PRF为HMAC-SHA1/SHA224/SHA256/SHA384/SHA512/SHA3-224/SHA3-256/SHA3-384/SHA3-512，对迭代次数、盐长度与输出长度设有上限。

- [hpbkdf2.h](hpbkdf2.h)
- [hpbkdf2.c](hpbkdf2.c)

## scrypt

RFC 7914 scrypt，支持N/r/p参数，要求N为大于1的2的幂，并对内存用量设有上限。

- [hscrypt.h](hscrypt.h)
- [hscrypt.c](hscrypt.c)

## Argon2

RFC 9106 Argon2d/Argon2i/Argon2id，支持memory/time/parallelism、salt、secret与关联数据，并对内存、迭代次数与并行度设有上限。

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

SP 800-90A HMAC-DRBG派生接口，支持SHA-1/SHA-224/SHA-256/SHA-384/SHA-512。

- [hhmacdrbg_kdf.h](hhmacdrbg_kdf.h)
- [hhmacdrbg_kdf.c](hhmacdrbg_kdf.c)

## CTR-DRBG

SP 800-90A CTR-DRBG，支持AES-128/192/256、可选派生函数、重播种与附加输入。

- [hctrdrbg.h](hctrdrbg.h)
- [hctrdrbg.c](hctrdrbg.c)

## Hash-DRBG

SP 800-90A Hash-DRBG，支持SHA-1/SHA-224/SHA-256/SHA-384/SHA-512、重播种与附加输入。

- [hhashdrbg.h](hhashdrbg.h)
- [hhashdrbg.c](hhashdrbg.c)

## HMAC-DRBG

SP 800-90A HMAC-DRBG，支持SHA-1/SHA-224/SHA-256/SHA-384/SHA-512、重播种与附加输入。

- [hhmacdrbg.h](hhmacdrbg.h)
- [hhmacdrbg.c](hhmacdrbg.c)

## POLY1305

- [hpoly1305.h](hpoly1305.h)
- [hpoly1305.c](hpoly1305.c)

## CMAC

AES-CMAC（RFC 4493），支持AES-128/192/256；DES3-CMAC使用24字节密钥的DES-EDE3。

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

支持 X25519、X448 与 P-256/P-384/P-521 KEM，HKDF-SHA256/384/512，AES-128/256-GCM、
ChaCha20-Poly1305 与 Export-Only AEAD，以及 base/psk/auth/auth_psk 模式。

工具接口：`hhpke_suite_t`/`HHPKE_SUITE_DEFAULT` 表示 KEM/KDF/AEAD 套件；
`hhpke_suite_from_ids`、`hhpke_suite_is_valid`、`hhpke_suite_from_string`、`hhpke_suite_to_string`
使用 OpenSSL HPKE 风格名称（如 `X25519,hkdf-sha256,aes-128-gcm`，组件名称见 `HHPKE_KEM_NAME_*`/
`HHPKE_KDF_NAME_*`/`HHPKE_AEAD_NAME_*`，解析大小写不敏感并接受十进制/十六进制数值同义词）；
`hhpke_kem_name`/`hhpke_kdf_name`/`hhpke_aead_name` 及对应 `*_from_name` 查询/解析组件；
`hhpke_mode_is_supported` 查询模式支持；`hhpke_get_suite`/`hhpke_get_suite_ex` 从上下文获取套件；
`hhpke_kem_public_key_length`/`hhpke_kdf_output_length`/`hhpke_aead_key_length`/`hhpke_aead_nonce_length`/
`hhpke_aead_tag_length` 与 `hhpke_suite_*_size` 查询公钥、封装、私钥、共享密钥与 AEAD 长度。
非法参数/未知套件/缓冲区不足均安全失败。

- [hhpke.h](hhpke.h)
- [hhpke.c](hhpke.c)

## ML-KEM

支持 ML-KEM-512/768/1024（FIPS 203）。

- [hmlkem.h](hmlkem.h)
- [hmlkem.c](hmlkem.c)
- [hmlkem](hmlkem)

## FrodoKEM

支持 FrodoKEM-640/976/1344 的 AES 与 SHAKE 共 6 个标准参数集（Standard FrodoKEM），
包含标准中的对称盐（salt）与隐式拒绝。提供随机/确定性密钥生成、封装与解封装接口；
确定性接口的随机种子分别为 `s||seedSE||z` 与 `mu||salt`。
所有标准长度的公钥/密文编码均合法，篡改密文解封装按标准返回不同共享密钥。

- [hfrodokem.h](hfrodokem.h)
- [hfrodokem.c](hfrodokem.c)

## Streamlined NTRU Prime

支持 Streamlined NTRU Prime 的 sntrup761 与 sntrup857 两个标准参数集，
包含标准的多项式编码、哈希确认与隐式拒绝。提供随机/确定性密钥生成、封装与解封装接口；
确定性接口的随机种子为 48 字节 AES-256 CTR-DRBG 种子（无派生函数），与 NIST KAT 随机流一致。
篡改密文解封装按标准返回不同共享密钥。

- [hsntrup.h](hsntrup.h)
- [hsntrup.c](hsntrup.c)

## 混合KEM

按 OpenSSL `mlx_kmgmt.c` 的组合方式实现，公钥、私钥、密文与共享密钥均按分量拼接。
X25519 混合组复用 `hx25519` 与 `hmlkem512/768`，`X25519MLKEM768` 与 `MLKEM512X25519`
的 ML-KEM 分量均在前（后者按标准命名顺序为 ML-KEM-512 || X25519）。

支持：

- `SecP256r1MLKEM512`
- `SecP256r1MLKEM768`
- `SecP384r1MLKEM1024`
- `MLKEM1024X448`（旧名 `X448MLKEM1024` 兼容）
- `curveSM2MLKEM768`
- `X25519MLKEM768`
- `MLKEM512X25519`

`hmlxkem_algorithm_name` 返回主名称（`MLKEM1024X448`），`hmlxkem_algorithm_from_name` 严格按名称解析并接受旧别名
`X448MLKEM1024`；枚举别名 `HMLXKEM_MLKEM1024_X448` 与 `HMLXKEM_X448_MLKEM1024` 同值，
`HMLXKEM_MLKEM1024_X448_*` 常量与旧常量同值。非法指针、大小写不匹配或未知名称返回失败。

- [hmlxkem.h](hmlxkem.h)
- [hmlxkem.c](hmlxkem.c)

# 常量时间与侧信道加固

密钥相关运算提供纯可移植 C（不依赖 x86/AES-NI 等平台专用指令）的常量时间/统一执行路径加固，
并可通过编译期宏按总开关或算法独立开关启用/禁用，外部 `-D` 覆盖即可生效：

| 宏 | 默认值 | 覆盖范围 |
|---|---|---|
| `HCRYPTO_CONSTANT_TIME` | `1` | 总开关；X448 阶梯、`hgf2m` 乘法/约减等跟随该开关 |
| `HECDSA_CONSTANT_TIME` | `HCRYPTO_CONSTANT_TIME` | prime 域 ECDSA（112/128/160/192/224/239/256/320/384/512/521 位）秘密标量乘与签名秘密模运算 |
| `HECDSA_BIN_CONSTANT_TIME` | `HECDSA_CONSTANT_TIME` | 二进制域 ECDSA 标量乘/点选择、标量模运算与 `hgf2m` 乘法/约减 |
| `HSM2_CONSTANT_TIME` | `HCRYPTO_CONSTANT_TIME` | SM2 秘密标量乘（签名/密钥派生/ECDH/加解密）与签名秘密模运算 |
| `HEDDSA_CONSTANT_TIME` | `HCRYPTO_CONSTANT_TIME` | Ed448 标量乘、标量模运算与标量约减；Ed25519/X25519 本身已为固定轮次分支无关实现 |
| `HGOST_CONSTANT_TIME` | `HCRYPTO_CONSTANT_TIME` | GOST R 34.10-2012 ECC 标量乘、点加/倍点选择、模运算与模逆 |
| `HRSA_BLINDING` | `1` | RSA 私钥运算纯软件盲化（语义保持不变，见 [hrsa/ReadMe.md](hrsa/ReadMe.md)） |

约定与实现要点：

- `HCRYPTO_CONSTANT_TIME=0` 或单独算法宏置 `0` 时回退原有可变时间兼容/性能路径，功能输出不变。
  例如可分别使用 `-DHCRYPTO_CONSTANT_TIME=0`、`-DHECDSA_CONSTANT_TIME=0`、`-DHSM2_CONSTANT_TIME=0` 等；
  CMake 构建可传入 `-DCMAKE_C_FLAGS=-DHCRYPTO_CONSTANT_TIME=0`（同时设置 `CMAKE_CXX_FLAGS` 保持一致）。
- prime 域 ECDSA/SM2 使用内部 Montgomery 素域运算、固定位宽 double-and-add-always 与分支无关掩码选择
  （`hconstanttime.h`/`hconstanttime_ecc.h`）；签名中秘密标量模乘与模逆改用固定指数模幂的常量时间实现；
  标量比较/判零/模加/模减改为全字宽分支无关实现；临时点、标量、模逆与 Montgomery 上下文在成功/失败
  路径清零。ECDH/ECDH KEM/密钥派生/签名/加密解密的秘密点乘均走该路径，验签等公开数据路径不改变算法。
- Ed448 使用扩展 Edwards 坐标统一加法公式的固定 448 位分支无关标量乘与 Montgomery 模域运算，
  标量加/乘/哈希到标量约减使用固定位宽分支无关实现；GOST ECC、X448 采用相同的固定轮次/分支无关掩码
  方法与临时数据清零；二进制域 ECDSA 标量乘改为固定位宽 always-add 与点选择掩码，标量约减/模加/模逆
  分支无关。所有实现不引入堆、VLA、alloca 或 `__int128` 依赖，覆盖 MSVC/32 位及非 x86 平台。
- 内部测试构建可定义 `HCRYPTO_ENABLE_INTERNAL_TEST_API=1`（默认 `0`，不进入公共 API/符号表），
  通过 `hcrypto_constant_time_test_get_state()` 查询当前编译开关与秘密标量乘/模乘/模逆实际路径计数，
  用于验证宏开关没有被忽略或静默失效；单元测试目标为 `hcrypto_constant_time_test`。

性能取舍与残余风险：

- 安全优先的默认实现较原可变时间路径明显更慢：实测 prime 域 P-256 单次公钥派生约 10.6 ms
  （关闭宏约 0.8 ms，约 13 倍差距）；SM2/Ed448/X448/GOST 有相近量级开销，二进制域约 1.3~2 倍；
  验签等公开路径基本不变。对性能敏感的产品可按算法关闭对应宏，或仅对不需要秘密运算的模块关闭总开关。
- 残余风险：FFDHE（hdh）与 DSA（hdsa）使用的固定宽度大数模幂仍为可变时间/指数分支实现；
  二进制域曲线的 `hgf2m_inv` 仍使用多项式扩展算法且仿射点加保留极少数秘密相关分支；
  Ed448 公钥编解码/验签公开路径仍使用原 `huint896` 除法；prime 域验签仍为原有公开路径可变时间实现，
  签名随机数拒绝采样（概率极低）的重试次数仍可能泄露被丢弃随机数的接受事件。纯可移植 C 无法防御
  编译器/微架构级功耗、电磁或缓存侧信道，也未使用平台汇编；对相关场景需结合硬件/操作系统隔离。
- API/ABI 无变化，未新增公共符号；仅新增内部头文件与内部测试钩子（默认关闭）。

# 数字签名

## 证书

- [hx509.h](hx509.h)
- [hx509.c](hx509.c)
- [hx509](hx509)

hx509 另提供 RFC 3779 `IPAddrBlocks`/`ASIdentifiers` 扩展解析公共 API（`hx509_addr.h`：
`hx509_ip_addr_blocks_*`、`hx509_as_identifiers_*`、`hx509_certificate_ip_addr_blocks_get`、
`hx509_certificate_as_identifiers_get`），支持 AFI/Safi 查询、inherit、规范化子集判断与严格 DER 校验。

`hx509_tbs_sign` 用于 RSA/ECDSA/EdDSA/SM2/DSA/PQ 等无状态签名算法。HSS/LMS 为有状态
签名算法，必须使用 `hx509_tbs_sign_stateful`：该接口直接使用调用方可写的 HSS 私钥，
签名成功后由 `hhss_sign` 推进并写回底层叶序号（q）；旧接口对 HSS/LMS 返回失败，
避免静默复用叶节点。

## ECDSA

注意：本组件只实现了某些常用位数的版本(如256位)，本组件需要哈希运算的结果作为输入值，不包含哈希过程。

prime域曲线支持112/128/160/192/224/239/256/320/384/512/521位，包含legacy曲线(brainpoolP160r1/brainpoolP192r1/brainpoolP224r1/brainpoolP320r1与secp192r1/prime192v1等)。

二进制域曲线支持sect113r1/sect113r2/sect131r1/sect131r2/sect163k1/sect163r1/sect233k1/sect233r1/sect283k1/sect283r1/sect409k1/sect409r1/sect571k1/sect571r1，以及c2pnb163v1/c2pnb163v2/c2pnb163v3/c2pnb176v1/c2tnb191v1/c2tnb191v2/c2tnb191v3/c2pnb208w1/c2tnb239v1/c2tnb239v2/c2tnb239v3/c2pnb272w1/c2pnb304w1/c2tnb359v1/c2pnb368w1/c2tnb431r1，提供密钥生成、公钥压缩/解压、ECDH与ECDSA。

- [hecdsa.h](hecdsa.h)
- [hecdsa.c](hecdsa.c)
- [hecdsa](hecdsa)

## SM2

支持签名/验签、ECDH与公钥加密。加密密文采用DER编码的`SM2_Ciphertext`（C1x/C1y/C3/C2），
密钥派生使用SM3计数器KDF。

- [hsm2.h](hsm2.h)
- [hsm2.c](hsm2.c)
- [hsm2](hsm2)

## EdDSA

- [heddsa.h](heddsa.h)
- [heddsa.c](heddsa.c)
- [heddsa](heddsa)

当前支持 Ed25519 与 Ed448，并提供RFC 8032的Ed25519ctx、Ed25519ph与Ed448ph接口（ph变体在内部完成消息预哈希）。

## ECDH KEM

支持NIST P-256/P-384/P-521的DHKEM接口。公钥与密文均为SEC1未压缩编码，
共享密钥为ECDH结果的X坐标；解封装校验密文点合法性。

- [hecdh.h](hecdh.h)
- [hecdh.c](hecdh.c)

## X25519

- [hx25519.h](hx25519.h)
- [hx25519.c](hx25519.c)

当前支持 X25519 ECDHE 与 X25519 KEM(密文为临时公钥，共享密钥为原始X25519结果)。

## X448

- [hx448.h](hx448.h)
- [hx448.c](hx448.c)

当前支持 X448 ECDHE 与 X448 KEM(密文为临时公钥，共享密钥为原始X448结果)。

## PKCS#12 / 加密私钥

- [hpkcs12.h](hpkcs12.h)
- [hpkcs12.c](hpkcs12.c)

支持 PKCS#8 EncryptedPrivateKeyInfo（PBES2 + PBKDF2 + AES-CBC）与 PKCS#12 PFX（keyBag、pkcs8ShroudedKeyBag、certBag、
secretBag、嵌套safeContentsBag）。

`hpkcs12_kdf` 提供 RFC 7292 Appendix B.2 的 PKCS#12 KDF，摘要支持 SHA-1/SHA-256，可用于密钥、IV 与 MAC 派生（id=1/2/3）。

顶层PFX版本必须为RFC 7292规定的3；非3版本解析失败，`hpkcs12_parse_ex` 返回
`HPKCS12_PARSE_STATUS_UNSUPPORTED_VERSION`（新增枚举值）。

PFX 存在 MAC 时进行校验；id-PBMAC1 支持 PBKDF2（PRF 为 HMAC-SHA1/SHA2/SHA3）与 HMAC-SHA1/SHA2/SHA3 的常见组合，其他 KDF/MAC OID 通过 `hpkcs12_parse_ex` 返回 `HPKCS12_PARSE_STATUS_UNSUPPORTED_PBMAC1`。证书数量超过 `HPKCS12_MAX_CERTIFICATES` 时解析失败。
多keyBag/shroudedKeyBag覆盖旧私钥前清零并释放旧缓冲区；PEM私钥写出成功或失败（含回调失败）后清零栈上DER与私钥临时缓冲。

secretBag 支持 Java keytool 对称密钥表示：secretType 为 `pkcs8ShroudedKeyBag`（1.2.840.113549.1.12.10.1.2），
`secretValue` 为 `[0] EXPLICIT OCTET STRING`，内容为 EncryptedPrivateKeyInfo；按口令解密为 PKCS#8 PrivateKeyInfo 后
提取算法 OID 与 AES 对称密钥字节（支持 id-aes 及 AES-128/192/256 ECB/CBC/GCM/CCM OID），结果位于
`hpkcs12_result_t` 末尾追加的 `secret_bags`/`secret_bag_count` 中（`type_oid`、`secret_value`、`key_der`、
`key_algorithm_oid`、`key_value`），失败/释放时清零秘密值。未知 secretType/编码返回
`HPKCS12_PARSE_STATUS_UNSUPPORTED_SECRET_BAG`，secretBag 数量超过 `HPKCS12_MAX_SECRET_BAGS` 返回
`HPKCS12_PARSE_STATUS_TOO_MANY_SECRET_BAGS` 并清理结果。

`hpkcs12_parse_selective` 通过 `HPKCS12_PARSE_ITEM_KEY` / `HPKCS12_PARSE_ITEM_CERTIFICATES` /
`HPKCS12_PARSE_ITEM_SECRET_BAGS` 选择解析内容；未选择项目不输出/不解密但仍校验结构；`hpkcs12_parse`/
`hpkcs12_parse_ex` 等价于解析全部项目。ABI 变化：`hpkcs12_result_t` 末尾追加 secretBag 字段，`hpkcs12_parse_status_t`
追加 `HPKCS12_PARSE_STATUS_TOO_MANY_SECRET_BAGS=5`、`HPKCS12_PARSE_STATUS_UNSUPPORTED_SECRET_BAG=6`，新增
`hpkcs12_parse_selective`。

## DSA

支持DSA签名/验签与参数生成，参数生成覆盖1024/160、2048/224、2048/256与3072/256，
并校验p/q素数性、q|p-1与g阶。

- [hdsa.h](hdsa.h)
- [hdsa.c](hdsa.c)
- [hdsa](hdsa)

## ML-DSA

支持 ML-DSA-44/65/87（FIPS 204），支持消息签名、上下文、external-mu 与确定性种子/随机数接口。
`hmldsa{44,65,87}_mu` 按 `mu = SHAKE256(tr || 0x00 || len(ctx) || ctx || message, 64)`
计算外部 mu，`_sign_mu`/`_verify_mu` 直接使用该值签名/验签。
同时提供 HashML-DSA 预哈希接口 `hmldsa{44,65,87}_prehash_sign`/`_prehash_sign_derand`/`_prehash_verify`，
支持 SHA-224/256/384/512、SHA-512/224、SHA-512/256、SHA3-224/256/384/512 与 SHAKE128/256，
按 `M' = 0x01 || len(ctx) || ctx || DER(OID) || PH(M)`（FIPS 204 Algorithm 4/5）构造消息代表。

- [hmldsa.h](hmldsa.h)
- [hmldsa.c](hmldsa.c)
- [hmldsa](hmldsa)

## SLH-DSA

支持 SLH-DSA 全部 12 个参数集（FIPS 205）：SHA2/SHAKE 的 128s/128f、192s/192f、256s/256f。
每个参数集提供随机/确定性密钥生成、随机/确定性签名与验签接口，并提供支持非空上下文的
`_sign_ctx`/`_sign_ctx_derand`/`_verify_ctx` 变体（`M' = 0x00 || len(ctx) || ctx || M`，`len(ctx) ≤ 255`）。

- [hslhdsa.h](hslhdsa.h)
- [hslhdsa.c](hslhdsa.c)
- [hslhdsa](hslhdsa)

## LMS/HSS

支持 LMS 单层签名与 HSS 多层签名（RFC 8554）。参数集覆盖 SHA-256 与 SHAKE-256 的
M32/M24、H5/H10/H15/H20/H25，LM-OTS 支持 W1/W2/W4/W8。

LMS/HSS 为有状态签名算法，同一私钥叶节点只能使用一次；签名成功后私钥中的叶序号会递增，
叶节点耗尽后签名返回失败。通过 hx509 签名时必须使用 `hx509_tbs_sign_stateful` 并持久化
更新后的私钥；`hx509_tbs_sign` 对 HSS/LMS 返回失败。

- [hlms.h](hlms.h)
- [hlms.c](hlms.c)

## XMSS

支持 RFC 8391 的 12 个标准参数集（SHA2/SHAKE，n=256/512 位，h=10/16/20），
公钥/私钥包含标准 OID，签名格式为 `idx || r || WOTS+签名 || 认证路径`。

XMSS 为有状态签名算法，同一私钥叶节点只能使用一次；签名成功后私钥中的叶序号会递增，
叶节点耗尽后签名返回失败。

- [hxmss.h](hxmss.h)
- [hxmss.c](hxmss.c)

## Falcon

支持 Falcon-512 与 Falcon-1024 参数集（Falcon 标准参考实现，纯软件整数浮点仿真），
提供随机/确定性密钥生成、随机/确定性签名与验签接口。公钥/私钥采用标准编码，
签名采用标准压缩格式（头部 `0x30+logn` || 40 字节 nonce || 压缩签名值）。
确定性接口的随机种子分别为 48 字节 SHAKE256 种子与 `nonce||48字节种子`，
与标准参考实现/NIST KAT 随机流一致。失败时清零输出，核心接口使用固定栈工作区
（Falcon-1024 签名峰值栈约 84 KiB，GCC -O2 测量）。

- [hfalcon.h](hfalcon.h)
- [hfalcon.c](hfalcon.c)
- [hfalcon](hfalcon)

# 不对称加密

## RSA

**说明：纯软件实现，性能有限。**

- [hrsa.h](hrsa.h)
- [hrsa.c](hrsa.c)
- [hrsa](hrsa)

支持 PKCS#1 v1.5、PSS与OAEP填充，以及RSASVE（SP 800-56B Rev 2 7.2.1，无填充RSA-KEM）。
RSA 私钥运算默认启用纯软件盲化，并支持通过编译期宏 `HRSA_BLINDING`（默认 `1`，`-DHRSA_BLINDING=0` 禁用）
在安全加固与性能回退之间切换，详见 [hrsa/ReadMe.md](hrsa/ReadMe.md)。

- [hpss.h](hrsa/hpss.h)
- [hpss.c](hrsa/hpss.c)
- [hoaep.h](hrsa/hoaep.h)
- [hoaep.c](hrsa/hoaep.c)
- [hrsa_kem.h](hrsa/hrsa_kem.h)
- [hrsa_kem.c](hrsa/hrsa_kem.c)

## DH

支持RFC 7919 ffdhe2048/ffdhe3072/ffdhe4096/ffdhe6144/ffdhe8192组与自定义p/g参数，
提供密钥对生成、公钥计算与共享密钥派生，支持对端公钥范围检查与子群检查。
另支持生成1024/2048/3072/4096位的FIPS 186风格参数（p=k*q+1，g为q阶子群生成元），
并校验p素数性、g范围与子群性质。

- [hdh.h](hdh.h)
- [hdh.c](hdh.c)

# 随机数生成

## RNG

-  [hrng.h](hrng.h)
- [hrng.c](hrng.c)
- [hrng](hrng)

