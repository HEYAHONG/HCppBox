# 说明

本组件实现 TLS 1.0~1.3、DTLS 1.2/1.3 与 QUIC 客户端/服务器端，网络读写通过 `htls_net`
非阻塞回调完成。TLS/DTLS/QUIC 均提供 `MIN` / `DEFAULT` / `FULL` 三种配置 profile；
单连接上下文可内嵌 `htls_heap`，按配置承载低频缓冲。

`DEFAULT` profile 为兼容模式：`min_version`/`max_version` 保持 0，htls 将其解释为
TLS1.2（仅 TLS1.2，不同于 OpenSSL 默认启用 TLS1.3）；需要 TLS1.3 时使用 `FULL`
profile 或显式设置版本范围。`MIN` profile 为 TLS1.0~1.2，`FULL` profile 为 TLS1.0~1.3。

支持 TLS 1.2 的 RSA / ECDHE / X25519、静态 ECDH、静态 DH（DH-RSA/DH-DSS 证书，34 个 IANA 套件，默认关闭，通过
`htls_tls_config_set_dh_private_key` 配置静态私钥）、AES-CBC / AES-GCM / ChaCha20-Poly1305、Encrypt-then-MAC、RSA/ECDSA/RSA-PSS/EdDSA mTLS，以及 TLS 1.3 1-RTT 握手（AES-GCM / ChaCha20-Poly1305 / AES-CCM/CCM8、HKDF、X25519/P-256/P-384/P-521/X448、显式配置的 RFC 7919 FFDHE（ffdhe2048/3072/4096/6144/8192）
key_share/HelloRetryRequest、兼容 ChangeCipherSpec、PSK-DHE 会话恢复、NewSessionTicket、证书压缩（zlib）、`signature_algorithms_cert`、RSA/ECDSA/EdDSA 与 ML-DSA-44/65/87、SLH-DSA（12 组参数）服务器认证、RSA/ECDSA/PQ 客户端认证、KeyUpdate、Exporter）。支持证书链验证、ALPN、SNI、多服务器证书与证书存储、按客户端能力选择证书、自动链构建、Session ID / Session Ticket、OCSP stapling、PKCS#12 与加密私钥加载。TLS1.2 另支持 RFC 5054 SRP（SRP-SHA、SRP-RSA、SRP-DSS，1024/1536/2048 位组，默认 2048），SRP 套件需显式配置，不进入默认套件列表；SRP 可用于 TLS1.2 与 DTLS1.2（DTLS1.2 使用 CBC 记录保护），DTLS1.3、QUIC 与 TLS1.0/1.1 禁用。

DTLS 支持 cookie/HRR、CID、ACK 与选择性重传、抗重放与 0-RTT；上下文缓冲区尾部额外包含待续发
握手消息分片缓冲区，`htls_dtls_context_buffer_size()` 返回值相应增大（`htls_dtls_context_size()` 不变），
使用调用方缓冲区初始化 DTLS 上下文时需按新头文件重新计算大小并重新编译。DTLS1.2/1.3 支持 RFC 5764
`use_srtp` DTLS-SRTP（AES128_CM_HMAC_SHA1_80/32、AEAD_AES_128/256_GCM，MKI、客户端/服务端偏好策略、
`EXTRACTOR-dtls_srtp` 密钥材料导出，需显式配置）；QUIC 支持 TLS 握手、
0-RTT、多流与流控、丢包恢复/拥塞控制、CID/迁移/Retry。TLS1.2 支持安全重协商（RFC 5746）；
TLS1.3 支持 ECH（RFC 9849，HPKE KEM：X25519/X448/P-256/P-384/P-521，KDF：HKDF-SHA256/SHA384/SHA512，AEAD：
AES-128-GCM/AES-256-GCM/ChaCha20-Poly1305（ExportOnly 不接受）；支持多个 ECHConfig、按配置顺序选择套件、ECH+PSK/0-RTT、
ECH+hybrid KEM、ECHConfig 扩展解析/编码与自定义扩展注册框架（未知强制扩展拒绝，未知可选扩展保留；RFC 9849 当前仅保留
GREASE 扩展码点））与库内 0-RTT 重放缓存（外部回调优先）。ECHConfig/服务端 ECH 配置结构按键长度扩展（ABI 变化，下游需重新编译）。
另提供 ARIA/Camellia/RC2、SM4 实验套件、HPKE、ML-KEM-768 与通用 X25519 混合组
（X25519MLKEM768/MLKEM512X25519，默认关闭，配置最多 7 组）、BIO 包装、错误历史、
动态证书重载、自定义扩展与 PKCS#12 UTF-8 密码。

TLS1.3 后量子证书签名使用 `signature_algorithms`/`signature_algorithms_cert` 协商
ML-DSA-44/65/87（0x0904~0x0906）与 SLH-DSA 12 组参数（0x0911~0x091C）；私钥通过
`htls_tls_config_set_pq_private_key` 配置，也可由 `htls_credentials_load_pq_private_key_pem`
或 `htls_credentials_load_private_key_pem` 从 PKCS#8 PEM 加载。TLS1.2 不使用后量子签名方案。
`htls_tls_config_t`/`htls_server_certificate_t` 新增后量子私钥字段、静态DH私钥字段且混合组配置容量调整，
ABI 变化，下游需重新编译。

支持 GOST TLS1.2（RFC 9189：Kuznyechik/Magma CTR_OMAC 与 GOST 28147-89 CNT_IMIT）
与 GOST TLS1.3（RFC 9367：Kuznyechik/Magma MGM_L/MGM_S）套件，含 Streebog 256/512、
KEG/KExp、OMAC/CTR-ACPKM/MGM、TLSTREE 与 GOST R 34.10-2012 证书/签名。GOST 套件默认不启用，
需显式配置 `cipher_suites`，并通过 `htls_tls_config_set_gost_private_key` 配置大端私钥。

RSA 证书公钥、签名与 TLS RSA 密钥交换使用 `hrsa_` 动态大数接口及 `hpss_dynamic_*` 动态 PSS，
上下文与模数/指数/签名缓冲按证书或配置密钥的实际字节长度动态分配，不再受 512 字节缓冲或
4096 位固定分派限制，支持 6144/8192 位等动态位宽。

RSA 字段允许 DER INTEGER 风格的 `0x00` 前导符号字节：配置校验、证书公钥提取与私钥运算入口
均跳过前导零后按有效长度校验，非空全零字段与真正超长的字段拒绝。公私钥策略边界与 hcrypto
共用 `HRSA_RSA_MIN_MODULUS_BITS`（默认 512 位）、`HRSA_RSA_MAX_MODULUS_BITS`（默认 16384 位）、
`HRSA_RSA_MAX_EXPONENT_BITS`（默认 256 位），htls 同时提供 `HTLS_RSA_*` 宏别名；公钥指数必须
规范化后非零、不小于 3 且为奇数。TLS1.3 的 RSA-PSS（`rsa_pss_rsae_*` 与 `rsa_pss_pss_*`）
按 RFC 8446 使用摘要输出长度作为盐长，并拒绝证书 RSASSA-PSS 参数中与签名方案不匹配的
hash/MGF1；TLS1.2 保持既有证书参数语义。

服务端证书私钥的完整 CRT 校验结果在连接上下文内按规范化字段摘要缓存，仅在证书或私钥字段
变化时重新执行 `p*q` 校验；摘要覆盖全部私钥字段内容，字段内容变化会使缓存失效。客户端认证
证书 SPKI 使用连接堆或堆回退动态缓冲保存，不设 1024 字节固定上限，并在清理时安全清零。

## RFC 7250 证书类型协商

htls 支持通过 RFC 7250 `server_certificate_type`(20) / `client_certificate_type`(19) 扩展协商 X.509(0)
与 Raw Public Key(2) 证书。配置接口为 `htls_tls_config_set_server_certificate_types()` 与
`htls_tls_config_set_client_certificate_types()`，列表只接受 0/2，拒绝空列表、重复与未知类型；
未配置时默认隐式 `{X.509}`。旧 `flags.raw_public_key` 保持兼容，未配置显式服务器证书类型列表时等价于
仅 `{RPK}`（客户端证书类型列表仍默认 `{X.509}`）。显式配置的列表优先于旧开关。

协商结果按客户端/服务端偏好匹配，对端列表中的未知类型忽略；扩展空列表/长度不符/重复扩展按
decode_error/illegal_parameter 拒绝。无共同类型时仅在真正交换证书的握手（TLS1.3 证书认证、TLS1.2
证书套件）返回 `HTLS_ERROR_UNSUPPORTED_CERTIFICATE`（fatal alert 43）；PSK、会话恢复、匿名与 SRP
握手忽略不匹配。可选客户端认证不匹配时跳过 CertificateRequest，必需客户端认证不匹配时以
`unsupported_certificate` 失败。TLS1.3 PHA 请求无共同客户端证书类型时，可选请求返回
`HTLS_ERROR_WRONG_CERTIFICATE_TYPE` 且保持连接可用，必需请求以 `HTLS_ERROR_CERTIFICATE_REQUIRED`
（fatal alert 116）终止连接，不会发送不匹配的证书。支持 TLS1.2/TLS1.3 的 RPK 服务器证书与客户端
证书传输（单 SPKI 条目）。

新增错误码 `HTLS_ERROR_UNSUPPORTED_CERTIFICATE=26`（alert 43）、`HTLS_ERROR_WRONG_CERTIFICATE_TYPE=27`
（alert 43）、`HTLS_ERROR_CERTIFICATE_REQUIRED=28`（alert 116）。`htls_tls_config_t` 末尾追加双向证书
类型列表字段，内嵌该配置的 DTLS/QUIC 配置及上下文尺寸变化，`htls_context_size()`/
`htls_context_buffer_size()` 返回值相应增大，下游需重新编译并按新大小分配上下文缓冲区。

## fatal告警主动中止

提供公共接口 `htls_result_t htls_send_fatal_alert(htls_context_t *context,uint8_t alert)`，
供应用在发现自身错误（如完整性校验、证书固定校验失败）时向对端发送指定描述（RFC 5246/8446
`alert_description`，如 49 `access_denied`、80 `internal_error`）的 fatal 告警并中止连接。
返回 `HTLS_OK` 表示告警已写入并刷新；连接进入失败状态，后续读写/握手返回错误，`htls_shutdown()`
返回错误且不再发送 `close_notify`，会话缓存中的对应会话失效；此前无错误码时 `htls_get_error()`
记录 `HTLS_ERROR_INVALID_STATE`（写失败保留 `HTLS_ERROR_IO`）。写回调暂不可写（返回0）时返回
`HTLS_WANT_WRITE`，连接已处于失败状态且待发记录/告警保留，可写后以相同 `alert` 重试；重试不同
`alert` 或非法参数失败。`close_notify`(0)、`user_canceled`(90)、`no_certificate`(41)及未知描述被拒绝；
TLS1.2 及更早版本将 `missing_extension`(109)/`certificate_required`(116) 映射为 `handshake_failure`(40)。
此前未写完的记录会先写出再发送告警；握手开始前、握手过程中两次调用之间及握手完成后均可调用。
TLS/DTLS 使用当前写密钥保护告警；DTLS 发送后停止重传定时器并清理待重传 flight/分片状态，
`htls_dtls_check_timers()` 不再重传旧 flight 或重复告警。QUIC 不支持该接口（以 CONNECTION_CLOSE
报告错误），调用返回 `HTLS_ERROR` 且 `htls_get_error()` 为 `HTLS_ERROR_UNSUPPORTED`，连接状态不变。
内部致命错误路径复用同一告警排队/flush/DTLS 清理状态机。本接口仅新增公共函数，未改变公共结构布局
与 `htls_context_size()`/`htls_context_buffer_size()` 返回值。

## 0-RTT持久化

htls 提供可选的 TLS1.3 0-RTT 持久化框架，库本身不访问文件系统、数据库或平台存储，
存储、加载、删除与重放原子消费全部由用户回调实现；库负责版本化序列化/反序列化、
格式合法性检查、SHA-256 摘要校验以及强制密钥保护回调。未配置回调时保持原有的纯内存
会话缓存/票据密钥/重放缓存行为，不调用任何持久化回调，也不增加锁回调调用。

- 公共类型与配置：`htls_persist_config_t`（`usr`、`store`、`load`、`remove`、`protect`、
  `unprotect`、`replay_consume`、可选的 `generation_check` 与 `initial_generation`）、
  `htls_persist_config_init()`、`htls_persist_free()`。数据类型为
  `HTLS_PERSIST_KIND_SESSION_CACHE`(1)、`HTLS_PERSIST_KIND_TICKET_KEYS`(2)、
  `HTLS_PERSIST_KIND_REPLAY_CACHE`(3)。`store/load/remove/protect/unprotect` 必须全部提供
  才启用存储持久化；`protect/unprotect` 必须对明文负载做加密/完整性保护（回调可通过
  `hmalloc` 返回输出并由 htls 安全清零后 `hfree`），禁止明文落盘。`load` 返回 1 成功、
  0 不存在、-1 失败，查询时 `data==NULL/capacity==0`。序列化格式含魔数、版本、类型、
  64 位单调 generation、长度与 SHA-256 摘要，头部（含版本/类型/generation）作为 AAD
  传给保护回调；截断、损坏、错误版本、错误密钥、未保护或旧 generation 数据均被拒绝。
- 客户端会话票据：`htls_session_cache_set_persistence()` 为会话缓存配置回调；
  客户端上下文首次创建时自动加载已存票据，NST/会话缓存更新后自动保存，过期条目在加载、
  保存与查找过期清理时安全擦除并同步更新/删除持久化数据。持久化字段覆盖现有
  `htls_session_entry_t`（包括 TLS1.3 resumption secret、ticket/nonce、age_add、
  lifetime、timestamp、cipher suite、ALPN/SNI 绑定、max_early_data、撤销检查与序列，
  以及 TLS1.2 会话字段）。保存失败不破坏当前连接，`htls_session_cache_persistence_failed()`
  可查询，失败后自动保存暂停，可通过 `htls_session_cache_save_persistent()` 显式重试。
  提供 `htls_session_cache_load_persistent()`、`save_persistent()`、`export()`、
  `import()` 与 `persistence_failed()`；导入/加载失败保持原缓存不变，客户端因此回退
  完整 1-RTT 握手。
- 服务端票据密钥环：`htls_ticket_key_ring_t` 提供 `create/free/set_lock/set_persistence/
  set_keys/rotate/count/load_persistent/save_persistent/export/import`。密钥长度16/24/32，
  容量1~`HTLS_TICKET_KEY_RING_MAX_KEYS`(8)，索引0用于签发新票据、其余用于解密旧票据。
  `htls_tls_config_set_session_ticket_key_ring()` 将密钥环绑定到服务端配置（与显式票据
  密钥互斥）；服务端上下文首次创建时自动加载持久化密钥环，加载失败时按无可用票据密钥
  处理（拒绝恢复/0-RTT 并回退完整握手）。`htls_ticket_key_ring_rotate()` 将新密钥插入
  索引0并保存持久化数据，保存失败时回滚内存密钥并返回 false；持续轮换淘汰旧密钥后旧
  票据自然失效。密钥环操作使用可选对象锁回调（`htls_ticket_key_ring_set_lock()`），
  `htls_tls_config_t` 新增 `ticket_key_ring` 字段。
- 服务端0-RTT重放缓存：`htls_tls_config_set_early_data_replay_persistence()` 为内置
  重放缓存配置持久化（外部 `early_data_replay_check` 回调仍优先，持久化由应用自行实现）。
  服务端上下文首次创建时自动加载重放缓存；每次接受 0-RTT 前必须调用
  `replay_consume` 原子回调检查并持久化使用标记，成功后更新内存缓存并保存快照；回调
  缺失、返回失败、存储保存失败、已加载数据损坏/回滚或旧数据回放时拒绝 0-RTT 并继续
  完整1-RTT握手。`replay_consume` 必须由应用保证并发/多进程原子性（CAS/事务/唯一约束）。
  提供 `htls_replay_cache_export()`、`import()`、`save_persistent()`、
  `load_persistent()`；过期条目安全清理，无有效条目时删除持久化数据。
- 锁回调交互：持久化快照在会话缓存锁/密钥环锁内完成后先释放对象锁，再调用用户保护/
  存储回调；重放缓存使用独立进程级持久化串行锁且不在重放数据锁内调用用户回调。
  持久化回调在上下文锁持有期间执行（与其他用户回调一致），用户需提供递归锁或避免在
  回调中重入同一上下文；持久化回调不得重入同一对象的持久化接口。锁层次为
  “上下文锁 -> 会话缓存/密钥环锁”及“重放持久化串行锁 -> 重放数据锁”，无反向嵌套。
- ABI/迁移：`htls_tls_config_t` 末尾追加 `early_data_replay_persist` 与 `ticket_key_ring`
  字段，内嵌该配置的 DTLS/QUIC 配置及上下文大小相应增大（`htls_context_size()`/
  `htls_context_buffer_size()` 等返回值变化），`htls_session_cache_t`/`htls_ticket_key_ring_t`
  不透明结构布局与上下文尺寸变化；依赖旧结构大小的下游需按新头文件重新编译并按返回值
  重新分配缓冲区。公共 API 仅新增，已同步 `hbox_symbol.c`、符号测试与单元测试。

## 上下文锁定/解锁回调

htls 为 TLS `htls_context_t`、DTLS `htls_dtls_context_t`、QUIC `htls_quic_context_t`
以及共享状态对象 `htls_session_cache_t`、`htls_certificate_store_t`、`htls_credentials_t`、
`htls_bio_t` 提供统一的锁定/解锁回调配置，便于调用方实现多线程安全访问：

- 配置接口：`htls_tls_config_set_lock()`、`htls_dtls_config_set_lock()`（转发到底层 TLS 配置）、
  `htls_quic_config_set_lock()`（转发到底层 TLS 配置）、`htls_session_cache_set_lock()`、
  `htls_certificate_store_set_lock()`、`htls_credentials_set_lock()`、`htls_bio_set_lock()`。
  回调类型为 `htls_lock_callback_t`/`htls_unlock_callback_t`（`void (*)(void *usr)`），`usr` 原样传递。
- 默认回调均为 `NULL`，不调用任何锁回调，不增加额外开销，既有单线程行为不变。
  仅当 `lock_callback` 与 `unlock_callback` 同时非空时才启用；只配置其中一个视为未加锁，
  不会出现只加锁或只解锁的半锁状态。
- 配置中的回调随创建/初始化复制到上下文。创建后修改配置对象不影响已经创建的上下文。
  公共 API 在入口调用 `lock_callback(usr)`，在成功、普通失败、`HTLS_WANT_READ`/`HTLS_WANT_WRITE`、
  回调失败及非法参数等所有返回路径调用 `unlock_callback(usr)`；上下文销毁/释放时先加锁再清理，
  释放锁后清空回调字段，销毁后不会再次调用回调。
- DTLS/QUIC 配置内嵌 `htls_tls_config_t`；`htls_dtls_config_set_lock()` 与
  `htls_quic_config_set_lock()` 直接设置内嵌 TLS 配置的锁回调，外层上下文与内层 TLS 上下文使用同一组回调。
  内部调用通过无锁实现分层，避免同一上下文内部转发重复加锁；但 htls 不实现递归加锁，也不检测当前线程
  是否已持有锁，锁的递归/重入语义完全由用户回调提供。
- 用户回调（I/O、消息、SNI、证书验证、keylog、吊销获取、0-RTT 重放检查、SRP 等）在上下文锁持有期间执行。
  同一线程在回调中重入同一上下文的公共 API 时，htls 会再次调用锁回调；用户需在回调中实现递归锁
  （如递归互斥锁）或避免重入，否则非递归锁会自锁死锁。此时上下文处于外层 API 执行中的中间状态，
  重入回调仅应执行查询或轻量操作。其他线程访问同一上下文由用户回调提供的锁串行化。
- 锁层次：上下文锁内部可能访问会话缓存与证书存储，顺序为“上下文锁 -> 会话缓存/证书存储锁”。
  若多个对象共用同一组回调与 `usr`，嵌套访问会在同一线程再次调用锁回调；该场景需使用递归锁，
  或为不同对象配置独立锁回调。用户应避免在持有会话缓存/证书存储锁的回调中反向获取上下文锁。
- `htls_certificate_store_select*()` 返回的条目指针在存储释放前保持稳定（扩容不会移动条目），
  但调用方应避免在引用该指针期间并发调用 `htls_certificate_store_build_chains()` 修改同一条目的链字段。
- `htls_tls_config_t`、`htls_bio_t` 末尾新增锁回调字段，结构大小变化；内嵌该配置的 DTLS/QUIC 配置与
  对应上下文大小也相应变化，下游需按新头文件重新编译（`htls_context_size()`/`htls_dtls_context_size()`/
  `htls_quic_context_size()` 会反映新大小）。

## 文件

- [htls.h](htls.h)：聚合公共头文件（仅包含其他文件）
- [htls_tls.h](htls_tls.h)：TLS 公共接口声明
- [htls_tls.c](htls_tls.c)：TLS 公共实现聚合
- [htls.c](htls.c)：实现入口（聚合 TLS/DTLS/QUIC）
- [htls_types.h](htls_types.h)：基础类型
- [htls_lock.c](htls_lock.c)：对象锁回调辅助（由 htls_tls.c 包含）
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
- [htls_bio.c](htls_bio.c)：轻量 BIO 传输包装实现（由 htls_tls.c 包含，支持锁回调）
- [htls_crypto.c](htls_crypto.c)：密码学与密钥派生
- [htls_certificate.c](htls_certificate.c)：证书处理
- [htls_certstore.c](htls_certstore.c)：证书存储与 SNI 选择
- [htls_record.c](htls_record.c)：记录层
- [htls_gost.c](htls_gost.c)：GOST TLS 辅助算法与密钥传输编码（由 htls_tls.c 包含）
- [htls_handshake.c](htls_handshake.c)：握手
- [htls_credentials.c](htls_credentials.c)：PEM 凭据
- [htls_session.c](htls_session.c)：会话缓存、票据密钥环与0-RTT重放缓存
- [htls_persist.c](htls_persist.c)：0-RTT持久化序列化、摘要与保护框架（由 htls_tls.c 包含）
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
