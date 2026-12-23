// 小轩通讯 · 桌面端 Xuan 服务实现
#include "xuan_qt.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QCryptographicHash>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QUuid>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>

namespace xuan {

static std::string platformFromBuild() {
#ifdef XUAN_PLATFORM_WINDOWS
    return "windows";
#elif defined(XUAN_PLATFORM_MACOS)
    return "macos";
#elif defined(XUAN_PLATFORM_LINUX)
    return "linux";
#else
    return "android";
#endif
}

QtHttpBridge::QtHttpBridge(QObject *parent) : QObject(parent) {}

HttpFn QtHttpBridge::makeFn() {
    return [](const HttpRequest &req) -> HttpResponse {
        HttpResponse resp;
        QNetworkAccessManager nam;
        nam.setTransferTimeout(req.timeoutMs);
        // 更新下载等需要经本地 SOCKS5 10860；动态路径/节点引导直连（国内可直连域名）
        if (req.viaAdminProxy) {
            nam.setProxy(QNetworkProxy(QNetworkProxy::Socks5Proxy,
                                       QStringLiteral("127.0.0.1"), kAdminSocksPort));
        } else {
            nam.setProxy(QNetworkProxy::NoProxy);
        }
        QNetworkRequest qreq(QUrl(QString::fromStdString(req.url)));
        qreq.setHeader(QNetworkRequest::UserAgentHeader,
                       QString::fromStdString(req.userAgent));
        if (!req.proof.empty()) {
            qreq.setRawHeader("X-Xuan-Proof", QByteArray::fromStdString(req.proof));
        }
        qreq.setTransferTimeout(req.timeoutMs);
        qreq.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                          QNetworkRequest::NoLessSafeRedirectPolicy);

        QNetworkReply *reply = nullptr;
        if (req.method == "POST") {
            if (!req.contentType.empty()) {
                qreq.setHeader(QNetworkRequest::ContentTypeHeader,
                               QString::fromStdString(req.contentType));
            }
            reply = nam.post(qreq, QByteArray::fromStdString(req.body));
        } else {
            reply = nam.get(qreq);
        }

        QEventLoop loop;
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        QTimer::singleShot(req.timeoutMs + 1000, &loop, &QEventLoop::quit);
        loop.exec();

        if (reply->isFinished() && reply->error() == QNetworkReply::NoError) {
            resp.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            resp.body = reply->readAll().toStdString();
        } else {
            resp.status = 0;
        }
        reply->deleteLater();
        return resp;
    };
}

DesktopService *DesktopService::instance() {
    static DesktopService svc;
    return &svc;
}

DesktopService::DesktopService(QObject *parent)
    : QObject(parent), client_(platformFromBuild(), bridge_.makeFn()) {
    // 与安卓端 XuanIdentity 对齐：首次安装生成 32 位 hex uid 并持久化，
    // 写入 proof payload 供服务端按用户封禁/公告确认；机型为平台名。
    std::string dataDir = integrateDataDir();
    client_.setIdentity(loadOrCreateUid(dataDir), platformFromBuild());
    QSettings st(QString::fromStdString(dataDir) + QStringLiteral("/xuan.ini"),
                 QSettings::IniFormat);
    confirmedAnnounceVer_ = st.value(QStringLiteral("confirmed_ver"), 0).toInt();
    shownAnnounceVer_ = st.value(QStringLiteral("shown_ver"), 0).toInt();
    pendingAckAnnounceVer_ = st.value(QStringLiteral("pending_ack_ver"), 0).toInt();
    tick_.setInterval(15000); // 与安卓端 xuan-guard 心跳 15s 一致
    connect(&tick_, &QTimer::timeout, this, &DesktopService::tick);
    connect(&singBox_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this](int, QProcess::ExitStatus) {
        adminProxyRunning_ = false;
        clearMtprotoProxy();
    });
    socksProbe_.setInterval(250);
    connect(&socksProbe_, &QTimer::timeout, this, &DesktopService::onSocksProbe);
}

DesktopService::~DesktopService() {
    stopAdminProxy();
}

void DesktopService::start() {
    if (tick_.isActive()) return;
    tick_.start();
    // 首次心跳立即执行（后台线程，不阻塞登录页）
    QTimer::singleShot(1500, this, &DesktopService::tick);
}

std::string DesktopService::loadOrCreateUid(const std::string &dir) {
    QSettings s(QString::fromStdString(dir) + QStringLiteral("/xuan.ini"),
                QSettings::IniFormat);
    QString uid = s.value(QStringLiteral("uid")).toString();
    if (uid.isEmpty()) {
        uid = QString::fromLatin1(QUuid::createUuid().toRfc4122().toHex())
            + QString::fromLatin1(QUuid::createUuid().toRfc4122().toHex());
        uid = uid.left(32);
        s.setValue(QStringLiteral("uid"), uid);
        s.sync();
    }
    return uid.toStdString();
}

std::string DesktopService::tempSingBoxConfigPath() const {
    QDir d(QString::fromStdString(integrateDataDir()));
    return (d.filePath(QStringLiteral("xbox")) + QStringLiteral("/config.json")).toStdString();
}

void DesktopService::writeTempSingBoxConfig(const std::string &cfg) {
    QString path = QString::fromStdString(tempSingBoxConfigPath());
    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(cfg.data(), (qint64)cfg.size());
    }
}

void DesktopService::enableTemporaryLoginProxy() {
    // 与安卓端 XuanRoutingManager.enableTemporaryLoginProxy 一致：
    // 仅「未登录任何账号 + 无用户自建代理 + 未被服务端关闭 + 本次登录流程未开过」时生效。
    if (integrateHasLoggedInAccount()) return;
    if (integrateHasUserProxy()) return;
    if (adminDisabledByServer_) return;
    if (tempLoginProxyUsed_) return;
    tempLoginProxyUsed_ = true;
    tempLoginProxy_ = true;
    // 内置固定节点兜底：冷启动零网络/零密钥依赖，直接拉起内核让二维码请求走管理员代理
    ProxyNode node = parseNode(builtinAdminNodeJson());
    if (node.valid()) startAdminProxy(node);
    // 同时后台拉服务端最新节点覆盖（管理端切换节点立即生效）
    tick();
}

void DesktopService::clearTemporaryLoginProxy() {
    if (!tempLoginProxy_) return;
    tempLoginProxy_ = false;
    if (!integrateHasUserProxy()) {
        stopAdminProxy();
        clearMtprotoProxy();
    }
}

void DesktopService::tick() {
    // 后台线程执行，绝不阻塞 UI / 登录页
    std::thread([this]() {
        if (!client_.refresh()) return;
        // 离线点确定后补报 ackannounce（与安卓端 XuanNotice 一致）
        if (pendingAckAnnounceVer_ > 0) flushPendingAnnounceAck();
        // 1) 拉 config（公告 / 更新 / 订阅封禁 / 图标 / uiconfig）
        HttpResponse cfg = client_.get("config", 10000);
        if (cfg.status == 200 && !cfg.body.empty()) {
            QByteArray body(cfg.body.data(), (int)cfg.body.size());
            QMetaObject::invokeMethod(this, [this, body]() { onConfigFetched(body); },
                                      Qt::QueuedConnection);
        }
        // 2) 拉管理员代理节点（加密下发，仅选中节点）
        HttpResponse pc = client_.get("getproxyconfig", 10000);
        if (pc.status == 200 && !pc.body.empty()) {
            QByteArray body(pc.body.data(), (int)pc.body.size());
            bool enabled = jsonBool(pc.body, "enabled", false);
            QMetaObject::invokeMethod(this, [this, body, enabled]() {
                onProxyNodeFetched(body, enabled);
            }, Qt::QueuedConnection);
        }
    }).detach();
}

void DesktopService::onConfigFetched(const QByteArray &body) {
    std::string json(body.constData(), (size_t)body.size());
    lastConfig_ = body;

    // 封禁 / 熔断（与安卓端 XuanGuard.onConfig 完全一致）
    // 两通道独立封禁：优先读 banServer/banAdmin；旧服务端只给 banned 时两通道一起禁。
    bool lockdown = jsonBool(json, "lockdown", false);
    bool bs, ba;
    if (json.find("\"banServer\"") != std::string::npos
        && json.find("\"banAdmin\"") != std::string::npos) {
        bs = jsonBool(json, "banServer", false);
        ba = jsonBool(json, "banAdmin", false);
    } else {
        bool legacy = jsonBool(json, "banned", false);
        bs = legacy; ba = legacy;
    }
    serverBanned_ = bs;
    adminBanned_ = ba;
    adminDisabledByServer_ = (ba || lockdown);
    if (lockdown) {
        stopAdminProxy();
        clearMtprotoProxy();
        return;
    }
    reconcileBlock();

    // 登录成功后关闭首启临时管理员代理（回到用户原本状态）
    if (tempLoginProxy_ && integrateHasLoggedInAccount()) {
        clearTemporaryLoginProxy();
    }

    handleAnnounce(body);
    handleIcon(body);
    handleUiConfig(body);
    handleUpdate(body);

    Q_EMIT configReady(QString::fromStdString(jsonString(json, "notes")),
                     QString::fromStdString(jsonString(json, "v")),
                     jsonInt(json, "code", 0));
}

void DesktopService::reconcileBlock() {
    // 与安卓端 XuanGuard.reconcile 一致：任一通道封禁即停我方内核与 MTProto 代理，
    // 保留用户自建代理（clearMtprotoProxy 内部已判断）。
    if (serverBanned_ || adminBanned_) {
        stopAdminProxy();
        clearMtprotoProxy();
    }
}

void DesktopService::onProxyNodeFetched(const QByteArray &body, bool enabled) {
    std::string json(body.constData(), (size_t)body.size());
    int ver = jsonInt(json, "ver", 0);
    if (!enabled) {
        adminDisabledByServer_ = true;
        // 服务端明确关闭管理员代理：清缓存并停内核（内置兜底同时失效）
        if (!tempLoginProxy_) {
            stopAdminProxy();
            clearMtprotoProxy();
        }
        return;
    }
    adminDisabledByServer_ = false;
    if (serverBanned_ || adminBanned_) return; // 封禁期内不重启管理员代理
    std::string enc = jsonString(json, "enc");
    if (enc.empty()) return;
    std::string plain = client_.decrypt(enc);
    if (plain.empty()) return; // 密钥未就绪：不覆盖现有内核
    if (ver == lastAdminVer_ && adminProxyRunning_) return;
    lastAdminVer_ = ver;
    ProxyNode node = parseNode(plain);
    if (!node.valid()) return; // 非 hysteria2 节点一律拒绝
    startAdminProxy(node);
}

void DesktopService::startAdminProxy(const ProxyNode &node) {
    std::string cfg = buildSingBoxConfig(node);
    if (cfg.empty()) return;
    std::string bin = integrateSingBoxBinaryPath();
    if (bin.empty()) return;

    writeTempSingBoxConfig(cfg);
    if (singBox_.state() != QProcess::NotRunning) {
        singBox_.terminate();
        singBox_.waitForFinished(1500);
    }
    singBox_.start(QString::fromStdString(bin),
                   QStringList() << QStringLiteral("run") << QStringLiteral("-c")
                                 << QString::fromStdString(tempSingBoxConfigPath()));
    // 配置已在内存由 sing-box 读入，立即删除临时文件（节点参数不落盘明文）
    QFile::remove(QString::fromStdString(tempSingBoxConfigPath()));

    // 轮询等待本地 SOCKS5 完成握手，就绪后把 MTProto 指向 127.0.0.1:10860
    socksProbeLeft_ = 40; // 40 * 250ms = 10s
    socksProbe_.start();
}

void DesktopService::onSocksProbe() {
    if (waitForLocalSocksReady(kAdminSocksPort, 200)) {
        socksProbe_.stop();
        adminProxyRunning_ = true;
        applyMtprotoToLocalSocks();
        return;
    }
    if (--socksProbeLeft_ <= 0) {
        socksProbe_.stop();
        // 软信号：不放弃，交给 Telegram 自身重连与下次心跳重启
        adminProxyRunning_ = singBox_.state() == QProcess::Running;
    }
}

void DesktopService::applyMtprotoToLocalSocks() {
    integrateApplyMtprotoProxy("127.0.0.1", kAdminSocksPort);
}

void DesktopService::clearMtprotoProxy() {
    if (!integrateHasUserProxy()) integrateClearMtprotoProxy();
}

void DesktopService::stopAdminProxy() {
    socksProbe_.stop();
    if (singBox_.state() != QProcess::NotRunning) {
        singBox_.terminate();
        singBox_.waitForFinished(1500);
        if (singBox_.state() != QProcess::NotRunning) singBox_.kill();
    }
    adminProxyRunning_ = false;
}

void DesktopService::handleAnnounce(const QByteArray &configJson) {
    std::string json(configJson.constData(), (size_t)configJson.size());
    // announce 字段为对象：{"on":true,"ver":N,"text":"..."}
    size_t p = json.find("\"announce\"");
    if (p == std::string::npos) return;
    p = json.find('{', p);
    if (p == std::string::npos) return;
    // 提取 announce 对象（简单括号配对）
    int depth = 0;
    size_t end = p;
    for (; end < json.size(); ++end) {
        if (json[end] == '{') depth++;
        else if (json[end] == '}') { depth--; if (depth == 0) { end++; break; } }
    }
    std::string obj = json.substr(p, end - p);
    bool on = jsonBool(obj, "on", false);
    int ver = jsonInt(obj, "ver", 0);
    std::string text = jsonString(obj, "text");
    if (!on || ver <= 0 || text.empty() || ver <= confirmedAnnounceVer_
        || ver <= shownAnnounceVer_) return;
    // 与安卓端 XuanNotice 一致：弹窗记录 shown_ver，只有点「确定」才写
    // confirmed_ver 并上报 ackannounce（未点确定下次启动仍会弹）。
    shownAnnounceVer_ = ver;
    QSettings st(QString::fromStdString(integrateDataDir()) + QStringLiteral("/xuan.ini"),
                 QSettings::IniFormat);
    st.setValue(QStringLiteral("shown_ver"), ver);
    st.sync();
    integrateShowAnnounce(text, ver);
}

void DesktopService::ackAnnounce(int ver) {
    if (ver <= 0) return;
    std::string dir = integrateDataDir();
    QSettings st(QString::fromStdString(dir) + QStringLiteral("/xuan.ini"),
                 QSettings::IniFormat);
    if (ver > confirmedAnnounceVer_) confirmedAnnounceVer_ = ver;
    st.setValue(QStringLiteral("confirmed_ver"), confirmedAnnounceVer_);
    if (pendingAckAnnounceVer_ < ver) {
        pendingAckAnnounceVer_ = ver;
        st.setValue(QStringLiteral("pending_ack_ver"), pendingAckAnnounceVer_);
    }
    st.sync();
    // 后台线程上报；失败或离线时保留 pending_ack_ver，由心跳补报
    std::thread([this]() { flushPendingAnnounceAck(); }).detach();
}

void DesktopService::flushPendingAnnounceAck() {
    int ver = pendingAckAnnounceVer_;
    if (ver <= 0 || !client_.refresh()) return;
    HttpResponse resp = client_.post(
        "ackannounce", "application/x-www-form-urlencoded",
        "ver=" + std::to_string(ver), 8000);
    if (resp.status != 200) return;
    QMetaObject::invokeMethod(this, [this, ver]() {
        if (pendingAckAnnounceVer_ <= ver) {
            pendingAckAnnounceVer_ = 0;
            QSettings st(QString::fromStdString(integrateDataDir()) + QStringLiteral("/xuan.ini"),
                         QSettings::IniFormat);
            st.remove(QStringLiteral("pending_ack_ver"));
            st.sync();
        }
    }, Qt::QueuedConnection);
}

void DesktopService::handleIcon(const QByteArray &configJson) {
    std::string json(configJson.constData(), (size_t)configJson.size());
    size_t p = json.find("\"appicon\"");
    if (p == std::string::npos) return;
    std::string icon = jsonString(json.substr(p), "icon");
    if (icon.empty() || icon == lastIcon_.toStdString()) return;
    // 白名单校验（与服务端 APP_ICONS 一致）
    static const char *kIcons[] = {
        "DEFAULT","AQUA","PREMIUM","TURBO","NOX","MERIO","RAINBOW","SCHOOL","MUSHEEN",
        "SPACE","CLOUD","NEON","MATERIAL","SAKURA","AZURE","NEBULA","ROSA","FROST",
        "ASTRAL","AURORA","AURUM","NEONX","GLACIER","ROSEA","QUANTUM","PHOENIX",
        "ECLIPSE","JADE"
    };
    bool known = false;
    for (const char *k : kIcons) if (icon == k) { known = true; break; }
    if (!known) return;
    lastIcon_ = QString::fromStdString(icon);
    integrateSetAppIcon(icon);
}

void DesktopService::handleUiConfig(const QByteArray &configJson) {
    std::string json(configJson.constData(), (size_t)configJson.size());
    size_t p = json.find("\"uiconfig\"");
    if (p == std::string::npos) return;
    size_t s = json.find('{', p);
    if (s == std::string::npos) return;
    int depth = 0;
    size_t end = s;
    for (; end < json.size(); ++end) {
        if (json[end] == '{') depth++;
        else if (json[end] == '}') { depth--; if (depth == 0) { end++; break; } }
    }
    integrateSetUiConfig(json.substr(s, end - s));
}

void DesktopService::handleUpdate(const QByteArray &configJson) {
    std::string json(configJson.constData(), (size_t)configJson.size());
    int code = jsonInt(json, "code", 0);
    int cur = integrateAppVersionCode();
    if (code <= cur || code <= lastUpdateCode_) return;
    std::string dl = jsonString(json, "dl");
    std::string sha = jsonString(json, "sha256");
    qint64 size = jsonInt(json, "size", 0);
    if (dl.empty()) return;
    // config 接口的 dl 是安卓 APK；桌面端仅处理对应平台的安装包，避免误下载 APK
    auto toLower = [](std::string s) {
        for (auto &c : s) c = (char)std::tolower((unsigned char)c);
        return s;
    };
    std::string low = toLower(dl);
    const std::string plat = client_.platform();
    bool match = (plat == "windows" && low.find(".exe") != std::string::npos)
              || (plat == "macos" && low.find(".dmg") != std::string::npos)
              || (plat == "linux" && low.find(".tar.xz") != std::string::npos);
    if (!match) return;
    lastUpdateCode_ = code;
    maybeDownloadUpdate(QString::fromStdString(dl), QString::fromStdString(sha), code, size);
}

void DesktopService::maybeDownloadUpdate(const QString &url, const QString &sha256,
                                         int code, qint64 size) {
    // 后台线程下载，经本地 SOCKS5（若管理员代理开启），校验 SHA-256 后交系统打开安装包
    std::thread([this, url, sha256, code, size]() {
        HttpRequest req;
        req.url = url.toStdString();
        req.userAgent = Client::userAgent();
        req.timeoutMs = 60000;
        req.viaAdminProxy = adminProxyRunning_;
        HttpResponse resp = bridge_.makeFn()(req);
        if (resp.status != 200 || resp.body.empty()) return;
        if (size > 0 && (qint64)resp.body.size() != size) return;
        if (!sha256.isEmpty()) {
            // SHA-256 校验：与服务端 secure.sha256 交叉验证
            QByteArray digest = QCryptographicHash::hash(
                QByteArray(resp.body.data(), (int)resp.body.size()),
                QCryptographicHash::Sha256).toHex();
            if (QString::fromLatin1(digest).compare(sha256, Qt::CaseInsensitive) != 0) return;
        }
        QString dir = QString::fromStdString(integrateDataDir()) + QStringLiteral("/updates");
        QDir().mkpath(dir);
        QString path = dir + QStringLiteral("/XuanChat-update-") + QString::number(code) +
                       (url.endsWith(".exe") ? QStringLiteral(".exe")
                        : url.endsWith(".dmg") ? QStringLiteral(".dmg")
                                               : QStringLiteral(".tar.xz"));
        QFile f(path);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(resp.body.data(), (qint64)resp.body.size());
            f.close();
            QMetaObject::invokeMethod(QCoreApplication::instance(), [path]() {
                QDesktopServices::openUrl(QUrl::fromLocalFile(path));
            }, Qt::QueuedConnection);
        }
    }).detach();
}

} // namespace xuan
