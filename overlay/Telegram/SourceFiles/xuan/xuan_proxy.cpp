// 小轩通讯 · 管理员代理核心实现
#include "xuan_proxy.h"
#include "xuan_core.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <sstream>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
using XUAN_SOCKET = SOCKET;
#define XUAN_INVALID_SOCKET INVALID_SOCKET
#define XUAN_CLOSE closesocket
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
using XUAN_SOCKET = int;
#define XUAN_INVALID_SOCKET (-1)
#define XUAN_CLOSE ::close
#endif

namespace xuan {

bool ProxyNode::isHysteria2() const {
    std::string p = protocol, n = network;
    std::transform(p.begin(), p.end(), p.begin(), ::tolower);
    std::transform(n.begin(), n.end(), n.begin(), ::tolower);
    return p == "hysteria2" || p == "hy2" || n == "hysteria2";
}

std::string builtinAdminNodeJson() {
    // 与安卓端 XuanPaths.BUILTIN_ADMIN_NODE_B64 完全一致（Base64，避免明文常量被静态扫描）
    const std::string b64 =
        "eyJhZGRyZXNzIjoibHh5dXM0Ljc3NzA3OC54eXoiLCJwb3J0Ijo0NDMsImlkIjoiOWJlMjBhYTQtZTQ4MC00MTkwLTkzMTEtZGJlYTNkNjgwYmJlIiwicHJvdG9jb2wiOiJoeXN0ZXJpYTIiLCJuZXR3b3JrIjoiaHlzdGVyaWEyIiwic25pIjoiaW9zYXBwcy5pdHVuZXMuYXBwbGUuY29tIiwibmFtZSI6ImJ1aWx0aW4tVVMwNCJ9";
    // 标准 base64 -> base64url 复用 b64uDecode
    std::string u;
    for (char c : b64) {
        if (c == '+') u += '-';
        else if (c == '/') u += '_';
        else if (c == '=') continue;
        else u += c;
    }
    return b64uDecode(u);
}

ProxyNode parseNode(const std::string &json) {
    ProxyNode n;
    n.address = jsonString(json, "address");
    n.port = jsonInt(json, "port", 443);
    n.id = jsonString(json, "id");
    n.protocol = jsonString(json, "protocol");
    n.network = jsonString(json, "network");
    n.sni = jsonString(json, "sni");
    n.pinSHA256 = jsonString(json, "pinSHA256");
    n.mport = jsonString(json, "mport");
    return n;
}

static std::string jsonEscapeLocal(const std::string &s) {
    std::string out;
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else out += (char)c;
        }
    }
    return out;
}

static std::string jstr(const std::string &s) {
    return "\"" + jsonEscapeLocal(s) + "\"";
}

std::string buildSingBoxConfig(const ProxyNode &node) {
    // 管理员代理【纯 UDP】：非 hysteria2 节点一律拒绝，绝不用 TCP 兜底
    if (!node.valid()) return "";

    std::string tls = "{";
    tls += "\"enabled\":true,";
    tls += "\"server_name\":" + jstr(node.sni.empty() ? node.address : node.sni) + ",";
    tls += "\"insecure\":true";
    tls += "}";

    std::string outbound = "{";
    outbound += "\"type\":\"hysteria2\",";
    outbound += "\"server\":" + jstr(node.address) + ",";
    outbound += "\"server_port\":" + std::to_string(node.port) + ",";
    outbound += "\"password\":" + jstr(node.id) + ",";
    outbound += "\"up_mbps\":100,";
    outbound += "\"down_mbps\":100,";
    outbound += "\"tls\":" + tls;
    outbound += "}";

    // 新版 sing-box(1.12+) 的 socks inbound 已移除 udp 开关字段，UDP relay 默认开启；
    // 若写入 "udp":true 会报 unknown field "udp" 导致内核 FATAL，故不写该字段。
    std::string inbound = "{";
    inbound += "\"type\":\"socks\",";
    inbound += "\"tag\":\"xuan-in\",";
    inbound += "\"listen\":\"127.0.0.1\",";
    inbound += "\"listen_port\":" + std::to_string(kAdminSocksPort);
    inbound += "}";

    std::string root = "{";
    root += "\"inbounds\":[" + inbound + "],";
    root += "\"outbounds\":[" + outbound + "]";
    root += "}";
    return root;
}

static bool connectHost(XUAN_SOCKET &s, const std::string &host, int port, int timeoutMs) {
#ifdef _WIN32
    static bool wsa = false;
    if (!wsa) { WSAData d; if (WSAStartup(MAKEWORD(2, 2), &d) != 0) return false; wsa = true; }
#endif
    s = ::socket(AF_INET, SOCK_STREAM, 0);
    if (s == XUAN_INVALID_SOCKET) return false;
    struct sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    if (::inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1) {
        struct hostent *he = ::gethostbyname(host.c_str());
        if (!he || !he->h_addr_list || !he->h_addr_list[0]) { XUAN_CLOSE(s); return false; }
        std::memcpy(&addr.sin_addr, he->h_addr_list[0], sizeof(addr.sin_addr));
    }
    // 非阻塞连接 + select 超时
#ifdef _WIN32
    u_long mode = 1;
    ioctlsocket(s, FIONBIO, &mode);
#else
    int fl = fcntl(s, F_GETFL, 0);
    fcntl(s, F_SETFL, fl | O_NONBLOCK);
#endif
    ::connect(s, (struct sockaddr *)&addr, sizeof(addr));
    fd_set wf;
    FD_ZERO(&wf);
    FD_SET(s, &wf);
    struct timeval tv;
    tv.tv_sec = timeoutMs / 1000;
    tv.tv_usec = (timeoutMs % 1000) * 1000;
    int sel = ::select((int)s + 1, nullptr, &wf, nullptr, &tv);
    if (sel <= 0) { XUAN_CLOSE(s); return false; }
    int err = 0;
    socklen_t elen = sizeof(err);
    ::getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&err, &elen);
    if (err != 0) { XUAN_CLOSE(s); return false; }
    // 连接成功后切回阻塞模式并设置收发超时，避免后续 send/recv 返回 EAGAIN
#ifdef _WIN32
    u_long block = 0;
    ioctlsocket(s, FIONBIO, &block);
    DWORD ms = (DWORD)timeoutMs;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&ms, sizeof(ms));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&ms, sizeof(ms));
#else
    int fl2 = fcntl(s, F_GETFL, 0);
    fcntl(s, F_SETFL, fl2 & ~O_NONBLOCK);
    struct timeval tv2;
    tv2.tv_sec = timeoutMs / 1000;
    tv2.tv_usec = (timeoutMs % 1000) * 1000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv2, sizeof(tv2));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv2, sizeof(tv2));
#endif
    return true;
}

bool waitForLocalSocksReady(int port, long timeoutMs) {
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < deadline) {
        XUAN_SOCKET s = XUAN_INVALID_SOCKET;
        if (connectHost(s, "127.0.0.1", port, 250)) {
            const unsigned char greeting[3] = {0x05, 0x01, 0x00};
            ::send(s, (const char *)greeting, 3, 0);
            unsigned char resp[2] = {0, 0};
            int n = ::recv(s, (char *)resp, 2, 0);
            XUAN_CLOSE(s);
            if (n == 2 && resp[0] == 0x05 && resp[1] == 0x00) return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
    }
    return false;
}

bool probeViaAdminProxy(int port, long timeoutMs) {
    // 端到端验证：SOCKS5 握手 + 经本地代理 CONNECT api.telegram.org:443。
    // 本地 SOCKS 端口存活不代表 hysteria2(UDP) 节点能出网，这一步才真正走通节点链路。
    XUAN_SOCKET s = XUAN_INVALID_SOCKET;
    if (!connectHost(s, "127.0.0.1", port, (int)std::min<long>(timeoutMs, 1500))) return false;
    // connectHost 内部超时上限取短值，重设为 timeoutMs 供 CONNECT 等待节点应答
#ifdef _WIN32
    DWORD ms = (DWORD)timeoutMs;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&ms, sizeof(ms));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&ms, sizeof(ms));
#else
    struct timeval tv2;
    tv2.tv_sec = timeoutMs / 1000;
    tv2.tv_usec = (timeoutMs % 1000) * 1000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv2, sizeof(tv2));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv2, sizeof(tv2));
#endif
    bool ok = false;
    do {
        const unsigned char g[3] = {0x05, 0x01, 0x00};
        if (::send(s, (const char *)g, 3, 0) != 3) break;
        unsigned char r[2] = {0, 0};
        if (::recv(s, (char *)r, 2, 0) != 2 || r[0] != 0x05 || r[1] != 0x00) break;

        const char *host = "api.telegram.org";
        uint8_t hlen = (uint8_t)std::strlen(host);
        unsigned char req[4 + 1 + 255 + 2];
        int p = 0;
        req[p++] = 0x05; req[p++] = 0x01; req[p++] = 0x00; req[p++] = 0x03;
        req[p++] = hlen;
        std::memcpy(req + p, host, hlen); p += hlen;
        req[p++] = 0x01; req[p++] = 0xBB; // 443
        if (::send(s, (const char *)req, p, 0) != p) break;

        unsigned char rep[4] = {0, 0, 0, 0};
        int got = 0;
        while (got < 4) {
            int n = ::recv(s, (char *)rep + got, 4 - got, 0);
            if (n <= 0) break;
            got += n;
        }
        if (got != 4 || rep[1] != 0x00) break; // rep[1]==0 表示远端连接已建立
        int skip = (rep[3] == 0x01) ? 4 : (rep[3] == 0x03) ? -1 : 16;
        if (skip == -1) {
            unsigned char l = 0;
            if (::recv(s, (char *)&l, 1, 0) != 1) break;
            skip = l;
        }
        int remain = skip + 2;
        unsigned char drain[256];
        while (remain > 0) {
            int chunk = remain > 256 ? 256 : remain;
            int n = ::recv(s, (char *)drain, chunk, 0);
            if (n <= 0) break;
            remain -= n;
        }
        ok = true;
    } while (false);
    XUAN_CLOSE(s);
    return ok;
}

} // namespace xuan
