# 说明

DNS/mDNS查询工具，提供类似`nslookup`的单次查询功能。

每次运行只发送一次查询，不提供交互式命令行。查询参数全部从命令行读取。

# 用法

```text
hdns [选项] <name> [type]
```

| 选项 | 说明 | 默认值 |
| --- | --- | --- |
| `-m, --mdns` | 使用mDNS | 关闭 |
| `-S, --server <addr>` | DNS服务器地址 | `8.8.8.8`；mDNS为`224.0.0.251` |
| `-p, --server-port <port>` | DNS服务器端口 | `53`；mDNS为`5353` |
| `-B, --bind <addr>` | 本地绑定地址 | `0.0.0.0` |
| `-P, --bind-port <port>` | 本地绑定端口 | `0`；mDNS为`5353` |
| `-t, --type <type>` | 查询类型，可用`A`、`AAAA`、`PTR`、`TXT`、`SRV`、`CNAME`、`NS`、`MX`、`SOA`、`ANY`或数字 | `A` |
| `-c, --class <class>` | 查询类，可用`IN`、`CH`、`HS`、`NONE`、`ANY`或数字；mDNS支持`ANY`通配 | `IN` |
| `-Q, --qu` | mDNS查询设置QU位，请求单播响应 | 关闭 |
| `-w, --wait <ms>` | 接收超时（毫秒） | `2000` |
| `-H, --help` | 显示帮助 | |

查询类型也可作为第二个位置参数，例如`hdns example.com AAAA`。

# 示例

```sh
# 使用默认服务器查询A记录
hdns example.com

# 指定服务器查询AAAA记录
hdns -S 8.8.8.8 -p 53 -t AAAA example.com

# 查询PTR记录
hdns -t PTR 1.0.0.127.in-addr.arpa

# mDNS查询服务发现PTR记录
hdns -m -t PTR _http._tcp.local

# mDNS通配查询：qtype ANY、qclass ANY
hdns -m -t ANY -c ANY _http._tcp.local

# mDNS服务类型枚举
hdns -m -t PTR _services._dns-sd._udp.local

# mDNS请求单播响应（QU位）
hdns -m -Q -t PTR _http._tcp.local

# mDNS查询SRV记录，等待3秒
hdns -m -w 3000 -t SRV _http._tcp.local
```

# 说明

- DNS模式默认使用IPv4单播。
- mDNS模式会绑定5353端口并加入`224.0.0.251`组播组，发送一次查询后接收响应，直到超时。若系统已有mDNS服务占用5353端口，工具使用`SO_REUSEADDR`/`SO_REUSEPORT`共享端口。
- mDNS响应可能有多条，工具会在超时前持续打印。
- mDNS支持RFC6762通配查询：`-t ANY`、`-c ANY`或两者同时使用。
- 本工具不实现重传、交互输入与批量查询。
