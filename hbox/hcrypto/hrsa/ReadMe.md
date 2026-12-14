# 说明

**说明：纯软件实现，性能有限。**

本目录实现部分 `RSA` 算法功能。

主要支持以下功能：

- 公钥加密 / 私钥解密
- 私钥签名 / 公钥验签
- PKCS#1 v1.5、PSS与OAEP填充
- RSASVE（SP 800-56B Rev 2 7.2.1，无填充RSA-KEM）
- CRT 私钥运算（按模数位数动态分配大数容量）

本目录仅支持以下位数的 `RSA` 算法（高位数可兼容低位数的版本，如 4096 位版本可兼容 4096 位以下的版本）：

- 1024
- 2048
- 3072
- 4096

## RSA CRT 动态上下文

RSA CRT 运算使用 `huintdynamic` 动态大数，上下文由用户缓冲区提供（内部无堆分配），按 RSA 模数位数分配 20 个动态大数块（16 个 scratch 与 4 个 state），默认接口按 4096 位 RSA 容量工作。调用方可使用 `hrsa_crt_context_size_for_bits/init_for_bits/create_for_bits` 按任意模数位数创建上下文；固定 `hrsa1024..4096_encipher_crt` 保持原签名，上下文位数不足时返回 `false`。`hrsa_crt_encipher` 提供通用字节接口，可直接传入 p、q、dp、dq、qinv 与输入数据完成 CRT 私钥运算。上下文反初始化/销毁时会清零敏感中间数据。
