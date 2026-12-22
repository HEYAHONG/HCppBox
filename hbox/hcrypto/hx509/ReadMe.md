# 说明

本组件实现 X.509 证书签名验证、证书路径验证、证书策略树、吊销检查、主机名校验、证书 TBS 签名、名称约束、CRL 与 OCSP。

支持 RSA、RSA-PSS、ECDSA（含 `c2pnb*`/`c2tnb*` 二进制域曲线）、Ed25519、Ed448、DSA、SM2。
支持通过 [hx509_hsm.h](hx509_hsm.h) 将 `hx509_private_key_t` 绑定到 HSM 密钥句柄执行签名、加解密与密钥协商，并提供受策略保护的密钥/证书/CSR 导入导出。

NameConstraints/SAN扩展严格解析：重复、尾随、畸形或空值扩展拒绝验证；URI/email/DNS IA5String
中嵌入NUL拒绝匹配；BasicConstraints `pathLenConstraint` 范围为0..255，超出范围拒绝；
OCSP响应要求 `nextUpdate >= thisUpdate`。证书/CRL/OCSP 时间按 UTCTime(13)/GeneralizedTime(15) 严格校验；
CRL 条目支持 `hasn1_x509_crl_entry_status` 三态（未列出/吊销/移除），完整 CRL 拒绝 delta，base+delta 需编号匹配后联合判断；
CRL扩展校验critical标志、拒绝未知critical与重复扩展并检查issuingDistributionPoint范围，OCSP委托响应者按validation_time校验证书有效期；AuthorityKeyIdentifier保留以0x04开头的原始keyIdentifier。
路径策略按 RFC 5280 维护 `explicit_policy` 与 `requireExplicitPolicy`。

## RFC 3779 IPAddrBlocks/ASIdentifiers

只增API（[hx509_addr.h](hx509_addr.h)）支持扩展 OID `id-pe-ipAddrBlocks`（1.3.6.1.5.5.7.1.7）与
`id-pe-autonomousSysIds`（1.3.6.1.5.5.7.1.8）的 DER 解析与证书扩展提取：

- `hx509_ip_addr_blocks_parse`/`hx509_ip_addr_blocks_free`/`hx509_certificate_ip_addr_blocks_get`；
  查询 `hx509_ip_addr_blocks_family_count`/`family_get`/`range_get`、`hx509_ip_addr_family_get_afi`/
  `hx509_ip_addr_family_get_safi`（X509v3_addr_get_afi/get_safi 等价）；支持 AFI 1/2（IPv4/IPv6）、
  可选 SAFI 1/2/3、前缀/前缀长度与地址范围、inherit；
- `hx509_as_identifiers_parse`/`hx509_as_identifiers_free`/`hx509_certificate_as_identifiers_get`；
  查询 `hx509_as_identifiers_choice_get`/`range_get`，支持 ASNum/RDI 的 id、范围与 inherit；
- `hx509_ip_addr_blocks_is_canonical`/`inherits`/`subset` 与
  `hx509_as_identifiers_is_canonical`/`inherits`/`subset` 提供规范形式、继承与子集判断。

解析严格失败关闭：拒绝畸形/尾随TLV、非法bit length或非零unused bits、未知AFI、AS号负数/非最小整数/
超出32位、单元素ASRange、重复/乱序/重叠/相邻/可表示为前缀的范围以及条目数量超限
（`HX509_RFC3779_MAX_FAMILIES`/`HX509_RFC3779_MAX_ADDRESS_RANGES`/`HX509_RFC3779_MAX_AS_RANGES`）。
状态通过 `hx509_rfc3779_status_t` 返回（含 `EXTENSION_NOT_FOUND`/`NON_CANONICAL`/`MALFORMED`/
`UNSUPPORTED_AFI`/`RANGE_OVERFLOW`/`TOO_MANY_ENTRIES`）。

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
SPKI/PKCS#8 使用 `id-RSASSA-PSS` 时仅允许参数兼容的 RSA-PSS 签名并拒绝 PKCS#1 v1.5；HSM 导入保留 PSS 机制，拒绝与显式模板算法冲突。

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
- [hx509_addr.h](hx509_addr.h)：RFC 3779 IPAddrBlocks/ASIdentifiers
- [hx509_ocsp.h](hx509_ocsp.h)：OCSP
- [hx509_hostname.h](hx509_hostname.h)：主机名校验
- [hx509_sign.h](hx509_sign.h)：证书 TBS 签名
- [hx509_hsm.h](hx509_hsm.h)：HSM 密钥句柄绑定与导入导出
- [hx509_path.h](hx509_path.h)：路径验证与策略树

## 实现文件

- [hx509.c](hx509.c)
- [hx509_chain.c](hx509_chain.c)
- [hx509_path.c](hx509_path.c)
- [hx509_policy.c](hx509_policy.c)
- [hx509_addr.c](hx509_addr.c)
- [hx509_policy_tree.c](hx509_policy_tree.c)
- [hx509_hostname.c](hx509_hostname.c)
- [hx509_sign.c](hx509_sign.c)
- [hx509_hsm.c](hx509_hsm.c)
- [hx509_ocsp.c](hx509_ocsp.c)
