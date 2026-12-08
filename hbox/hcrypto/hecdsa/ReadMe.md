# 说明

本目录实现部分 `ECDSA` 算法功能。

主要支持：

- 密钥生成
- 私钥推导公钥
- 签名/验签
- ECDH

注意：

- 公钥为压缩公钥，格式为 `0x02/0x03 || x`。
- 支持 224、256、384、521 位曲线。

# 曲线

## 224位

- `secp224r1`

文件：

- [hecdsa224.h](hecdsa224.h)
- [hecdsa224.c](hecdsa224.c)
- [hecdsa224_curve_secp224r1.h](hecdsa224_curve_secp224r1.h)
- [hecdsa224_curve_secp224r1.c](hecdsa224_curve_secp224r1.c)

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
