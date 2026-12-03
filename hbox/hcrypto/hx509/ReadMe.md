# 说明

本组件实现 X.509 证书签名验证、证书路径验证、证书策略树、吊销检查、主机名校验、证书 TBS 签名、名称约束、CRL 与 OCSP。

支持 RSA、RSA-PSS、ECDSA、Ed25519、Ed448、DSA、SM2。

ASN.1 解析位于 `hbox/hcrypto/hasn1`，策略树使用 `hrbtree`。

## 文件

- [hx509.c](hx509.c)
- [hx509_chain.c](hx509_chain.c)
- [hx509_path.c](hx509_path.c)
- [hx509_policy.c](hx509_policy.c)
- [hx509_policy_tree.c](hx509_policy_tree.c)
- [hx509_hostname.c](hx509_hostname.c)
- [hx509_sign.c](hx509_sign.c)
- [hx509_ocsp.c](hx509_ocsp.c)
