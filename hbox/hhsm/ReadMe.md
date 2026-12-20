# 说明

`hhsm` 提供纯 C 的 HSM 公共 API、provider 运行时与内置软件参考后端基础，默认不依赖硬件、
外部库或 pthread。约定统一使用不透明句柄与 `HHSM_*` 前缀，避开既有 SM2/SM3/SM4 算法命名。

当前实现覆盖 provider 注册/注销/选择、槽位/令牌/能力查询、会话打开/关闭、角色（SO/用户/访客）
登录/登出与权限检查、令牌初始化/注销/工厂重置、SO/用户 PIN 管理、PIN 失败延迟与锁定、
可注入锁/时间/内存/审计回调，以及可选的异步提交/轮询/取消/等待/超时契约。软件参考后端与
mock provider 均不声明密码机制或对象存储能力；未支持的 provider 操作返回 `HHSM_ERR_NOT_SUPPORTED`。

# 最小用法与约束

- 创建 `hhsm_runtime_config_t` 并调用 `hhsm_context_create`，通过
  `hhsm_soft_provider_create` 或 `hhsm_mock_provider_create` 注册 provider（也可使用
  `hhsm_context_register_provider` 注册自定义接口表）。
- 软件后端先调用 `hhsm_token_init` 初始化令牌，再打开只读/读写会话并登录；
  `hhsm_token_uninit`/`hhsm_token_factory_reset` 会清除令牌秘密并关闭该令牌所有会话。
- 会话句柄绑定provider生成的会话ID，令牌重置后旧句柄不会访问复用的会话槽位。
- 错误码按失败关闭处理，错误字符串与审计事件不包含 PIN、密钥或明文；PIN 只保存加盐
  PBKDF2-HMAC-SHA256 校验值，失败/销毁路径对临时缓冲与内部状态执行安全清零。
- 所有用户回调（锁/时间/内存/审计）均不得在 HSM 内部锁持有时被调用；审计回调允许重入
  查询类接口，但不应用于修改同一操作的状态。
- 同步 provider 可不声明 `HHSM_CAP_ASYNC`；对其提交异步操作必须返回 `HHSM_ERR_NOT_SUPPORTED`。
- 预留给后续对象/持久化/机制扩展；后续可选的 PKCS#11 或动态 provider 装载必须使用
  组件提供的动态库抽象接口或用户传入的接口表，核心库不直接调用平台动态库接口。
- 公共结构体带 `struct_size`，provider 接口表带 `abi_version`/`struct_size`，字段只允许追加。

可外部配置的宏定义如下:

| 宏定义 | 说明 | 备注 |
|---|---|---|
| `HHSM_PROVIDER_NAME_MAX` | provider 名称最大长度 | 默认 `64` |
| `HHSM_MANUFACTURER_MAX` | 厂商字符串长度 | 默认 `32` |
| `HHSM_MODEL_MAX` | 模型字符串长度 | 默认 `32` |
| `HHSM_VERSION_MAX` | 版本字符串长度 | 默认 `16` |
| `HHSM_LABEL_MAX` | 令牌标签长度 | 默认 `64` |
| `HHSM_DESCRIPTION_MAX` | 槽位描述长度 | 默认 `64` |
| `HHSM_SOFT_MAX_SLOTS` | 软件后端最大槽位数 | 默认 `4` |
| `HHSM_SOFT_MAX_SESSIONS` | 软件后端最大会话数 | 默认 `32` |
| `HHSM_SOFT_PIN_MIN_LENGTH` | 默认 PIN 最小长度 | 默认 `4` |
| `HHSM_SOFT_PIN_MAX_LENGTH` | PIN 最大长度 | 默认 `64` |
| `HHSM_SOFT_PIN_MAX_TRIES` | 默认 PIN 最大失败次数 | 默认 `5` |
| `HHSM_SOFT_PIN_LOCKOUT_MS` | 默认 PIN 锁定时间 | 默认 `60000` ms |
| `HHSM_SOFT_PIN_FAILURE_DELAY_MS` | 默认 PIN 失败退避基数 | 默认 `0` ms |
| `HHSM_SOFT_SESSION_TIMEOUT_MS` | 默认会话空闲超时 | 默认 `300000` ms |
| `HHSM_SOFT_PIN_HASH_ITERATIONS` | 默认 PIN 哈希迭代次数 | 默认 `10000` |
| `HHSM_SOFT_PIN_SALT_LENGTH` | PIN 盐长度 | 默认 `16` |
| `HHSM_SOFT_PIN_HASH_LENGTH` | PIN 哈希长度 | 默认 `32` |
| `HHSM_MOCK_MAX_SLOTS` | mock provider 最大槽位数 | 默认 `8` |
| `HHSM_MOCK_MAX_SESSIONS` | mock provider 最大会话数 | 默认 `16` |
| `HHSM_MOCK_MAX_OPERATIONS` | mock provider 最大异步操作数 | 默认 `8` |

# 文件

- [hhsm.h](hhsm.h)：聚合公共头文件
- [hhsm_types.h](hhsm_types.h)：错误码、角色/能力/机制/对象枚举、公共结构与回调类型
- [hhsm_provider.h](hhsm_provider.h)：provider 接口表、运行时、会话/权限、令牌管理与异步契约
- [hhsm_soft.h](hhsm_soft.h)：软件参考后端配置与创建接口
- [hhsm_mock.h](hhsm_mock.h)：mock provider 配置、故障注入与创建接口
- [hhsm_internal.h](hhsm_internal.h)：内部辅助类型与回调辅助
- [hhsm_runtime.c](hhsm_runtime.c)：运行时、provider 管理、会话/权限与异步操作实现
- [hhsm_soft.c](hhsm_soft.c)：软件参考后端实现
- [hhsm_mock.c](hhsm_mock.c)：mock provider 实现
