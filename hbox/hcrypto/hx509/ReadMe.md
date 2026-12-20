# 说明

本组件实现 X.509 证书签名验证、证书路径验证、证书策略树、吊销检查、主机名校验、证书 TBS 签名、名称约束、CRL 与 OCSP。

支持 RSA、RSA-PSS、ECDSA（含 `c2pnb*`/`c2tnb*` 二进制域曲线）、Ed25519、Ed448、DSA、SM2。

NameConstraints/SAN扩展严格解析：重复、尾随、畸形或空值扩展拒绝验证；URI/email/DNS IA5String
中嵌入NUL拒绝匹配；BasicConstraints `pathLenConstraint` 范围为0..255，超出范围拒绝；
OCSP响应要求 `nextUpdate >= thisUpdate`。

## 动态 RSA/PSS

RSA 证书验签、公钥验签、CRL 验签以及 TBS 签名使用 `hrsa_` 动态接口与 `huintdynamic`，
不再受 512 字节/4096 位固定上限限制，可按模数实际字节数支持任意位宽（含 6144/8192 位）。
SPKI 中的模数/指数会去除前导 0 后按实际长度解析；签名私钥字段长度按模数实际字节数动态校验，
CRT 字段 p/q/dp/dq/qinv 完整时走动态 CRT，否则走普通私钥运算。

RSA-PSS 使用动态 PSS 接口（`hpss_dynamic_*`，上下文按 key_bytes 初始化），
按模数真实位长 `modBits`（`hpss_dynamic_modulus_bits`）计算 RFC 8017 的
`emBits=modBits-1` 与 `emLen=ceil(emBits/8)`；当 `emLen<key_bytes`（如 2041 位模数）
签名时左侧补零到 key_bytes 后做 RSA 运算，验签时先要求 RSA 恢复数据的多余前导字节为 0。
支持 SHA1/SHA224/SHA256/SHA384/SHA512、独立 MGF1 摘要选择、显式/随机盐长度及带盐长校验的验签。
`hx509_tbs_sign` 保留 `pss_salt_length==0` 表示默认摘要长度的既有行为；需要显式空盐或指定盐长度时使用
`hx509_tbs_sign_pss_ex`（`salt_length=0` 表示空盐，`salt==NULL` 时使用随机盐，非 NULL 时使用确定性盐）。
`hx509_pss_parameters_parse` 按 DER 校验 PSS 参数：拒绝尾部数据、重复或乱序字段、显式编码默认值
（SHA1 摘要/MGF1、saltLength=20、trailerField=1）、负数/非最小编码整数及非 NULL 的摘要参数；
签名验证要求 RSA-PSS 参数存在，签名算法参数按算法校验且不允许尾随。证书 SPKI 中缺省 PSS 参数仍解析为默认值。

RSA 私钥字段（n/e/d/p/q/dp/dq/qinv）统一允许前导 0x00（跳过前导零后按有效值长度校验
不超过 key_bytes，保留真正超长值与全零非空字段拒绝）。RSA-PSS 与 PKCS#1 在 CRT 字段
（p/q/dp/dq/qinv）完整时允许不提供 d 签名，CRT 字段不完整时仍要求 d；CRT 签名前按
`hrsa_private_key_crt_is_ok` 规则校验（模数不小于 256 位、p/q 不超过半长、p*q==n）。
动态 PSS 上下文的内部 RSA/RSA-CRT 临时空间已纳入 `hpss_dynamic_context_size` 布局，
签名/验签过程不再为临时 RSA 对象分配堆内存。

## 头文件

- [hx509.h](hx509.h)：聚合入口
- [hx509_types.h](hx509_types.h)：基础类型与枚举
- [hx509_verify.h](hx509_verify.h)：验签
- [hx509_chain.h](hx509_chain.h)：证书链
- [hx509_policy.h](hx509_policy.h)：策略与扩展检查
- [hx509_ocsp.h](hx509_ocsp.h)：OCSP
- [hx509_hostname.h](hx509_hostname.h)：主机名校验
- [hx509_sign.h](hx509_sign.h)：证书 TBS 签名
- [hx509_path.h](hx509_path.h)：路径验证与策略树

## 实现文件

- [hx509.c](hx509.c)
- [hx509_chain.c](hx509_chain.c)
- [hx509_path.c](hx509_path.c)
- [hx509_policy.c](hx509_policy.c)
- [hx509_policy_tree.c](hx509_policy_tree.c)
- [hx509_hostname.c](hx509_hostname.c)
- [hx509_sign.c](hx509_sign.c)
- [hx509_ocsp.c](hx509_ocsp.c)
