// 自测：用 libcurl 注入 HTTP，连真实服务器验证四端协议
#include "xuan_core.h"
#include <curl/curl.h>
#include <cstdio>
#include <string>

static size_t writeCb(char *ptr, size_t size, size_t nmemb, void *userdata) {
    std::string *out = (std::string *)userdata;
    out->append(ptr, size * nmemb);
    return size * nmemb;
}

static xuan::HttpResponse curlHttp(const xuan::HttpRequest &req) {
    CURL *c = curl_easy_init();
    xuan::HttpResponse resp;
    if (!c) return resp;
    std::string ua = "User-Agent: " + req.userAgent;
    struct curl_slist *hdrs = nullptr;
    hdrs = curl_slist_append(hdrs, ua.c_str());
    if (!req.proof.empty()) {
        std::string pf = "X-Xuan-Proof: " + req.proof;
        hdrs = curl_slist_append(hdrs, pf.c_str());
    }
    if (!req.contentType.empty()) {
        std::string ct = "Content-Type: " + req.contentType;
        hdrs = curl_slist_append(hdrs, ct.c_str());
    }
    curl_easy_setopt(c, CURLOPT_URL, req.url.c_str());
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, hdrs);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, writeCb);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &resp.body);
    curl_easy_setopt(c, CURLOPT_TIMEOUT_MS, req.timeoutMs);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT_MS, req.timeoutMs);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 0L);
    if (req.method == "POST") {
        curl_easy_setopt(c, CURLOPT_POST, 1L);
        curl_easy_setopt(c, CURLOPT_POSTFIELDS, req.body.c_str());
        curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, (long)req.body.size());
    }
    CURLcode rc = curl_easy_perform(c);
    if (rc == CURLE_OK) {
        long code = 0;
        curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code);
        resp.status = (int)code;
    }
    curl_slist_free_all(hdrs);
    curl_easy_cleanup(c);
    return resp;
}

int main() {
    curl_global_init(CURL_GLOBAL_DEFAULT);
    const char *plats[] = {"android", "windows", "macos", "linux"};
    bool allOk = true;
    for (const char *p : plats) {
        xuan::Client cli(p, curlHttp);
        // 验证带 uid/model 的 proof（与桌面端 XuanIdentity 一致）
        cli.setIdentity("0123456789abcdef0123456789abcdef", p);
        bool kr = cli.ensureKeyring();
        bool rf = cli.refresh();
        printf("[%s] keyring=%d refresh=%d trusted=%d plat=%s u=%s\n",
               p, kr, rf, cli.manifest().trusted,
               cli.manifest().platform.c_str(),
               cli.manifest().uPath.empty() ? "" : cli.manifest().uPath.substr(0, 12).c_str());
        if (rf) {
            auto r = cli.get("config");
            printf("      config HTTP=%d notes=%.80s\n", r.status,
                   xuan::jsonString(r.body, "notes").c_str());
        }
        if (!kr || !rf) allOk = false;
    }
    curl_global_cleanup();
    printf("RESULT=%s\n", allOk ? "OK" : "FAIL");
    return allOk ? 0 : 1;
}
