# 说明

本组件实现 TLS 1.0~1.3、DTLS 1.2/1.3 与 QUIC 客户端/服务器端，网络读写通过 `htls_net`
非阻塞回调完成。TLS/DTLS/QUIC 均提供 `MIN` / `DEFAULT` / `FULL` 三种配置 profile；
单连接上下文可内嵌 `htls_heap`，按配置承载低频缓冲。

`DEFAULT` profile 为兼容模式：`min_version`/`max_version` 保持 0，htls 将其解释为
TLS1.2（仅 TLS1.2，不同于 OpenSSL 默认启用 TLS1.3）；需要 TLS1.3 时使用 `FULL`
profile 或显式设置版本范围。`MIN` profile 为 TLS1.0~1.2，`FULL` profile 为 TLS1.0~1.3。

支持 TLS 1.2 的 RSA / ECDHE / X25519、AES-CBC / AES-GCM / ChaCha20-Poly1305、Encrypt-then-MAC、RSA/ECDSA/RSA-PSS/EdDSA mTLS，以及 TLS 1.3 1-RTT 握手（AES-GCM / ChaCha20-Poly1305 / AES-CCM/CCM8、HKDF、X25519/P-256/P-384/P-521/X448、HelloRetryRequest、兼容 ChangeCipherSpec、PSK-DHE 会话恢复、NewSessionTicket、证书压缩（zlib）、`signature_algorithms_cert`、RSA/ECDSA/EdDSA 服务器认证、RSA/ECDSA 客户端认证、KeyUpdate、Exporter）。支持证书链验证、ALPN、SNI、多服务器证书与证书存储、按客户端能力选择证书、自动链构建、Session ID / Session Ticket、OCSP stapling、PKCS#12 与加密私钥加载。TLS1.2 另支持 RFC 5054 SRP（SRP-SHA、SRP-RSA、SRP-DSS，1024/1536/2048 位组，默认 2048），SRP 套件需显式配置，不进入默认套件列表，且不支持 DTLS。

DTLS 支持 cookie/HRR、CID、ACK 与选择性重传、抗重放与 0-RTT；QUIC 支持 TLS 握手、
0-RTT、多流与流控、丢包恢复/拥塞控制、CID/迁移/Retry。TLS1.2 支持安全重协商（RFC 5746）；
TLS1.3 支持 ECH（RFC 9849，X25519 + HKDF-SHA256 + AES-GCM/ChaCha20；ECH+0-RTT/PSK、
ECH+hybrid KEM 返回 `HTLS_ERROR_UNSUPPORTED`）与库内 0-RTT 重放缓存（外部回调优先）。
另提供 ARIA/Camellia/RC2、SM4 实验套件、HPKE、ML-KEM-768 与 X25519MLKEM768（默认关闭）、
BIO 包装、错误历史、动态证书重载、自定义扩展与 PKCS#12 UTF-8 密码。

RSA 证书公钥、签名与 TLS RSA 密钥交换使用 `hrsa_` 动态大数接口及 `hpss_dynamic_*` 动态 PSS，
上下文与模数/指数/签名缓冲按证书或配置密钥的实际字节长度动态分配，不再受 512 字节缓冲或
4096 位固定分派限制，支持 6144/8192 位等动态位宽。

## 文件

- [htls.h](htls.h)：聚合公共头文件（仅包含其他文件）
- [htls_tls.h](htls_tls.h)：TLS 公共接口声明
- [htls_tls.c](htls_tls.c)：TLS 公共实现聚合
- [htls.c](htls.c)：实现入口（聚合 TLS/DTLS/QUIC）
- [htls_types.h](htls_types.h)：基础类型
- [htls_tls_config.h](htls_tls_config.h)：配置与 profile
- [htls_tls_config.c](htls_tls_config.c)：配置接口
- [htls_net.h](htls_net.h)：网络抽象声明
- [htls_net.c](htls_net.c)：网络抽象实现
- [htls_internal.h](htls_internal.h)：内部定义
- [htls_util.c](htls_util.c)：通用工具
- [htls_dh_groups.h](htls_dh_groups.h)：有限域 DH 参数
- [htls_srp.h](htls_srp.h)：RFC 5054 SRP 内部接口声明
- [htls_srp.c](htls_srp.c)：RFC 5054 SRP 密钥交换实现（由 htls_tls.c 包含）
- [htls_heap.h](htls_heap.h)：单连接无锁堆声明
- [htls_heap.c](htls_heap.c)：单连接无锁堆实现（由 htls_tls.c 包含）
- [htls_bio.h](htls_bio.h)：轻量 BIO 传输包装声明
- [htls_bio.c](htls_bio.c)：轻量 BIO 传输包装实现（由 htls_tls.c 包含）
- [htls_crypto.c](htls_crypto.c)：密码学与密钥派生
- [htls_certificate.c](htls_certificate.c)：证书处理
- [htls_certstore.c](htls_certstore.c)：证书存储与 SNI 选择
- [htls_record.c](htls_record.c)：记录层
- [htls_handshake.c](htls_handshake.c)：握手
- [htls_credentials.c](htls_credentials.c)：PEM 凭据
- [htls_session.c](htls_session.c)：会话缓存与票据
- [htls_ech.h](htls_ech.h)：ECH 配置与 HPKE 载荷声明
- [htls_ech.c](htls_ech.c)：ECH 配置与 HPKE 载荷实现（由 htls_tls.c 包含）
- [htls_dtls.h](htls_dtls.h)：DTLS 公共接口声明
- [htls_dtls.c](htls_dtls.c)：DTLS 记录/握手/上下文实现
- [htls_dtls_config.h](htls_dtls_config.h)：DTLS 配置
- [htls_dtls_config.c](htls_dtls_config.c)：DTLS 配置接口
- [htls_quic.h](htls_quic.h)：QUIC 公共接口声明
- [htls_quic.c](htls_quic.c)：QUIC 传输/TLS/流控/恢复实现
- [htls_quic_config.h](htls_quic_config.h)：QUIC 配置
- [htls_quic_config.c](htls_quic_config.c)：QUIC 配置接口

详细设计见各头文件与实现注释。
