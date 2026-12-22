# 说明

本组件实现 TLS 1.0~1.3、DTLS 1.2/1.3 与 QUIC 客户端/服务器端，网络读写通过 `htls_net`
非阻塞回调完成。TLS/DTLS/QUIC 均提供 `MIN` / `DEFAULT` / `FULL` 配置 profile：
`DEFAULT` 仅解释为 TLS1.2，`MIN` 为 TLS1.0~1.2，`FULL` 为 TLS1.0~1.3；需要 TLS1.3 时使用
`FULL` 或显式设置版本范围。

支持 TLS1.2 传统套件/RSA/ECDHE/X25519/静态 DH/ECDH、AES-CBC/GCM、ChaCha20-Poly1305、
EtM、mTLS、SRP；TLS1.3 支持 AES-GCM/CCM、ChaCha20-Poly1305、HKDF、X25519/P-256/P-384/P-521/X448、
FFDHE、PSK/0-RTT/会话恢复/NST、KeyUpdate、Exporter、证书压缩、PQ 证书签名（ML-DSA/SLH-DSA）、
混合 KEM、ECH、RPK/RFC7250 证书类型协商；DTLS 支持分片/重传/抗重放/cookie/CID/SRTP；QUIC 支持
传输/流控/恢复/CID/迁移/Retry；GOST 7 套件默认关闭、需显式配置。支持证书链验证、ALPN、SNI、
多证书/证书存储、OCSP stapling、PKCS#12 与加密私钥加载。支持通过 `hx509_hsm_key_binding_t`
将 TLS/DTLS/QUIC 证书私钥绑定到 HSM（签名、RSA 解密、静态密钥协商及有状态签名原子推进），
未配置绑定时保持原有软件私钥路径；有状态 LMS/HSS/XMSS 证书可经证书存储按 SNI 与客户端能力选择，
TLS1.3 mTLS 与证书链签名算法匹配支持 0xFE01~0xFE03；外部 PSK 与会话恢复分别记录恢复状态和 OPS 事件。

网络回调返回 0 时按非阻塞语义返回 `HTLS_WANT_READ`/`HTLS_WANT_WRITE`；DTLS/QUIC 使用显式
定时器接口。支持上下文锁定/解锁回调、0-RTT 持久化回调、主动 fatal alert 等可选能力；
公共结构/上下文大小变化需按新头文件重新编译或使用对应 `*_context_size()`/`*_buffer_size()`。

支持编译期默认关闭、运行期经回调表注册的运维/审计/日志/遥测钩子（TLS/DTLS/QUIC），回调在上下文锁释放后分发；启用构建要求库与调用方使用一致的宏配置。

可外部配置的宏定义如下:

| 宏定义 | 说明 | 备注 |
|---|---|---|
| `HTLS_ENABLE_OPS_HOOKS` | 启用运维/审计/日志/遥测钩子总开关 | 默认 `0`，关闭时不编译钩子代码/字段/符号 |
| `HTLS_ENABLE_AUDIT_HOOK` | 启用审计事件钩子 | 默认 `0`，仅在总开关为 `1` 时生效 |
| `HTLS_ENABLE_LOG_HOOK` | 启用日志事件钩子 | 默认 `0`，仅在总开关为 `1` 时生效 |
| `HTLS_ENABLE_TELEMETRY_HOOK` | 启用遥测计数钩子 | 默认 `0`，仅在总开关为 `1` 时生效 |
| `HTLS_OPS_EVENT_QUEUE_CAPACITY` | 每上下文待分发审计/日志事件队列容量 | 默认 `32` |
| `HTLS_ENABLE_INSECURE_MTE` | 启用不安全的 CBC MAC-then-Encrypt 路径 | 默认 `0` |
| `HTLS_ENABLE_INTERNAL_TEST_API` | 启用内部测试辅助接口 | 默认 `0`，不进入公共符号表 |
| `HTLS_NET_ADDRESS_MAX` | 对端地址文本/结构长度上限 | 默认 `128` |
| `HTLS_MAX_PLAINTEXT` | 单条明文记录大小上限 | 默认 `16384` |
| `HTLS_MAX_HANDSHAKE` | 握手消息缓冲大小上限 | 默认 `16384` |
| `HTLS_MAX_TRANSCRIPT` | 握手转录缓冲大小上限 | 默认 `16384` |
| `HTLS_MAX_EARLY_DATA` | 0-RTT 早期数据大小上限 | 默认 `65535` |
| `HTLS_MAX_SESSION_TICKET` | 会话票据长度上限 | 默认 `768` |
| `HTLS_CBC_MAX_MAC_FAILURES` | 非 EtM CBC 每连接失败 MAC 预算 | 默认 `32` |
| `HTLS_MAX_IGNORED_WARNING_ALERTS` | 每连接忽略 warning 告警上限 | 默认 `16` |
| `HTLS_SESSION_CACHE_TICKETS_PER_HOST` | 每个主机缓存的 TLS1.3 票据数 | 默认 `4` |
| `HTLS_ERROR_QUEUE_CAPACITY` | 错误历史队列容量 | 默认 `8` |
| `HTLS_MAX_CERTIFICATE_CHAIN` | 证书链最大长度 | 默认 `32` |
| `HTLS_MAX_CIPHER_SUITES` | 密码套件列表容量 | 默认 `264` |
| `HTLS_RSA_MIN_MODULUS_BITS` | TLS RSA 模数最小位长 | 默认跟随 `HRSA_RSA_MIN_MODULUS_BITS` |
| `HTLS_RSA_MAX_MODULUS_BITS` | TLS RSA 模数最大位长 | 默认跟随 `HRSA_RSA_MAX_MODULUS_BITS` |
| `HTLS_RSA_MAX_EXPONENT_BITS` | TLS RSA 公钥指数最大位长 | 默认跟随 `HRSA_RSA_MAX_EXPONENT_BITS` |
| `HTLS_DTLS_FLIGHT_MAX_DATAGRAMS` | DTLS flight 最大数据报数 | 默认 `8` |
| `HTLS_DTLS_FLIGHT_MAX_RECORDS` | DTLS flight 最大记录数 | 默认 `64` |
| `HTLS_DTLS_FLIGHT_DATAGRAM_SIZE` | DTLS flight 单数据报大小 | 默认 `2048` |
| `HTLS_DTLS_REASSEMBLY_INTERVALS` | DTLS 分片重组区间数 | 默认 `8` |
| `HTLS_DTLS_COOKIE_MAX_LENGTH` | DTLS cookie 最大长度 | 默认 `64` |
| `HTLS_DTLS13_CID_MAX` | DTLS1.3 连接 ID 最大长度 | 默认 `20` |
| `HTLS_DTLS13_KEY_UPDATES_PER_RECORD` | DTLS1.3 单记录 KeyUpdate 上限 | 默认 `8` |
| `HTLS_QUIC_STREAM_BUFFER_MAX` | QUIC 单流接收缓冲上限 | 默认 `1MiB` |
| `HTLS_QUIC_MAX_STREAM_TABLE` | QUIC 默认流表容量 | 默认 `64` |
| `HTLS_QUIC_ABSOLUTE_MAX_STREAM_TABLE` | QUIC 流表容量硬上限 | 默认 `4096` |
| `HTLS_QUIC_LOCAL_STREAM_RESERVE` | QUIC 本端流预留数量 | 默认 `8` |
| `HTLS_QUIC_CRYPTO_BUFFER_INITIAL` | QUIC CRYPTO 接收缓冲初始大小 | 默认 `4096` |
| `HTLS_QUIC_CRYPTO_BUFFER_MAX` | QUIC CRYPTO 接收缓冲最大值 | 默认 `65536` |
| `HTLS_HSM_SIGNATURE_MAX` | HSM 签名输出缓冲上限 | 默认 `65535` |
| `HTLS_EARLY_DATA_REPLAY_CACHE_DEFAULT_WINDOW_MS` | 0-RTT 重放窗口默认时长 | 默认 `600000` ms |
| `HTLS_EARLY_DATA_REPLAY_CACHE_DEFAULT_CAPACITY` | 0-RTT 重放缓存默认容量 | 默认 `256` |
| `HTLS_EARLY_DATA_REPLAY_CACHE_MAX_CAPACITY` | 0-RTT 重放缓存最大容量 | 默认 `4096` |

# 文件

- [htls.h](htls.h)：聚合公共头文件
- [htls_tls.h](htls_tls.h)/[htls_tls.c](htls_tls.c)：TLS 公共接口与实现聚合
- [htls.c](htls.c)：实现入口（聚合 TLS/DTLS/QUIC）
- [htls_types.h](htls_types.h)：基础类型与错误码
- [htls_ops.h](htls_ops.h)：运维/审计/日志/遥测钩子接口
- [htls_tls_config.h](htls_tls_config.h)/[htls_tls_config.c](htls_tls_config.c)：配置与 profile
- [htls_handshake.c](htls_handshake.c)：握手、扩展、证书验证、ECH
- [htls_record.c](htls_record.c)：记录层、DTLS 重放/重传、KeyUpdate、ACK
- [htls_crypto.c](htls_crypto.c)：密码学与密钥派生
- [htls_hsm.c](htls_hsm.c)：HSM 私钥绑定与运算分派
- [htls_session.c](htls_session.c)：会话缓存、票据密钥环、0-RTT 重放缓存
- [htls_persist.c](htls_persist.c)：0-RTT 持久化序列化与保护框架
- [htls_certificate.c](htls_certificate.c)/[htls_certstore.c](htls_certstore.c)/[htls_credentials.c](htls_credentials.c)：证书与凭据
- [htls_bio.h](htls_bio.h)/[htls_bio.c](htls_bio.c)：BIO 包装
- [htls_gost.c](htls_gost.c)：GOST TLS 辅助
- [htls_ech.h](htls_ech.h)/[htls_ech.c](htls_ech.c)：ECH
- [htls_dtls.h](htls_dtls.h)/[htls_dtls.c](htls_dtls.c)/[htls_dtls_config.h](htls_dtls_config.h)/[htls_dtls_config.c](htls_dtls_config.c)：DTLS
- [htls_quic.h](htls_quic.h)/[htls_quic.c](htls_quic.c)/[htls_quic_config.h](htls_quic_config.h)/[htls_quic_config.c](htls_quic_config.c)：QUIC
- [htls_net.h](htls_net.h)/[htls_net.c](htls_net.c)：网络抽象
- [htls_internal.h](htls_internal.h)/[htls_util.c](htls_util.c)/[htls_lock.c](htls_lock.c)/[htls_heap.h](htls_heap.h)/[htls_heap.c](htls_heap.c)/[htls_srp.h](htls_srp.h)/[htls_srp.c](htls_srp.c)/[htls_dh_groups.h](htls_dh_groups.h)：内部支持

具体 API、配置字段、ABI 变化、协议细节与使用约束以头文件、实现注释和测试为准。
