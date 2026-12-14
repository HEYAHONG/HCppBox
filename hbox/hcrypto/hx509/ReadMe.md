# 说明

本组件实现 X.509 证书签名验证、证书路径验证、证书策略树、吊销检查、主机名校验、证书 TBS 签名、名称约束、CRL 与 OCSP。

支持 RSA、RSA-PSS、ECDSA、Ed25519、Ed448、DSA、SM2。

## 动态 RSA/PSS

RSA 证书验签、公钥验签、CRL 验签以及 TBS 签名使用 `hrsa_` 动态接口与 `huintdynamic`，
不再受 512 字节/4096 位固定上限限制，可按模数实际字节数支持任意位宽（含 6144/8192 位）。
SPKI 中的模数/指数会去除前导 0 后按实际长度解析；签名私钥字段长度按模数实际字节数动态校验，
CRT 字段 p/q/dp/dq/qinv 完整时走动态 CRT，否则走普通私钥运算。

RSA-PSS 使用动态 PSS 接口（`hpss_dynamic_*`，上下文按 key_bytes 初始化，emBits=key_bits-1），
支持 SHA1/SHA224/SHA256/SHA384/SHA512、独立 MGF1 摘要选择、显式/随机盐长度及带盐长校验的验签。
`hx509_pss_parameters_parse` 与现有 PSS 参数/默认值/盐长检查行为保持不变。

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
