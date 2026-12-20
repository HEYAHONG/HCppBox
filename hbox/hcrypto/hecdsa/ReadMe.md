# 说明

本目录实现部分 `ECDSA` 算法功能。私钥标量乘与签名秘密模运算默认启用常量时间加固，
可通过编译期宏 `HECDSA_CONSTANT_TIME`/`HECDSA_BIN_CONSTANT_TIME` 控制（默认跟随
`HCRYPTO_CONSTANT_TIME=1`，禁用回退原可变时间路径），详见 [../ReadMe.md](../ReadMe.md)。

主要支持：

- 密钥生成
- 私钥推导公钥
- 签名/验签
- ECDH

注意：

- 公钥为压缩公钥，格式为 `0x02/0x03 || x`；二进制域曲线的压缩位为 `y/x` 的最低位。
- prime域支持 160、192、224、256、320、384、512、521 位曲线。
- 二进制域支持 `sect*` 与 `c2pnb*`/`c2tnb*` 曲线，域扩张次数为奇数或偶数。

# 曲线

## 160位

- `brainpoolP160r1`

文件：

- [hecdsa160.h](hecdsa160.h)
- [hecdsa160.c](hecdsa160.c)
- [hecdsa160_curve_brainpoolP160r1.h](hecdsa160_curve_brainpoolP160r1.h)
- [hecdsa160_curve_brainpoolP160r1.c](hecdsa160_curve_brainpoolP160r1.c)

## 192位

- `brainpoolP192r1`
- `secp192r1`（与 `prime192v1` 参数相同）

文件：

- [hecdsa192.h](hecdsa192.h)
- [hecdsa192.c](hecdsa192.c)
- [hecdsa192_curve_brainpoolP192r1.h](hecdsa192_curve_brainpoolP192r1.h)
- [hecdsa192_curve_brainpoolP192r1.c](hecdsa192_curve_brainpoolP192r1.c)
- [hecdsa192_curve_secp192r1.h](hecdsa192_curve_secp192r1.h)
- [hecdsa192_curve_secp192r1.c](hecdsa192_curve_secp192r1.c)
- [hecdsa192_curve_prime192v1.h](hecdsa192_curve_prime192v1.h)
- [hecdsa192_curve_prime192v1.c](hecdsa192_curve_prime192v1.c)

## 224位

- `secp224r1`
- `brainpoolP224r1`

文件：

- [hecdsa224.h](hecdsa224.h)
- [hecdsa224.c](hecdsa224.c)
- [hecdsa224_curve_secp224r1.h](hecdsa224_curve_secp224r1.h)
- [hecdsa224_curve_secp224r1.c](hecdsa224_curve_secp224r1.c)
- [hecdsa224_curve_brainpoolP224r1.h](hecdsa224_curve_brainpoolP224r1.h)
- [hecdsa224_curve_brainpoolP224r1.c](hecdsa224_curve_brainpoolP224r1.c)

## 256位

- `secp256r1`
- `secp256k1`
- `brainpoolP256r1`

文件：

- [hecdsa256.h](hecdsa256.h)
- [hecdsa256.c](hecdsa256.c)
- [hecdsa256_secp256k1.h](hecdsa256_secp256k1.h)
- [hecdsa256_secp256k1.c](hecdsa256_secp256k1.c)
- [hecdsa256_brainpool256r1.h](hecdsa256_brainpool256r1.h)
- [hecdsa256_brainpool256r1.c](hecdsa256_brainpool256r1.c)

## 320位

- `brainpoolP320r1`

文件：

- [hecdsa320.h](hecdsa320.h)
- [hecdsa320.c](hecdsa320.c)
- [hecdsa320_curve_brainpoolP320r1.h](hecdsa320_curve_brainpoolP320r1.h)
- [hecdsa320_curve_brainpoolP320r1.c](hecdsa320_curve_brainpoolP320r1.c)

## 384位

- `secp384r1`
- `brainpoolP384r1`

文件：

- [hecdsa384.h](hecdsa384.h)
- [hecdsa384.c](hecdsa384.c)
- [hecdsa384_curve_secp384r1.h](hecdsa384_curve_secp384r1.h)
- [hecdsa384_curve_secp384r1.c](hecdsa384_curve_secp384r1.c)
- [hecdsa384_curve_brainpoolP384r1.h](hecdsa384_curve_brainpoolP384r1.h)
- [hecdsa384_curve_brainpoolP384r1.c](hecdsa384_curve_brainpoolP384r1.c)

## 512位

- `brainpoolP512r1`

文件：

- [hecdsa512.h](hecdsa512.h)
- [hecdsa512.c](hecdsa512.c)
- [hecdsa512_curve_brainpoolP512r1.h](hecdsa512_curve_brainpoolP512r1.h)
- [hecdsa512_curve_brainpoolP512r1.c](hecdsa512_curve_brainpoolP512r1.c)

## 521位

- `secp521r1`

文件：

- [hecdsa521.h](hecdsa521.h)
- [hecdsa521.c](hecdsa521.c)
- [hecdsa521_curve_secp521r1.h](hecdsa521_curve_secp521r1.h)
- [hecdsa521_curve_secp521r1.c](hecdsa521_curve_secp521r1.c)

# 二进制域曲线

支持以下曲线：

- `sect113r1`
- `sect113r2`
- `sect131r1`
- `sect131r2`
- `sect163k1`
- `sect163r1`
- `sect233k1`
- `sect233r1`
- `sect283k1`
- `sect283r1`
- `sect409k1`
- `sect409r1`
- `sect571k1`
- `sect571r1`
- `c2pnb163v1`
- `c2pnb163v2`
- `c2pnb163v3`
- `c2pnb176v1`
- `c2tnb191v1`
- `c2tnb191v2`
- `c2tnb191v3`
- `c2pnb208w1`
- `c2tnb239v1`
- `c2tnb239v2`
- `c2tnb239v3`
- `c2pnb272w1`
- `c2pnb304w1`
- `c2tnb359v1`
- `c2pnb368w1`
- `c2tnb431r1`

文件：

- [hecdsa_bin.h](hecdsa_bin.h)
- [hecdsa_bin.c](hecdsa_bin.c)
- [hecdsa_bin_curve.c](hecdsa_bin_curve.c)

曲线参数取自 OpenSSL `crypto/ec/ec_curve.c`。`m` 为 8 的倍数时，约减多项式 `p` 使用 `bytes+1` 字节表示。
`hx509` 证书验签与 `hx509_tbs_sign` 支持上述 `c2pnb*`/`c2tnb*` 曲线 OID。
