# 说明

`hhsm` 提供纯 C 的 HSM 公共 API、provider 运行时、内置软件参考后端、对象模型/策略以及可选加密持久化、
密钥包装与备份恢复，默认不依赖硬件、外部库或 pthread。约定统一使用不透明句柄与 `HHSM_*` 前缀，
避开既有 SM2/SM3/SM4 算法命名。

当前实现覆盖 provider 注册/注销/选择、槽位/令牌/能力查询、会话打开/关闭、角色（SO/用户/访客）
登录/登出与权限检查、令牌初始化/注销/工厂重置、SO/用户 PIN 管理、PIN 失败延迟与锁定、审计钩子，
对象创建/导入/查询/枚举/更新/复制/轮换/销毁、属性规范化与失败关闭策略、私钥/秘密密钥包装导出与解包、
通用原子状态blob比较交换，以及基于用户load/store/remove回调（CAS语义）的版本化加密持久化、
加密备份/恢复/迁移与防回滚。软件后端与 mock provider 均不声明密码机制；未支持的机制/生成/操作返回
`HHSM_ERR_NOT_SUPPORTED`，不伪装支持有状态签名算法。

# 最小用法与约束

- 创建 `hhsm_runtime_config_t` 并调用 `hhsm_context_create`，通过 `hhsm_soft_provider_create` 或
  `hhsm_mock_provider_create` 注册 provider（也可使用 `hhsm_context_register_provider` 注册自定义接口表）。
- 软件后端先调用 `hhsm_token_init` 初始化令牌，再打开只读/读写会话并登录；对象操作需已登录的
  USER/SO 角色与对应读写权限，策略/用途/允许机制校验在所有入口强制执行。
- 私钥与秘密密钥默认敏感且永不可导出；明文导出仅允许非敏感公钥/证书/数据对象，密钥只能通过
  受策略保护的包装通道导出。对象句柄绑定会话与内部句柄代数，销毁前检查引用占用。
- 持久化配置通过 `hhsm_soft_config_t` 末尾追加字段提供加密口令、存储回调与键名；未配置时保持
  纯内存行为。持久化格式带版本、盐、nonce、AES-GCM认证与CAS generation，损坏/截断/错误口令/
  版本不符/回滚/写入失败均失败关闭并回滚内存状态。
- 备份/恢复使用独立口令派生密钥，支持槽位迁移与覆盖标志；目标槽位默认要求未初始化并通过
  generation防止旧备份回滚。所有存储/锁/时间/内存/审计回调均不在 HSM 内部锁持有时调用。
- 公共结构体带 `struct_size`，provider 接口表带 `abi_version`/`struct_size`，字段只允许追加。
- 后续可选的 PKCS#11 或动态 provider 装载必须使用组件提供的动态库抽象接口或用户传入的接口表，
  核心库不直接调用平台动态库接口。

可外部配置的宏定义如下:

| 宏定义 | 说明 | 备注 |
|---|---|---|
| `HHSM_PROVIDER_NAME_MAX` | provider 名称最大长度 | 默认 `64` |
| `HHSM_MANUFACTURER_MAX` | 厂商字符串长度 | 默认 `32` |
| `HHSM_MODEL_MAX` | 模型字符串长度 | 默认 `32` |
| `HHSM_VERSION_MAX` | 版本字符串长度 | 默认 `16` |
| `HHSM_LABEL_MAX` | 令牌标签长度 | 默认 `64` |
| `HHSM_DESCRIPTION_MAX` | 槽位描述长度 | 默认 `64` |
| `HHSM_OBJECT_LABEL_MAX` | 对象标签长度 | 默认 `64` |
| `HHSM_OBJECT_ID_MAX` | 对象ID字节长度上限 | 默认 `32` |
| `HHSM_OBJECT_MAX_MECHANISMS` | 单对象允许机制数量上限 | 默认 `8` |
| `HHSM_SOFT_MAX_SLOTS` | 软件后端最大槽位数 | 默认 `4` |
| `HHSM_SOFT_MAX_SESSIONS` | 软件后端最大会话数 | 默认 `32` |
| `HHSM_SOFT_MAX_OBJECTS` | 软件后端单令牌最大对象数 | 默认 `32` |
| `HHSM_SOFT_MAX_OBJECT_BYTES` | 软件后端单对象材料字节上限 | 默认 `2048` |
| `HHSM_SOFT_MAX_STATES` | 软件后端单令牌最大原子状态数 | 默认 `16` |
| `HHSM_SOFT_MAX_STATE_BYTES` | 软件后端原子状态blob字节上限 | 默认 `1024` |
| `HHSM_SOFT_PIN_MIN_LENGTH` | 默认 PIN 最小长度 | 默认 `4` |
| `HHSM_SOFT_PIN_MAX_LENGTH` | PIN 最大长度 | 默认 `64` |
| `HHSM_SOFT_PIN_MAX_TRIES` | 默认 PIN 最大失败次数 | 默认 `5` |
| `HHSM_SOFT_PIN_LOCKOUT_MS` | 默认 PIN 锁定时间 | 默认 `60000` ms |
| `HHSM_SOFT_PIN_FAILURE_DELAY_MS` | 默认 PIN 失败退避基数 | 默认 `0` ms |
| `HHSM_SOFT_SESSION_TIMEOUT_MS` | 默认会话空闲超时 | 默认 `300000` ms |
| `HHSM_SOFT_PIN_HASH_ITERATIONS` | 默认 PIN 哈希迭代次数 | 默认 `10000` |
| `HHSM_SOFT_PIN_SALT_LENGTH` | PIN 盐长度 | 默认 `16` |
| `HHSM_SOFT_PIN_HASH_LENGTH` | PIN 哈希长度 | 默认 `32` |
| `HHSM_SOFT_PERSIST_PASSPHRASE_MAX` | 持久化/备份口令最大长度 | 默认 `128` |
| `HHSM_SOFT_PERSIST_SALT_LENGTH` | 持久化/备份盐长度 | 默认 `16` |
| `HHSM_SOFT_PERSIST_NONCE_LENGTH` | 持久化/备份AEAD nonce长度 | 默认 `12` |
| `HHSM_SOFT_PERSIST_TAG_LENGTH` | 持久化/备份AEAD标签长度 | 默认 `16` |
| `HHSM_SOFT_PERSIST_KDF_ITERATIONS` | 默认持久化PBKDF2迭代次数 | 默认 `10000` |
| `HHSM_SOFT_PERSIST_KDF_ITERATIONS_MAX` | 允许的最大PBKDF2迭代次数 | 默认 `10000000` |
| `HHSM_STORAGE_KEY_MAX` | 持久化存储键最大长度 | 默认 `64` |
| `HHSM_MOCK_MAX_SLOTS` | mock provider 最大槽位数 | 默认 `8` |
| `HHSM_MOCK_MAX_SESSIONS` | mock provider 最大会话数 | 默认 `16` |
| `HHSM_MOCK_MAX_OPERATIONS` | mock provider 最大异步操作数 | 默认 `8` |
| `HHSM_MOCK_MAX_OBJECTS` | mock provider 单槽位最大对象数 | 默认 `16` |
| `HHSM_MEMORY_STORE_MAX_ENTRIES` | 内存存储默认最大条目数 | 默认 `16` |
| `HHSM_MEMORY_STORE_MAX_VALUE_BYTES` | 内存存储默认单条目最大字节数 | 默认 `262144` |
| `HHSM_MEMORY_STORE_MAX_KEY_LENGTH` | 内存存储键最大长度 | 默认 `HHSM_STORAGE_KEY_MAX` |

# 文件

- [hhsm.h](hhsm.h)：聚合公共头文件
- [hhsm_types.h](hhsm_types.h)：错误码、角色/能力/机制/对象枚举、公共配置宏与工具
- [hhsm_object.h](hhsm_object.h)：对象模型、属性/策略、句柄与原子状态接口
- [hhsm_store.h](hhsm_store.h)：存储回调、内存存储与加密备份恢复接口
- [hhsm_provider.h](hhsm_provider.h)：provider 接口表、运行时、会话/权限、令牌管理与异步契约
- [hhsm_soft.h](hhsm_soft.h)：软件参考后端配置（含可选持久化）与创建接口
- [hhsm_mock.h](hhsm_mock.h)：mock provider 配置、故障注入与创建接口
- [hhsm_internal.h](hhsm_internal.h)：内部辅助类型与回调辅助
- [hhsm_object_internal.h](hhsm_object_internal.h)：对象记录、句柄编码与策略辅助声明
- [hhsm_store_internal.h](hhsm_store_internal.h)：持久化格式与加密封装辅助声明
- [hhsm_runtime.c](hhsm_runtime.c)：运行时、provider 管理、会话/权限与异步操作实现
- [hhsm_runtime_object.c](hhsm_runtime_object.c)：对象/原子状态句柄与备份恢复公共接口实现
- [hhsm_object.c](hhsm_object.c)：属性规范化、策略校验、查找与密钥包装实现
- [hhsm_store.c](hhsm_store.c)：内存存储与持久化AEAD/KDF封装实现
- [hhsm_soft.c](hhsm_soft.c)：软件参考后端实现（令牌/对象/持久化/备份/状态）
- [hhsm_mock.c](hhsm_mock.c)：mock provider 实现（含对象策略与故障注入）
