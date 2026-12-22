// 小轩通讯 · 桌面端动态路径客户端核心实现
#include "xuan_core.h"

#include <openssl/bio.h>
#include <openssl/ec.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/opensslv.h>
#include <openssl/pem.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

namespace xuan {

static const char *kHost = "tongxun.jrr.lol";
static const char *kAltHost = "telegramdaili.jrr.lol";
static const char *kUa = "XuanClient/2 (com.xuan.telegram)";
static const char *kPkg = "com.xuan.telegram";
static const char *kName = "小轩通讯";
// 与服务端 trusted.json 白名单一致（与安卓端同一签名信任链）
static const char *kSign = "bc66f3edaf98c27b490e1b5a86496a30c3aedac5d3fa80428edcb633e3772fd9";
// bootkey 验签公钥（ECDSA P-256 SPKI，非秘密，与安卓端 XuanPaths.KEY_PUB_SPKI 一致）
static const char *kKeyPubSpki =
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAE88nLS88mTRGL0JzM3Zafj/GCgldjJkUr6OPRt4pCCLcRj6mezeINeidT/bSb86nSSo2DbJpsZaZo2pQGPK+jeg==";
static const char *kHmacAlgs[] = {"sha256", "sha384", "sha512", "sha3-256"};
static const int64_t kWinMs = 30000;
static const int64_t kKeyTtlMs = 6 * 60 * 60 * 1000LL;

static int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

static std::string toLower(std::string s) {
    for (auto &c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

std::string b64uEncode(const std::string &raw) {
    static const char *tbl = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    int val = 0, valb = -6;
    for (unsigned char c : raw) {
        val = (val << 8) + c;
        valb += 8;
        while (valb >= 0) {
            out.push_back(tbl[(val >> valb) & 0x3F]);
            valb -= 6;
        }
    }
    if (valb > -6) out.push_back(tbl[((val << 8) >> (valb + 8)) & 0x3F]);
    return out;
}

std::string b64uDecode(const std::string &s) {
    static const char *alphabet =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    static int8_t dec[256];
    static bool inited = false;
    if (!inited) {
        std::memset(dec, -1, sizeof(dec));
        for (int i = 0; i < 64; i++) dec[(unsigned char)alphabet[i]] = (int8_t)i;
        inited = true;
    }
    std::string out;
    int val = 0, valb = -8;
    for (unsigned char c : s) {
        if (c == '=') break;
        if (dec[c] == -1) return "";
        val = (val << 6) + dec[c];
        valb += 6;
        if (valb >= 0) {
            out.push_back((char)((val >> valb) & 0xFF));
            valb -= 8;
        }
    }
    return out;
}

static const EVP_MD *evpMd(const std::string &alg) {
    std::string a = toLower(alg);
    if (a == "sha384") return EVP_sha384();
    if (a == "sha512") return EVP_sha512();
    if (a == "sha3-256" || a == "sha3_256") return EVP_sha3_256();
    return EVP_sha256();
}

std::string hmac(const std::string &data, const std::string &key, const std::string &alg) {
    const EVP_MD *md = evpMd(alg);
    unsigned char buf[EVP_MAX_MD_SIZE];
    unsigned int len = 0;
    if (!HMAC(md, key.data(), (int)key.size(),
              (const unsigned char *)data.data(), data.size(), buf, &len)) {
        return "";
    }
    return std::string((char *)buf, len);
}

std::string aesGcmDecrypt(const std::string &encB64, const std::string &key) {
    std::string all = b64uDecode(encB64);
    if (all.size() < 28) return "";
    std::string iv = all.substr(0, 12);
    std::string tag = all.substr(12, 16);
    std::string ct = all.substr(28);

    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return "";
    std::string out;
    bool ok = false;
    do {
        if (EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1) break;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, 12, nullptr) != 1) break;
        if (EVP_DecryptInit_ex(ctx, nullptr, nullptr,
                               (const unsigned char *)key.data(),
                               (const unsigned char *)iv.data()) != 1) break;
        std::vector<unsigned char> plain(ct.size() + 16);
        int outl = 0, total = 0;
        if (EVP_DecryptUpdate(ctx, plain.data(), &outl,
                              (const unsigned char *)ct.data(), (int)ct.size()) != 1) break;
        total = outl;
        if (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, 16, (void *)tag.data()) != 1) break;
        if (EVP_DecryptFinal_ex(ctx, plain.data() + total, &outl) != 1) break;
        total += outl;
        out.assign((char *)plain.data(), total);
        ok = true;
    } while (false);
    EVP_CIPHER_CTX_free(ctx);
    return ok ? out : "";
}

bool verifyBootkeySig(const std::string &body, const std::string &sigB64u, const std::string &pubSpkiB64) {
    // 公钥为裸 base64 编码的 SPKI DER（含 +/，需转 base64url 后解码）
    std::string b64u;
    for (char c : pubSpkiB64) {
        if (c == '+') b64u += '-';
        else if (c == '/') b64u += '_';
        else if (c != '=') b64u += c;
    }
    std::string der = b64uDecode(b64u);
    const unsigned char *p = (const unsigned char *)der.data();
    EVP_PKEY *pkey = d2i_PUBKEY(nullptr, &p, (long)der.size());
    if (!pkey) return false;
    // 服务端 openssl_sign 输出 DER 编码签名
    std::string sig = b64uDecode(sigB64u);
    EVP_MD_CTX *mdctx = EVP_MD_CTX_new();
    bool ok = false;
    if (mdctx) {
        if (EVP_DigestVerifyInit(mdctx, nullptr, EVP_sha256(), nullptr, pkey) == 1 &&
            EVP_DigestVerifyUpdate(mdctx, body.data(), body.size()) == 1 &&
            EVP_DigestVerifyFinal(mdctx, (const unsigned char *)sig.data(), sig.size()) == 1) {
            ok = true;
        }
        EVP_MD_CTX_free(mdctx);
    }
    EVP_PKEY_free(pkey);
    return ok;
}

static std::string jsonEscape(const std::string &s) {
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

std::string jsonString(const std::string &json, const std::string &key) {
    std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return "";
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return "";
    pos = json.find_first_not_of(" \t\r\n", pos + 1);
    if (pos == std::string::npos || json[pos] != '"') return "";
    pos++;
    std::string out;
    for (size_t i = pos; i < json.size(); i++) {
        char c = json[i];
        if (c == '\\' && i + 1 < json.size()) {
            char n = json[i + 1];
            if (n == 'n') out += '\n';
            else if (n == 'r') out += '\r';
            else if (n == 't') out += '\t';
            else out += n;
            i++;
        } else if (c == '"') {
            break;
        } else {
            out += c;
        }
    }
    return out;
}

bool jsonBool(const std::string &json, const std::string &key, bool def) {
    std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return def;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return def;
    pos = json.find_first_not_of(" \t\r\n", pos + 1);
    if (pos == std::string::npos) return def;
    if (json.compare(pos, 4, "true") == 0) return true;
    if (json.compare(pos, 5, "false") == 0) return false;
    return def;
}

int jsonInt(const std::string &json, const std::string &key, int def) {
    std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return def;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return def;
    pos = json.find_first_not_of(" \t\r\n", pos + 1);
    if (pos == std::string::npos) return def;
    return std::atoi(json.c_str() + pos);
}

const char *Client::host() { return kHost; }
const char *Client::altHost() { return kAltHost; }
const char *Client::userAgent() { return kUa; }

Client::Client(std::string platform, HttpFn http)
    : platform_(toLower(std::move(platform))), http_(std::move(http)) {
    if (platform_ != "android" && platform_ != "windows" &&
        platform_ != "macos" && platform_ != "linux") {
        platform_ = "android";
    }
    // 安卓无前缀保持与线上 1.7.35 字节级兼容；其余三端加平台路径段
    platformPrefix_ = (platform_ == "android") ? "" : ("/" + platform_);
}

void Client::setIdentity(std::string uid, std::string model) {
    uid_ = std::move(uid);
    model_ = std::move(model);
}

bool Client::ensureKeyring(bool force) {
    if (!force && keyReady_ && (nowMs() - keyLoadedMs_) < kKeyTtlMs) return true;
    const std::string hosts[] = {kHost, kAltHost};
    for (const std::string &h : hosts) {
        HttpRequest req;
        req.url = std::string("https://") + h + "/?p=/bootkey";
        req.userAgent = kUa;
        req.timeoutMs = 10000;
        HttpResponse resp = http_(req);
        if (resp.status != 200 || resp.body.empty()) continue;
        std::string k = jsonString(resp.body, "k");
        std::string sig = jsonString(resp.body, "sig2");
        std::string alg = jsonString(resp.body, "alg");
        if (k.empty() || sig.empty() || alg != "ES256") continue;
        if (!verifyBootkeySig(k, sig, kKeyPubSpki)) continue;
        std::string proof = jsonString(k, "proof");
        std::string cipher = jsonString(k, "cipher");
        if (proof.empty() || cipher.empty()) continue;
        proofKey_ = proof;
        cipherKey_ = cipher;
        keyLoadedMs_ = nowMs();
        keyReady_ = true;
        return true;
    }
    return false; // fail-closed
}

std::string Client::buildProof(long long win) const {
    if (proofKey_.empty()) return "";
    const int n = (int)(sizeof(kHmacAlgs) / sizeof(kHmacAlgs[0]));
    std::string alg = kHmacAlgs[((win % n) + n) % n]; // 用户端偏移 0

    std::string nonce;
    static const char *hex = "0123456789abcdef";
    uint64_t r = (uint64_t)nowMs() ^ ((uint64_t)(uintptr_t)this << 17);
    for (int i = 0; i < 32; i++) {
        r = r * 6364136223846793005ULL + 1442695040888963407ULL;
        nonce += hex[(r >> 60) & 0xF];
    }
    std::string payload = "{";
    payload += "\"pkg\":\"" + jsonEscape(kPkg) + "\",";
    payload += "\"name\":\"" + jsonEscape(kName) + "\",";
    payload += "\"sign\":\"" + jsonEscape(kSign) + "\",";
    payload += "\"ua\":\"" + jsonEscape(kUa) + "\",";
    if (!uid_.empty()) payload += "\"uid\":\"" + jsonEscape(uid_) + "\",";
    if (!model_.empty()) payload += "\"model\":\"" + jsonEscape(model_) + "\",";
    payload += "\"ts\":" + std::to_string((long long)std::time(nullptr)) + ",";
    payload += "\"nonce\":\"" + nonce + "\",";
    payload += "\"win\":" + std::to_string(win) + ",";
    payload += "\"alg\":\"" + alg + "\"";
    payload += "}";
    std::string b64 = b64uEncode(payload);
    std::string sig = b64uEncode(hmac(b64, proofKey_, alg));
    return b64 + "." + sig;
}

bool Client::refresh() {
    if (!ensureKeyring()) return false;
    int64_t now = nowMs();
    long long win = now / kWinMs;
    if (manifestReady_ && cachedWin_ == win && (now - cachedAtMs_) < kWinMs) return true;

    const std::string hosts[] = {kHost, kAltHost};
    for (const std::string &h : hosts) {
        HttpRequest req;
        // 平台根引导：/windows/  -> 服务端 platform()=windows，manifest 内下发 windows 专属动态路径
        req.url = std::string("https://") + h + platformPrefix_ + "/";
        req.userAgent = kUa;
        req.proof = buildProof(win);
        req.timeoutMs = 12000;
        HttpResponse resp = http_(req);
        if (resp.status != 200 || resp.body.empty()) continue;
        std::string enc = jsonString(resp.body, "m");
        if (enc.empty()) continue;
        std::string plain = aesGcmDecrypt(enc, cipherKey_);
        if (plain.empty()) continue;
        Manifest m;
        m.platform = jsonString(plain, "plat");
        if (m.platform.empty()) m.platform = platform_;
        m.uPath = jsonString(plain, "u");
        m.aPath = jsonString(plain, "a");
        m.dPath = jsonString(plain, "d");
        m.tu = jsonString(plain, "tu");
        m.ta = jsonString(plain, "ta");
        m.td = jsonString(plain, "td");
        m.trusted = jsonBool(plain, "trusted", false);
        m.win = jsonInt(plain, "win", 0);
        m.kw = jsonInt(plain, "kw", 0);
        if (m.uPath.empty() || m.tu.empty()) continue;
        manifest_ = m;
        manifestReady_ = true;
        cachedWin_ = win;
        cachedAtMs_ = now;
        return true;
    }
    return false;
}

std::string Client::decrypt(const std::string &encB64) const {
    return aesGcmDecrypt(encB64, cipherKey_);
}

std::string Client::url(const std::string &action) const {
    if (!manifestReady_) return "";
    std::string u = std::string("https://") + kHost + platformPrefix_ +
                    "/" + manifest_.uPath + "/" + manifest_.tu + "/" + action;
    return u;
}

HttpResponse Client::get(const std::string &action, int timeoutMs) {
    if (!refresh()) return HttpResponse{0, ""};
    HttpRequest req;
    req.url = url(action);
    req.userAgent = kUa;
    req.proof = buildProof(nowMs() / kWinMs);
    req.timeoutMs = timeoutMs;
    return http_(req);
}

HttpResponse Client::post(const std::string &action, const std::string &contentType,
                          const std::string &body, int timeoutMs) {
    if (!refresh()) return HttpResponse{0, ""};
    HttpRequest req;
    req.url = url(action);
    req.method = "POST";
    req.userAgent = kUa;
    req.proof = buildProof(nowMs() / kWinMs);
    req.contentType = contentType;
    req.body = body;
    req.timeoutMs = timeoutMs;
    return http_(req);
}

} // namespace xuan
