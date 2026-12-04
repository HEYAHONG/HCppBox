# 说明

本组件实现 X.509 证书签名验证、证书路径验证、证书策略树、吊销检查、主机名校验、证书 TBS 签名、名称约束、CRL 与 OCSP。

支持 RSA、RSA-PSS、ECDSA、Ed25519、Ed448、DSA、SM2。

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
