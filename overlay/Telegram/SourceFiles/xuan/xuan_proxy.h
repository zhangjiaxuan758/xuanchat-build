// 小轩通讯 · 管理员代理核心（纯 UDP / hysteria2）
// 与安卓端 XuanV2Ray.java / XuanRoutingManager.java 协议一致。
// 仅 hysteria2(UDP/QUIC) 出站，非 hysteria2 节点一律拒绝，绝不用 TCP 兜底。
#pragma once

#include <string>

namespace xuan {

struct ProxyNode {
    std::string address;
    int port = 443;
    std::string id;                 // hysteria2 password(uuid)
    std::string protocol;           // hysteria2 / hy2
    std::string network;            // hysteria2
    std::string sni;
    std::string pinSHA256;
    std::string mport;
    bool valid() const { return !address.empty() && !id.empty() && isHysteria2(); }
    bool isHysteria2() const;
};

static constexpr int kAdminSocksPort = 10860;

// 内置固定节点兜底（破解「冷启动直连拉不通节点/密钥」的鸡生蛋问题，与安卓端一致）
std::string builtinAdminNodeJson();

// 解析服务端下发的节点 JSON（getproxyconfig.enc 解密后）
ProxyNode parseNode(const std::string &json);

// 生成 sing-box JSON：本地 SOCKS5 127.0.0.1:10860 + 单个 hysteria2(UDP) outbound
// 非 hysteria2 返回空串（由路由层回落直连，绝不用 TCP 兜底）
std::string buildSingBoxConfig(const ProxyNode &node);

// 探测本地 SOCKS5 是否完成握手（发送 05 01 00，期望 05 00）
bool waitForLocalSocksReady(int port, long timeoutMs);

// 经本地 SOCKS5 做端到端转发探测（https://www.google.com/generate_204）
bool probeViaAdminProxy(int port, long timeoutMs);

} // namespace xuan
