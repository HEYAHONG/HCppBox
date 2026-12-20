# 说明

本目录实现 `SM2` 算法。

# `SM2`

私钥标量乘与签名秘密模运算默认启用常量时间加固，可通过编译期宏 `HSM2_CONSTANT_TIME`
控制（默认跟随 `HCRYPTO_CONSTANT_TIME=1`，禁用回退原可变时间路径），详见 [../ReadMe.md](../ReadMe.md)。

文件：

- [hsm2.h](hsm2.h)
- [hsm2.c](hsm2.c)

注意：

- 公钥采用未压缩格式，大小为坐标值大小（32字节）*2 + 1字节，字节0固定为`0x04`。
- 签名格式为 `r || s`，各32字节。
- 公钥加密密文为DER编码的`SM2_Ciphertext`：`SEQUENCE { C1x INTEGER, C1y INTEGER, C3 OCTET STRING, C2 OCTET STRING }`，密钥派生使用SM3计数器KDF。
