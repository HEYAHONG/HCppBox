# 说明

本目录实现部分`ECDSA`算法。

# `ECDSA256`

位数为256位的`ECDSA`算法。

文件：

- [hecdsa256.h](hecdsa256.h)
- [hecdsa256.c](hecdsa256.c)

注意：

- 本组件的公钥是压缩公钥,大小为坐标值大小（32字节）+1字节，字节0表示用于表示y坐标的奇偶(0x02=偶，0x3=奇数),其余字节表示x坐标。




# 曲线

已提供：

- `hecdsa256_curve_secp256r1`
- `hecdsa256_curve_secp256k1`
- `hecdsa256_curve_brainpoolP256r1`

文件：

- [hecdsa256_secp256k1.h](hecdsa256_secp256k1.h)
- [hecdsa256_secp256k1.c](hecdsa256_secp256k1.c)
- [hecdsa256_brainpool256r1.h](hecdsa256_brainpool256r1.h)
- [hecdsa256_brainpool256r1.c](hecdsa256_brainpool256r1.c)

- `hecdsa224_curve_secp224r1`（224位）
- `hecdsa384_curve_secp384r1`（384位）
- `hecdsa521_curve_secp521r1`（521位）

文件：

- [hecdsa224.h](hecdsa224.h)
- [hecdsa224.c](hecdsa224.c)
- [hecdsa384.h](hecdsa384.h)
- [hecdsa384.c](hecdsa384.c)
- [hecdsa521.h](hecdsa521.h)
- [hecdsa521.c](hecdsa521.c)
