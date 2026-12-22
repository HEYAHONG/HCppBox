# 说明

`hhsm` 提供纯 C 的 HSM 公共 API、provider 运行时、软件/mock 参考后端、可选 PKCS#11 适配后端，以及对象/持久化、对称/非对称、密钥协商/KEM/HPKE、后量子/有状态签名与密钥包装机制，并通过 `hx509_private_key_t` 支持 hx509 密钥句柄绑定、证书/CSR 签名及受策略保护的导入导出。默认不依赖硬件、外部库或 pthread，公共接口统一使用 `HHSM_*` 前缀与不透明句柄，未实现机制返回 `HHSM_ERR_NOT_SUPPORTED`。

备份导出/恢复仅允许具备 `HHSM_PERM_BACKUP` 权限的 SO 读写会话；通用原子状态接口拒绝密钥对象；PKCS#11 包装解包要求调用方模板完整指定策略并与信封元数据一致。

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
| `HHSM_SOFT_MAX_OBJECT_BYTES` | 软件后端单对象材料字节上限 | 默认 `65536` |
| `HHSM_SOFT_MAX_STATES` | 软件后端单令牌最大原子状态数 | 默认 `16` |
| `HHSM_SOFT_MAX_STATE_BYTES` | 软件后端原子状态blob字节上限 | 默认 `65536` |
| `HHSM_SOFT_MAX_MECHANISM_OPERATIONS` | 软件后端并发机制操作上下文上限 | 默认 `16` |
| `HHSM_MOCK_MAX_MECHANISM_OPERATIONS` | mock provider 并发机制操作上下文上限 | 默认 `16` |
| `HHSM_SOFT_MAX_HPKE_CONTEXTS` | 软件后端并发HPKE上下文上限 | 默认 `8` |
| `HHSM_MOCK_MAX_HPKE_CONTEXTS` | mock provider并发HPKE上下文上限 | 默认 `8` |
| `HHSM_MAX_DH_PARAM_BYTES` | 静态DH参数p/g/q字节上限 | 默认 `1024` |
| `HHSM_MECHANISM_MAX_INPUT_LENGTH` | 单次机制输入/缓冲长度上限 | 默认 `1048576` |
| `HHSM_MECHANISM_MAX_OUTPUT_LENGTH` | 单次机制输出长度上限 | 默认 `1048576` |
| `HHSM_MECHANISM_MAX_AAD_LENGTH` | AEAD AAD 长度上限 | 默认 `1048576` |
| `HHSM_SOFT_PIN_MIN_LENGTH` | 默认 PIN 最小长度 | 默认 `4` |
| `HHSM_SOFT_PIN_MAX_LENGTH` | PIN 最大长度 | 默认 `64` |
| `HHSM_SOFT_PIN_MAX_TRIES` | 默认 PIN 最大失败次数 | 默认 `5` |
| `HHSM_SOFT_PIN_LOCKOUT_MS` | 默认 PIN 锁定时间 | 默认 `60000` ms |
| `HHSM_SOFT_PIN_FAILURE_DELAY_MS` | 默认 PIN 失败退避基数 | 默认 `0` ms |
| `HHSM_SOFT_SESSION_TIMEOUT_MS` | 默认会话空闲超时 | 默认 `300000` ms |
| `HHSM_SOFT_PIN_HASH_ITERATIONS` | 默认 PIN 哈希迭代次数 | 默认 `10000` |
| `HHSM_SOFT_PIN_HASH_ITERATIONS_MAX` | PIN 哈希迭代次数上限 | 默认 `10000000` |
| `HHSM_SOFT_PIN_SALT_LENGTH` | PIN 盐长度 | 默认 `16` |
| `HHSM_SOFT_PIN_HASH_LENGTH` | PIN 哈希长度 | 默认 `32` |
| `HHSM_SOFT_PERSIST_PASSPHRASE_MAX` | 持久化/备份口令最大长度 | 默认 `128` |
| `HHSM_SOFT_PERSIST_SALT_LENGTH` | 持久化/备份盐长度 | 默认 `16` |
| `HHSM_SOFT_PERSIST_NONCE_LENGTH` | 持久化/备份AEAD nonce长度 | 默认 `12` |
| `HHSM_SOFT_PERSIST_TAG_LENGTH` | 持久化/备份AEAD标签长度 | 默认 `16` |
| `HHSM_SOFT_PERSIST_KDF_ITERATIONS` | 默认持久化PBKDF2迭代次数 | 默认 `10000` |
| `HHSM_SOFT_PERSIST_KDF_ITERATIONS_MAX` | 允许的最大PBKDF2迭代次数 | 默认 `10000000` |
| `HHSM_PERSIST_MAX_PLAINTEXT_BYTES` | 持久化/备份明文长度上限 | 默认 `4194304` |
| `HHSM_STORAGE_KEY_MAX` | 持久化存储键最大长度 | 默认 `64` |
| `HHSM_MOCK_MAX_SLOTS` | mock provider 最大槽位数 | 默认 `8` |
| `HHSM_MOCK_MAX_SESSIONS` | mock provider 最大会话数 | 默认 `16` |
| `HHSM_MOCK_MAX_OPERATIONS` | mock provider 最大异步操作数 | 默认 `8` |
| `HHSM_MECHANISM_POLICY_DEFAULT` | 默认机制策略标志 | 默认 `0`；弱/旧算法默认关闭 |
| `HHSM_PKCS11_ENABLE` | 启用/禁用可选 PKCS#11 适配后端 | 默认 `0` |
| `HHSM_PKCS11_MAX_SLOTS` | PKCS#11 provider 缓存最大槽位数 | 默认 `16` |
| `HHSM_PKCS11_MAX_SESSIONS` | PKCS#11 provider 最大会话数 | 默认 `32` |
| `HHSM_PKCS11_MAX_OBJECTS` | PKCS#11 provider 单上下文最大对象映射数 | 默认 `128` |
| `HHSM_PKCS11_MAX_MECHANISM_OPERATIONS` | PKCS#11 provider 并发机制操作上下文上限 | 默认 `16` |
| `HHSM_PKCS11_MAX_MECHANISM_MAPS` | PKCS#11 provider 自定义机制映射条目上限 | 默认 `8` |
| `HHSM_MOCK_MAX_OBJECTS` | mock provider 单槽位最大对象数 | 默认 `16` |
| `HHSM_MEMORY_STORE_MAX_ENTRIES` | 内存存储默认最大条目数 | 默认 `16` |
| `HHSM_MEMORY_STORE_MAX_VALUE_BYTES` | 内存存储默认单条目最大字节数 | 默认 `1048576` |
| `HHSM_MEMORY_STORE_MAX_KEY_LENGTH` | 内存存储键最大长度 | 默认 `HHSM_STORAGE_KEY_MAX` |

## 真实 PKCS#11 模块测试

`hhsm_pkcs11_real_test` 可通过环境变量或同名 CMake 变量 `HHSM_PKCS11_REAL_MODULE` 指定真实 PKCS#11 模块；SoftHSM2 可使用临时 `SOFTHSM2_CONF` 自动初始化测试令牌。无可用模块、令牌或初始化权限时测试以退出码 77 明确跳过。
