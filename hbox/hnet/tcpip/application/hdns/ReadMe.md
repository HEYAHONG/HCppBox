# 说明

本目录主要用于辅助实现DNS与mDNS(DNS-SD)，由以下RFC描述：

- [RFC 1035](https://www.rfc-editor.org/rfc/rfc1035.html)：DNS基础
- [RFC 3596](https://www.rfc-editor.org/rfc/rfc3596.html)：AAAA记录
- [RFC 6891](https://www.rfc-editor.org/rfc/rfc6891.html)：EDNS(0)
- [RFC 6762](https://www.rfc-editor.org/rfc/rfc6762.html)：mDNS
- [RFC 6763](https://www.rfc-editor.org/rfc/rfc6763.html)：DNS-SD

DNS与mDNS使用相同的报文格式，mDNS主要使用组播地址与5353端口。DNS通常采用UDP协议，其按照包进行处理，每次用户均需要直接发送或者接收单个完整的包。本组件每次传入传出的数据也必须是一个完整的数据包。

# 报文

- 支持报文头部、域名（含压缩指针）、问题与资源记录的解析与打包。
- 打包时域名不使用压缩，解析时支持压缩指针。
- 提供一次性打包与增量打包（`hdns_packet_builder_*`）接口。

# 查询器(looker)

- 通过`hdns_looker_lookup`发起DNS查询，通过`hdns_looker_lookup_mdns`发起mDNS查询。
- 通过`hdns_looker_loop`处理响应，解析到的资源记录由`answer`回调处理。
- 每次有效响应递增响应计数，`answer`与`done`回调均传入当前响应序号（从1开始）。
- mDNS可接收多次响应；标准DNS响应完成后查询结束。
- 不包含重传与超时处理，由用户根据实际网络环境驱动`loop`。

mDNS扩展接口：

- `hdns_looker_lookup_mdns_class`：指定查询类，类可或上`HDNS_CLASS_UNICAST_RESPONSE`请求单播响应。
- `hdns_looker_lookup_mdns_any`：发送RFC6762通配查询（qtype ANY、qclass ANY）。
- `hdns_looker_lookup_mdns_services`：查询`_services._dns-sd._udp.<domain>`的服务类型枚举。
- 服务端可使用`hdns_question_match_record`判断问题是否匹配记录，支持qtype ANY与qclass ANY。

# 服务端

接收到查询数据包后，进行以下操作：

- 复制查询问题。
- 调用`answer`回调添加回答、权威与附加记录。回调可多次调用`hdns_packet_builder_add_record`，也可使用`hdns_packet_builder_add_records`一次添加多条记录。
- 发送响应数据包（默认设置权威回答标志，mDNS场景可调用`hdns_server_set_mdns`）。

# DNS与mDNS

两者报文格式与解析/打包过程相同，差异主要在协议行为：mDNS使用组播与5353端口、查询ID为0、响应不包含问题段、响应可多次发送，并使用QU位与cache-flush位。mDNS的ANY通配查询要求响应返回所有匹配记录。
