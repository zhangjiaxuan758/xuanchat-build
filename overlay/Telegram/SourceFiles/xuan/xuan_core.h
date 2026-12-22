// 小轩通讯 · 桌面端动态路径客户端核心（Xuan Core）
// 与服务端 xuan.php.srv / 安卓端 XuanPaths.java 协议完全一致。
// 依赖：仅 C++17 + OpenSSL（libcrypto），HTTP 传输由外部注入，便于 Qt / libcurl 复用。
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace xuan {

struct HttpRequest {
    std::string url;
    std::string method = "GET";            // GET / POST
    std::string userAgent;
    std::string proof;                     // X-Xuan-Proof
    std::string contentType;
    std::string body;
    int timeoutMs = 12000;
    bool viaAdminProxy = false;            // 是否经本地 SOCKS5 10860（更新下载等）
};

struct HttpResponse {
    int status = 0;                        // HTTP 状态码，0 表示网络失败
    std::string body;
};

using HttpFn = std::function<HttpResponse(const HttpRequest &)>;

struct Manifest {
    std::string platform;                  // android / windows / macos / linux
    std::string uPath, aPath, dPath;       // 动态路径（各端不同）
    std::string tu, ta, td;                // 动态 token
    bool trusted = false;
    int win = 0;
    int kw = 0;
};

// 极简 JSON 取值（避免引入第三方 JSON 库；字段均为扁平字符串/布尔/整数）
std::string jsonString(const std::string &json, const std::string &key);
bool jsonBool(const std::string &json, const std::string &key, bool def = false);
int jsonInt(const std::string &json, const std::string &key, int def = 0);

class Client {
public:
    // platform: "android" | "windows" | "macos" | "linux"
    Client(std::string platform, HttpFn http);

    // 设备身份（与安卓端 XuanIdentity 对齐）：稳定 uid + 机型写入 proof payload，
    // 供服务端按用户封禁、公告确认与在线统计使用；未设置时 proof 不含这两个字段。
    void setIdentity(std::string uid, std::string model);

    // 拉取并验签 bootkey，取 proof/cipher 密钥（每 6 小时刷新）
    bool ensureKeyring(bool force = false);

    // 生成当前窗口 proof 头（算法随窗口轮换）
    std::string buildProof(long long win) const;

    // 刷新 manifest（根路径引导 + AES-256-GCM 解密）
    bool refresh();

    // 拼接业务接口 URL：https://tongxun.jrr.lol/<平台前缀>/<u>/<tu>/<action>
    std::string url(const std::string &action) const;

    // 带 proof 的 GET 业务接口
    HttpResponse get(const std::string &action, int timeoutMs = 12000);

    // 带 proof 的 POST 业务接口
    HttpResponse post(const std::string &action, const std::string &contentType,
                      const std::string &body, int timeoutMs = 15000);

    // 用当前 cipherKey 解密服务端加密载荷（getproxyconfig.enc 等）
    std::string decrypt(const std::string &encB64) const;
    bool keyReady() const { return keyReady_; }

    const Manifest &manifest() const { return manifest_; }
    bool ready() const { return keyReady_ && manifestReady_; }
    const std::string &platform() const { return platform_; }

    static const char *host();
    static const char *altHost();
    static const char *userAgent();

private:
    std::string platform_;                 // 平台 key
    std::string platformPrefix_;           // 路径前缀：android 为空，其余为 "/windows" 等
    std::string uid_;                      // 设备稳定 uid（proof payload）
    std::string model_;                    // 机型 / 平台（proof payload）
    HttpFn http_;

    std::string proofKey_;
    std::string cipherKey_;
    int64_t keyLoadedMs_ = 0;
    bool keyReady_ = false;

    Manifest manifest_;
    bool manifestReady_ = false;
    int64_t cachedWin_ = -1;
    int64_t cachedAtMs_ = 0;
};

// 加密工具（供单元测试 / 复用）
std::string b64uEncode(const std::string &raw);
std::string b64uDecode(const std::string &s);
std::string hmac(const std::string &data, const std::string &key, const std::string &alg);
std::string aesGcmDecrypt(const std::string &encB64, const std::string &key);
bool verifyBootkeySig(const std::string &body, const std::string &sigB64u, const std::string &pubSpkiB64);

} // namespace xuan
