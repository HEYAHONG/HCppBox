# 说明

**说明：纯软件实现，性能有限。**

本目录实现部分 `RSA` 算法功能。

主要支持以下功能：

- 公钥加密 / 私钥解密
- 私钥签名 / 公钥验签
- PKCS#1 v1.5、PSS与OAEP填充
- RSASVE（SP 800-56B Rev 2 7.2.1，无填充RSA-KEM）
- CRT 私钥运算（按模数位数动态分配大数容量）

固定宽度接口仅支持以下位数的 `RSA` 算法（高位数可兼容低位数的版本，如 4096 位版本可兼容 4096 位以下的版本）：

- 1024
- 2048
- 3072
- 4096

上述位数列表仅对应固定 `hrsa1024..4096` 接口；动态 `hrsa_` 接口按模数实际位数支持更宽位宽
（如 6144/8192 位，默认策略上限 `HRSA_RSA_MAX_MODULUS_BITS=16384`），不受固定接口位数限制。

## RSA CRT 动态上下文

RSA CRT 运算使用 `huintdynamic` 动态大数，上下文由用户缓冲区提供（内部无堆分配），按 RSA 模数位数分配 20 个动态大数块（16 个 scratch 与 4 个 state），默认接口按 4096 位 RSA 容量工作。调用方可使用 `hrsa_crt_context_size_for_bits/init_for_bits/create_for_bits` 按任意模数位数创建上下文；`hrsa_crt_context_bits` 返回上下文模数位数（无效返回 0）；固定 `hrsa1024..4096_encipher_crt` 保持原签名，上下文位数不足时返回 `false`。`hrsa_crt_encipher` 提供通用字节接口，可直接传入 p、q、dp、dq、qinv 与输入数据完成 CRT 私钥运算；`hrsa_crt_encipher_huintdynamic` 提供直接接受动态大数操作数的接口，避免序列化大数到临时字节缓冲区。上下文反初始化/销毁时会清零敏感中间数据。

旧接口 `hrsa1024..4096_encipher_crt_legacy` 保留兼容签名，但内部忽略传入的旧上下文指针并按位数在堆上创建
CRT 上下文，属于兼容层；需要无堆运算时请改用 `hrsa_crt_context_init_for_bits` + `hrsa1024..4096_encipher_crt`
或调用方提供缓冲区的 `hrsa1024..4096_encipher_crt_legacy_with_scratch(scratch, scratch_size, ...)`。
`legacy_with_scratch` 的缓冲区大小/对齐要求与 `hrsa_crt_context_size_for_bits`/`hrsa_crt_context_alignment` 一致，
调用结束后清零上下文中的敏感数据。

## RSA 私钥盲化

全部 RSA 私钥运算路径默认启用纯软件盲化，覆盖固定/动态非 CRT（`hrsa1024..4096_encipher`、`hrsa_encipher`）
以及全部 CRT 入口（`hrsa1024..4096_encipher_crt`、`encipher_crt_legacy`、`encipher_crt_legacy_with_scratch`、
`hrsa_crt_encipher`、`hrsa_crt_encipher_huintdynamic`、`hrsa_encipher_crt`），以及基于这些原语的
PKCS#1 v1.5、PSS、OAEP 解密、RSASVE 解密和 TLS/X.509 私钥路径。盲化在底层原语统一实施，避免重复盲化或遗漏。

- 非 CRT 私钥运算：从 `hgetrandom` 生成随机 `r`（范围 `2 <= r < n` 且与 `n` 互素），计算
  `base = (data_block * r^{-1}) mod n`、`s = base^d mod n`、`t = r^d mod n`，最终
  `result = (s * t) mod n = data_block^d mod n`。`r^{-1}` 使用纯软件扩展欧几里得/二进制求逆，
  `r`、`r^{-1}`、`t` 与中间结果仅在本次运算中存在并清零。
- CRT 私钥运算：为 `p`、`q` 分量分别生成非零 32 位随机因子 `kp`、`kq`，使用
  `dp' = dp + kp*(p-1)`、`dq' = dq + kq*(q-1)` 进行指数盲化，结果与未盲化 CRT 运算等价。
- 随机源失败或随机值无法形成合法盲化因子时返回失败并清零敏感临时数据，不回退到未盲化运算；
  CRT 盲化要求 `p`、`q` 为大于 1 的有效素数分量（非法分量返回失败）。
- 所有临时大数与私钥相关缓冲在成功和失败路径清零（`hsecure_zero`/动态大数块清零），不新增堆、VLA 或
  `__int128` 依赖，适用于全部纯软件平台。

编译期开关宏定义在 `hrsa_keygen.h`：

| 宏 | 默认值 | 语义 |
|---|---|---|
| `HRSA_BLINDING` | `1` | `1` 启用上述盲化；`0` 禁用盲化，保留未盲化的兼容/性能回退路径 |

该宏可由外部通过 `-DHRSA_BLINDING=0` 覆盖。启用时所有公共 RSA 私钥入口均进行盲化运算，随机源失败时
安全失败；禁用时不访问盲化随机源，输出与启用时功能一致。性能取舍：非 CRT 私钥路径增加两次模幂与
盲化因子求逆（约 2 倍以上开销），CRT 私钥路径仅增加两个 32 位因子对应的指数长度（约 5%~10% 开销）；
对性能敏感且可接受未盲化风险的产品可在编译期关闭。固定宽度 `hrsaN.c` 中的盲化实现由 `hrsa1024.c`
模板生成，修改后需运行本目录 `update.sh` 同步。

## RSA 动态大数接口

`hrsa_dynamic.h` 提供按模数位数动态分配容量的 `hrsa_*` 接口，全部使用用户缓冲区、内部无堆分配：

- 大小与初始化：`hrsa_key_bytes(bits)` 返回密钥字节数；`hrsa_public_key_size/init`、`hrsa_private_key_size/init`、`hrsa_private_key_crt_size/init`、`hrsa_context_size/init` 获取缓冲区大小并在对齐缓冲区中初始化对象。
- 密钥读写与校验：`hrsa_*_load_*/store_*`（大端，参数顺序与固定接口一致）、`hrsa_*_is_ok`、`hrsa_public_key_load_from_asn1_public_key/private_key`、`hrsa_private_key_load_from_asn1_private_key`。字段有效宽度为 `hrsa_key_bytes(bits)`：`load`/`store` 的 `bytes_len` 不得超宽（`load` 仅在超出前缀全为 0 时按低 `key_bytes` 字节规范化，`store` 超宽不写入）；ASN.1 加载对非前导 0 的超宽整数字段返回 `false` 且不修改密钥。
- 运算：`hrsa_encipher`（私钥方向）、`hrsa_decipher`（公钥方向，拒绝输入≥n）、`hrsa_encipher_crt`（直接使用密钥动态大数字段与动态 CRT 上下文，无字节临时数组）。上下文与密钥位数须匹配（CRT 要求上下文位数不小于密钥位数）；对象无效、缓冲区不足、未对齐或位数不足时返回失败且不越界写。
- CRT 私钥校验：`hrsa_private_key_crt_is_ok` 要求位宽不小于 256 位、各字段非 0、`p`/`q` 实际位长不超过 `ceil(bits/2)` 且 `p*q==n`；校验只读取 `const` 密钥，不修改密钥对象（可用于只读/并发场景），不使用堆分配或可变长度数组。
- 密钥生成：`hrsa_keygen_context_size/init` 按 `bits` 在用户缓冲区初始化生成上下文（支持 `bits>=256` 且为 32 的整数倍，无堆分配）；`hrsa_keygen`（默认指数 65537）与 `hrsa_keygen_with_exponent` 生成公钥、私钥与 CRT 私钥（任意输出可为 NULL 但不能全为 NULL）。输出对象须由对应 `hrsa_*_init` 按相同位数初始化。生成素数 `p`、`q` 最高两位均为 1，`n=p*q` 恰为 `bits` 位并可被 `hrsa_key_bytes(bits)` 容纳；`d` 按 `e*d≡1 mod (p-1)(q-1)` 计算，并输出 `dp`、`dq`、`qinv`。随机数取自 `hgetrandom`，素数候选随机字节复用生成上下文块存储，无栈/堆/VLA 开销；随机数或生成失败时有界返回 `false`；调用结束后清零敏感上下文，再次生成需重新初始化。固定 `hrsa1024..4096_keygen_with_exponent` 同样拒绝小于 3 或偶数的公钥指数。
