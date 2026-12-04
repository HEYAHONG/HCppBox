# 说明

本组件实现 TLS 1.2 客户端与服务器端，网络读写通过非阻塞回调完成。

支持 RSA / ECDHE / X25519、RSA-PSS / EdDSA 证书认证、AES-CBC / AES-GCM / ChaCha20-Poly1305、Encrypt-then-MAC、证书链验证、RSA/ECDSA/RSA-PSS/EdDSA mTLS、ALPN、SNI、多服务器证书与证书存储、按客户端能力选择证书、自动链构建、Session ID / Session Ticket、OCSP stapling。

## 文件

- [htls.h](htls.h)：公共接口入口
- [htls_types.h](htls_types.h)：基础类型
- [htls_config.h](htls_config.h)：配置
- [htls.c](htls.c)：公共 API
- [htls_internal.h](htls_internal.h)：内部定义
- [htls_util.c](htls_util.c)：通用工具
- [htls_crypto.c](htls_crypto.c)：密码学与密钥派生
- [htls_certificate.c](htls_certificate.c)：证书处理
- [htls_certstore.c](htls_certstore.c)：证书存储与 SNI 选择
- [htls_record.c](htls_record.c)：记录层
- [htls_handshake.c](htls_handshake.c)：握手
- [htls_config.c](htls_config.c)：配置接口
- [htls_credentials.c](htls_credentials.c)：PEM 凭据
- [htls_session.c](htls_session.c)：会话缓存与票据
