// 小轩通讯 · 桌面端 Xuan 服务实现
#include "xuan_qt.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QCryptographicHash>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkProxy>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>
#include <openssl/crypto.h>
#include <QSettings>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <QUuid>

#include <chrono>
#include <future>
#include <thread>

namespace xuan {
namespace {

std::string platformFromBuild() {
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

void removeFileQuiet(const QString &path) {
    QFile f(path);
    if (f.exists()) f.remove();
}

// 服务端部分接口外层再做了一次 JSON 字符串编码（"{\"enabled\":true...}"），这里统一解包为普通 JSON 对象文本
QByteArray unwrapJsonBody(const QByteArray &raw) {
    const QByteArray t = raw.trimmed();
    if (t.startsWith('"')) {
        QJsonDocument d = QJsonDocument::fromJson(QByteArray("{\"v\":") + t + "}");
        if (d.isObject()) {
            const QJsonValue v = d.object().value(QStringLiteral("v"));
            if (v.isString()) return v.toString().toUtf8();
        }
    }
    return raw;
}

} // namespace

// ================= QtHttpBridge =================

QtHttpBridge::QtHttpBridge(QObject *parent)
    : QObject(parent), workerThread_(new QThread), httpContext_(new QObject) {
    httpContext_->moveToThread(workerThread_);
    workerThread_->start();
}

QtHttpBridge::~QtHttpBridge() {
    shutdown();
}

void QtHttpBridge::shutdown() {
    if (!workerThread_) return;
    if (httpContext_ && workerThread_->isRunning()
        && QThread::currentThread() != workerThread_) {
        QMetaObject::invokeMethod(httpContext_, [this]() {
            if (nam_) {
                delete nam_;
                nam_ = nullptr;
            }
        }, Qt::BlockingQueuedConnection);
    }
    workerThread_->quit();
    if (workerThread_->wait(3000)) {
        delete httpContext_;
        httpContext_ = nullptr;
        delete workerThread_;
        workerThread_ = nullptr;
    }
}

HttpFn QtHttpBridge::makeFn() {
    return [this](const HttpRequest &req) -> HttpResponse {
        HttpResponse resp;
        if (!httpContext_ || !workerThread_) return resp;
        if (QThread::currentThread() == workerThread_) {
            return performOnWorker(req);
        }
        auto promise = std::make_shared<std::promise<HttpResponse>>();
        std::future<HttpResponse> fut = promise->get_future();
        const bool queued = QMetaObject::invokeMethod(
            httpContext_,
            [this, req, promise]() {
                promise->set_value(performOnWorker(req));
            },
            Qt::QueuedConnection);
        if (!queued) return resp;
        if (fut.wait_for(std::chrono::milliseconds(req.timeoutMs + 8000))
            != std::future_status::ready) {
            return resp;
        }
        return fut.get();
    };
}

HttpResponse QtHttpBridge::performOnWorker(const HttpRequest &req) {
    HttpResponse resp;
    if (!httpContext_) return resp;
    if (!nam_) {
        nam_ = new QNetworkAccessManager(httpContext_);
    }
    if (req.viaAdminProxy) {
        nam_->setProxy(QNetworkProxy(QNetworkProxy::Socks5Proxy,
                                     QStringLiteral("127.0.0.1"), kAdminSocksPort));
    } else {
        nam_->setProxy(QNetworkProxy::NoProxy);
    }
    nam_->setTransferTimeout(req.timeoutMs);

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
        reply = nam_->post(qreq, QByteArray::fromStdString(req.body));
    } else {
        reply = nam_->get(qreq);
    }
    if (!reply) return resp;

    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    bool timedOut = false;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QObject::connect(&timer, &QTimer::timeout, &loop, [&]() {
        timedOut = true;
        reply->abort();
        loop.quit();
    });
    timer.start(req.timeoutMs + 2000);
    loop.exec();

    if (!timedOut && reply->isFinished() && reply->error() == QNetworkReply::NoError) {
        resp.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        resp.body = reply->readAll().toStdString();
    }
    reply->deleteLater();
    return resp;
}

// ================= DesktopService =================

DesktopService *DesktopService::instance() {
    static DesktopService svc;
    return &svc;
}

DesktopService::DesktopService(QObject *parent)
    : QObject(parent), client_(platformFromBuild(), bridge_.makeFn()) {
    QDir().mkpath(QString::fromStdString(integrateDataDir()));
    QDir().mkpath(xboxDir());

    const QString iniPath = QString::fromStdString(integrateDataDir())
        + QStringLiteral("/xuan.ini");
    {
        QSettings st(iniPath, QSettings::IniFormat);
        confirmedAnnounceVer_ = st.value(QStringLiteral("confirmed_ver"), 0).toInt();
        shownAnnounceVer_ = st.value(QStringLiteral("shown_ver"), 0).toInt();
        pendingAckAnnounceVer_ = st.value(QStringLiteral("pending_ack_ver"), 0).toInt();
    }
    client_.setIdentity(loadOrCreateUid(integrateDataDir()), platformFromBuild());

    tick_.setInterval(15000);
    connect(&tick_, &QTimer::timeout, this, [this]() { tick(); });

    socksProbe_.setInterval(250);
    connect(&socksProbe_, &QTimer::timeout, this, [this]() { onSocksProbe(); });

    watchdog_.setInterval(3000);
    connect(&watchdog_, &QTimer::timeout, this, [this]() { onWatchdog(); });

    singBox_.setProcessChannelMode(QProcess::SeparateChannels);
    connect(&singBox_, &QProcess::readyReadStandardOutput, this, [this]() {
        appendCoreLog(singBox_.readAllStandardOutput());
    });
    connect(&singBox_, &QProcess::readyReadStandardError, this, [this]() {
        appendCoreLog(singBox_.readAllStandardError());
    });
    connect(&singBox_, &QProcess::errorOccurred, this,
            [this](QProcess::ProcessError err) {
        Q_UNUSED(err);
        adminProxyRunning_ = false;
        socksProbe_.stop();
        lastCoreError_ = QStringLiteral("sing-box errorOccurred: ") + singBox_.errorString();
        if (!stopping_) {
            appendCoreLog(lastCoreError_.toUtf8() + "\n");
            clearMtprotoProxy();
        }
        writeStatus();
    });
    connect(&singBox_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this](int exitCode, QProcess::ExitStatus status) {
        // 主动 kill 时已被 QSignalBlocker 屏蔽；走到这里均为非预期退出
        lastExitCode_ = exitCode;
        adminProxyRunning_ = false;
        socksProbe_.stop();
        if (!stopping_) {
            const QString msg = QStringLiteral("sing-box exited unexpectedly, code=%1 status=%2")
                .arg(exitCode).arg(status == QProcess::NormalExit ? 0 : 1);
            appendCoreLog(msg.toUtf8() + "\n");
            lastCoreError_ = msg;
            clearMtprotoProxy();
        }
        removeFileQuiet(xboxDir() + QStringLiteral("/sing-box.pid"));
        writeStatus();
    });
}

DesktopService::~DesktopService() {
    // 析构发生在静态对象销毁阶段（QApplication / Core::App() 可能已析构），
    // 此处绝不再调用任何触碰 Core::App() 或写 status 的接口；代理解除已在 aboutToQuit 完成。
    stopping_ = true;
    tick_.stop();
    watchdog_.stop();
    socksProbe_.stop();
    ++probeGeneration_;
    stopProcessOnly();
    removeFileQuiet(tempSingBoxConfigPath());
    {
        std::unique_lock<std::mutex> lk(workersMtx_);
        workersCv_.wait_for(lk, std::chrono::seconds(5), [this]() { return workersActive_ == 0; });
    }
}

void DesktopService::spawnWorker(std::function<void()> fn) {
    {
        std::lock_guard<std::mutex> lk(workersMtx_);
        if (stopping_.load()) return;
        ++workersActive_;
    }
    std::thread([this, fn = std::move(fn)]() mutable {
        try { fn(); } catch (...) {}
        {
            std::lock_guard<std::mutex> lk(workersMtx_);
            --workersActive_;
        }
        workersCv_.notify_all();
    }).detach();
}

std::string DesktopService::loadOrCreateUid(const std::string &dir) {
    QSettings s(QString::fromStdString(dir) + QStringLiteral("/xuan.ini"),
                QSettings::IniFormat);
    QString uid = s.value(QStringLiteral("uid")).toString();
    if (uid.isEmpty() || uid.size() != 32) {
        uid = QString::fromLatin1(QUuid::createUuid().toRfc4122().toHex())
            + QString::fromLatin1(QUuid::createUuid().toRfc4122().toHex());
        uid = uid.left(32);
        s.setValue(QStringLiteral("uid"), uid);
        s.sync();
    }
    return uid.toStdString();
}

QString DesktopService::xboxDir() const {
    return QString::fromStdString(integrateDataDir()) + QStringLiteral("/xbox");
}

QString DesktopService::tempSingBoxConfigPath() const {
    return xboxDir() + QStringLiteral("/config.json");
}

void DesktopService::start() {
    if (started_) return;
    started_ = true;
    // 避免 OpenSSL atexit 在静态析构时清理全局状态而后台工作线程仍在使用（进程退出由 OS 回收）
    OPENSSL_init_crypto(OPENSSL_INIT_NO_ATEXIT, nullptr);

    // 1) 先应用离线内置简体中文（幂等，用户后续手动切换语言不会被覆盖）
    applyBundledChineseLanguage();

    // 2) 清理旧版崩溃/旧版逻辑残留的 127.0.0.1:10860 代理，避免进程未起时 MTProto 黑洞
    integrateClearStaleLocalProxy();

    // 3) 清理上一次异常退出遗留的孤儿 sing-box 进程
    cleanupOrphanCore();
    stopAdminProxy();

    // 4) 退出前同步停内核并恢复用户原代理，绝不留下指向死端口的代理配置
    connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit,
            this, [this]() {
        stopping_ = true;
        tick_.stop();
        watchdog_.stop();
        socksProbe_.stop();
        stopAdminProxy();
        clearMtprotoProxy();
        bridge_.shutdown();
    });

    watchdog_.start();
    tick_.start();
    QTimer::singleShot(400, this, [this]() { enableTemporaryLoginProxy(); });
    QTimer::singleShot(600, this, [this]() { tick(); });
    integrateSetAppIcon("DEFAULT");
    writeStatus();
}

void DesktopService::cleanupOrphanCore() {
    const QString pidPath = xboxDir() + QStringLiteral("/sing-box.pid");
    QFile f(pidPath);
    if (!f.open(QIODevice::ReadOnly)) return;
    const qint64 pid = QString::fromLatin1(f.readAll()).trimmed().toLongLong();
    f.close();
    if (pid <= 0) return;
#ifdef Q_OS_WIN
    QProcess::execute(QStringLiteral("taskkill"), QStringList()
        << QStringLiteral("/PID") << QString::number(pid)
        << QStringLiteral("/T") << QStringLiteral("/F"));
#else
    bool isSingBox = false;
#ifdef Q_OS_LINUX
    QFile cf(QStringLiteral("/proc/%1/cmdline").arg(pid));
    if (cf.open(QIODevice::ReadOnly)) {
        isSingBox = cf.readAll().contains("sing-box");
    }
#else
    QProcess p;
    p.start(QStringLiteral("ps"), QStringList() << QStringLiteral("-p")
            << QString::number(pid) << QStringLiteral("-o") << QStringLiteral("args="));
    if (p.waitForFinished(1500)) {
        isSingBox = p.readAllStandardOutput().contains("sing-box");
    }
#endif
    if (isSingBox) {
        QProcess::execute(QStringLiteral("kill"), QStringList()
            << QStringLiteral("-9") << QString::number(pid));
    }
#endif
    removeFileQuiet(pidPath);
}

bool DesktopService::shouldKeepProxyNow() const {
    if (stopping_ || adminDisabledByServer_ || serverBanned_ || adminBanned_) return false;
    if (integrateHasUserProxy()) return false;
    return tempLoginProxy_ || !integrateHasLoggedInAccount();
}

ProxyNode DesktopService::preferredNode(int &verOut, bool &isServerOut) const {
    if (hasServerNode_ && serverNode_.valid()) {
        verOut = serverNodeVer_;
        isServerOut = true;
        return serverNode_;
    }
    verOut = -1;
    isServerOut = false;
    return parseNode(builtinAdminNodeJson());
}

void DesktopService::enableTemporaryLoginProxy() {
    if (stopping_ || adminDisabledByServer_ || serverBanned_ || adminBanned_) return;
    if (integrateHasLoggedInAccount()) {
        if (tempLoginProxy_) clearTemporaryLoginProxy();
        return;
    }
    if (integrateHasUserProxy()) return;
    tempLoginProxy_ = true;

    if (singBox_.state() == QProcess::Starting || socksProbe_.isActive()) return;
    if (singBox_.state() == QProcess::Running) {
        if (healthRunning_.load()) return;
        if (adminProxyRunning_) {
            applyMtprotoToLocalSocks();
        } else {
            runHealthCheckAsync();
        }
        return;
    }
    // 进程未运行：冷却 6 秒后可重启（允许失败后恢复，不永久锁死）
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - lastStartMs_ < 6000) return;
    int ver = -1;
    bool isServer = false;
    const ProxyNode node = preferredNode(ver, isServer);
    triedFallbackNode_ = false;
    failStrikes_ = 0;
    startAdminProxy(node, ver);
}

void DesktopService::clearTemporaryLoginProxy() {
    tempLoginProxy_ = false;
    socksProbe_.stop();
    if (!integrateHasUserProxy()) {
        stopAdminProxy();
        clearMtprotoProxy();
    }
    writeStatus();
}

void DesktopService::onWatchdog() {
    if (stopping_) return;
    if (tempLoginProxy_ && integrateHasLoggedInAccount()) {
        clearTemporaryLoginProxy();
        return;
    }
    if (shouldKeepProxyNow() && singBox_.state() == QProcess::NotRunning) {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - lastStartMs_ >= 8000) {
            int ver = -1;
            bool isServer = false;
            const ProxyNode node = preferredNode(ver, isServer);
            triedFallbackNode_ = false;
            failStrikes_ = 0;
            startAdminProxy(node, ver);
        }
    }
}

void DesktopService::tick() {
    if (stopping_ || tickRunning_.exchange(true)) return;
    spawnWorker([this]() {
        bool cfgOk = false;
        QByteArray cfgBody;
        bool pcOk = false;
        bool pcEnabled = false;
        int pcVer = 0;
        QByteArray pcPlain;
        try {
            {
                std::lock_guard<std::mutex> lock(clientMtx_);
                client_.refresh();
                if (!stopping_.load()) {
                    HttpResponse cfg = client_.get("config", 8000);
                    if (cfg.status == 200 && !cfg.body.empty()) {
                        cfgBody = unwrapJsonBody(QByteArray(cfg.body.data(), (int)cfg.body.size()));
                        cfgOk = !cfgBody.isEmpty();
                    }
                }
                if (!stopping_.load()) {
                    HttpResponse pc = client_.get("getproxyconfig", 8000);
                    if (pc.status == 200 && !pc.body.empty()) {
                        const QByteArray unwrapped = unwrapJsonBody(QByteArray(pc.body.data(), (int)pc.body.size()));
                        const std::string js(unwrapped.constData(), (size_t)unwrapped.size());
                        pcOk = true;
                        pcEnabled = jsonBool(js, "enabled", false);
                        pcVer = jsonInt(js, "ver", 0);
                        const std::string enc = jsonString(js, "enc");
                        if (!enc.empty()) {
                            const std::string plain = client_.decrypt(enc);
                            pcPlain = QByteArray(plain.data(), (int)plain.size());
                        }
                    }
                }
            }
        } catch (...) {
            // 后台异常绝不外溢到主程序
        }
        if (stopping_.load()) {
            tickRunning_ = false;
            return;
        }
        const bool ok = QMetaObject::invokeMethod(this, [this, cfgOk, cfgBody, pcOk, pcEnabled, pcVer, pcPlain]() {
            if (!stopping_.load()) {
                if (cfgOk) onConfigFetched(cfgBody);
                if (pcOk) onProxyNodeFetched(pcPlain, pcEnabled, pcVer);
            }
            tickRunning_ = false;
        }, Qt::QueuedConnection);
        if (!ok) tickRunning_ = false;
    });
}

void DesktopService::onConfigFetched(const QByteArray &rawBody) {
    const QByteArray body = unwrapJsonBody(rawBody);
    const std::string json(body.constData(), (size_t)body.size());

    const bool lockdown = jsonBool(json, "lockdown", false);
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
    if (lockdown || bs || ba) {
        stopAdminProxy();
        clearMtprotoProxy();
        writeStatus();
        return;
    }
    reconcileBlock();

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
    if (serverBanned_ || adminBanned_) {
        stopAdminProxy();
        clearMtprotoProxy();
    }
}

void DesktopService::onProxyNodeFetched(const QByteArray &plain, bool enabled, int ver) {
    if (!enabled) {
        // 服务端明确关闭管理员代理：立即停内核并关闭首启临时兜底
        adminDisabledByServer_ = true;
        hasServerNode_ = false;
        stopAdminProxy();
        clearMtprotoProxy();
        writeStatus();
        return;
    }
    adminDisabledByServer_ = false;
    if (plain.isEmpty()) return;
    const std::string js(plain.constData(), (size_t)plain.size());
    ProxyNode node = parseNode(js);
    if (!node.valid()) return;

    const bool changed = !hasServerNode_ || lastAdminVer_ != ver
        || serverNode_.address != node.address || serverNode_.port != node.port
        || serverNode_.id != node.id;
    serverNode_ = node;
    hasServerNode_ = true;
    serverNodeVer_ = ver;
    lastAdminVer_ = ver;

    if (serverBanned_ || adminBanned_) return;
    if (shouldKeepProxyNow() && changed) {
        // 登录前管理员通道启用最新下发节点；切换节点时立即用新节点重启
        lastStartMs_ = 0;
        startAdminProxy(node, ver);
    }
    writeStatus();
}

void DesktopService::startAdminProxy(const ProxyNode &node, int serverVer) {
    if (stopping_ || adminDisabledByServer_ || serverBanned_ || adminBanned_) return;
    if (!node.valid()) {
        lastCoreError_ = QStringLiteral("invalid proxy node (must be hysteria2)");
        writeStatus();
        return;
    }
    const std::string cfg = buildSingBoxConfig(node);
    if (cfg.empty()) {
        lastCoreError_ = QStringLiteral("failed to build sing-box config");
        writeStatus();
        return;
    }
    const QString bin = QString::fromStdString(integrateSingBoxBinaryPath());
    if (bin.isEmpty() || !QFileInfo::exists(bin)) {
        lastCoreError_ = QStringLiteral("sing-box binary not found next to app executable");
        appendCoreLog(lastCoreError_.toUtf8() + "\n");
        writeStatus();
        return;
    }

    socksProbe_.stop();
    ++probeGeneration_; // 使上一个进程的探测线程结果立即失效，杜绝误杀新进程
    stopProcessOnly();
    removeFileQuiet(xboxDir() + QStringLiteral("/sing-box.pid"));
    QDir().mkpath(xboxDir());

    const QString cfgPath = tempSingBoxConfigPath();
    QSaveFile cf(cfgPath);
    if (!cf.open(QIODevice::WriteOnly)
        || cf.write(cfg.data(), (qint64)cfg.size()) != (qint64)cfg.size()
        || !cf.commit()) {
        lastCoreError_ = QStringLiteral("write config failed: ") + cfgPath;
        writeStatus();
        return;
    }
#ifndef Q_OS_WIN
    QFile::setPermissions(cfgPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    QFile::setPermissions(bin, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner
                             | QFileDevice::ReadGroup | QFileDevice::ExeGroup
                             | QFileDevice::ReadOther | QFileDevice::ExeOther);
#ifdef Q_OS_MACOS
    QProcess::execute(QStringLiteral("xattr"), QStringList()
        << QStringLiteral("-d") << QStringLiteral("com.apple.quarantine") << bin);
#endif
#endif

    const QString logPath = xboxDir() + QStringLiteral("/sing-box.log");
    if (QFileInfo(logPath).size() > 1024 * 1024) {
        QFile lf(logPath);
        if (lf.open(QIODevice::WriteOnly | QIODevice::Truncate)) lf.close();
    }

    singBox_.setProgram(bin);
    singBox_.setArguments(QStringList() << QStringLiteral("run")
        << QStringLiteral("-c") << cfgPath);
    singBox_.setWorkingDirectory(xboxDir());
    lastCoreError_.clear();
    adminProxyRunning_ = false;
    healthRunning_ = false;

    singBox_.start(QIODevice::ReadOnly);
    if (!singBox_.waitForStarted(3000)) {
        lastCoreError_ = QStringLiteral("sing-box failed to start: ") + singBox_.errorString();
        appendCoreLog(lastCoreError_.toUtf8() + "\n");
        writeStatus();
        return;
    }

    {
        QSaveFile pf(xboxDir() + QStringLiteral("/sing-box.pid"));
        if (pf.open(QIODevice::WriteOnly)) {
            pf.write(QByteArray::number(singBox_.processId()));
            pf.commit();
        }
    }

    lastStartMs_ = QDateTime::currentMSecsSinceEpoch();
    currentNode_ = node;
    currentVer_ = serverVer;
    currentIsServerNode_ = (serverVer >= 0);
    socksProbeLeft_ = 40; // 40 * 250ms = 10s
    healthFailStreak_ = 0;
    socksProbe_.start();
    appendCoreLog(QStringLiteral("launching sing-box pid=%1 target=%2:%3 cfg=%4\n")
        .arg(singBox_.processId()).arg(QString::fromStdString(node.address)).arg(node.port).arg(cfgPath).toUtf8());
    writeStatus();
}

void DesktopService::stopProcessOnly() {
    socksProbe_.stop();
    if (singBox_.state() != QProcess::NotRunning) {
        QSignalBlocker blocker(singBox_);
        singBox_.terminate();
        if (!singBox_.waitForFinished(1500)) {
            singBox_.kill();
            singBox_.waitForFinished(1500);
        }
    }
    adminProxyRunning_ = false;
    removeFileQuiet(xboxDir() + QStringLiteral("/sing-box.pid"));
}

void DesktopService::stopAdminProxy() {
    ++probeGeneration_;
    stopProcessOnly();
    removeFileQuiet(tempSingBoxConfigPath());
    writeStatus();
}

void DesktopService::onSocksProbe() {
    if (stopping_) {
        socksProbe_.stop();
        return;
    }
    if (singBox_.state() != QProcess::Running) {
        socksProbe_.stop();
        adminProxyRunning_ = false;
        lastCoreError_ = QStringLiteral("sing-box exited before SOCKS5 port ready");
        clearMtprotoProxy();
        writeStatus();
        return;
    }
    if (waitForLocalSocksReady(kAdminSocksPort, 100)) {
        socksProbe_.stop();
        appendCoreLog(QByteArray("local SOCKS5 listening, probing upstream...\n"));
        runHealthCheckAsync();
        return;
    }
    if (--socksProbeLeft_ <= 0) {
        socksProbe_.stop();
        adminProxyRunning_ = false;
        lastCoreError_ = QStringLiteral("local SOCKS5 port 10860 not ready within 10s");
        writeStatus();
    }
}

void DesktopService::runHealthCheckAsync() {
    if (healthRunning_.exchange(true)) return;
    const int gen = ++probeGeneration_;
    spawnWorker([this, gen]() {
        bool ok = false;
        try {
            ok = probeViaAdminProxy(kAdminSocksPort, 8000);
        } catch (...) {
            ok = false;
        }
        if (stopping_.load()) {
            healthRunning_ = false;
            return;
        }
        QMetaObject::invokeMethod(this, [this, ok, gen]() {
            onHealthResult(ok, gen);
        }, Qt::QueuedConnection);
    });
}

void DesktopService::onHealthResult(bool ok, int generation) {
    if (generation != probeGeneration_) {
        healthRunning_ = false;
        return;
    }
    healthRunning_ = false;
    if (stopping_) return;

    if (ok) {
        if (!shouldKeepProxyNow()) {
            stopAdminProxy();
            clearMtprotoProxy();
            return;
        }
        healthFailStreak_ = 0;
        adminProxyRunning_ = true;
        failStrikes_ = 0;
        lastCoreError_.clear();
        applyMtprotoToLocalSocks();
        appendCoreLog(QByteArray("upstream hysteria2 OK, MTProto proxy applied to 127.0.0.1:10860\n"));
    } else {
        // 单次 UDP 探测抖动不清代理、不重启内核，连续 2 次失败才处置，避免重启风暴与 MTProto 断连抖动
        ++healthFailStreak_;
        lastCoreError_ = QStringLiteral("hysteria2 upstream probe failed via SOCKS5 (streak=%1)").arg(healthFailStreak_);
        appendCoreLog(lastCoreError_.toUtf8() + "\n");
        if (healthFailStreak_ < 2) {
            writeStatus();
            QTimer::singleShot(2500, this, [this]() {
                if (!stopping_ && singBox_.state() == QProcess::Running) {
                    runHealthCheckAsync();
                }
            });
            return;
        }
        healthFailStreak_ = 0;
        adminProxyRunning_ = false;
        clearMtprotoProxy();
        failStrikes_++;
        if (shouldKeepProxyNow()) {
            if (currentIsServerNode_ && !triedFallbackNode_) {
                // 下发节点连续探测不通时，回退到内置固定节点
                triedFallbackNode_ = true;
                failStrikes_ = 0;
                const ProxyNode fb = parseNode(builtinAdminNodeJson());
                lastStartMs_ = 0;
                startAdminProxy(fb, -1);
            } else if (QDateTime::currentMSecsSinceEpoch() - lastStartMs_ >= 10000) {
                triedFallbackNode_ = false;
                int ver = -1;
                bool isServer = false;
                const ProxyNode node = preferredNode(ver, isServer);
                startAdminProxy(node, ver);
            }
        }
    }
    writeStatus();
}

void DesktopService::applyMtprotoToLocalSocks() {
    integrateApplyMtprotoProxy("127.0.0.1", kAdminSocksPort);
}

void DesktopService::clearMtprotoProxy() {
    if (!integrateHasUserProxy()) integrateClearMtprotoProxy();
}

void DesktopService::handleAnnounce(const QByteArray &configJson) {
    const std::string json(configJson.constData(), (size_t)configJson.size());
    size_t p = json.find("\"announce\"");
    if (p == std::string::npos) return;
    p = json.find('{', p);
    if (p == std::string::npos) return;
    int depth = 0;
    size_t end = p;
    for (; end < json.size(); ++end) {
        if (json[end] == '{') depth++;
        else if (json[end] == '}') { depth--; if (depth == 0) { end++; break; } }
    }
    const std::string obj = json.substr(p, end - p);
    const bool on = jsonBool(obj, "on", false);
    const int ver = jsonInt(obj, "ver", 0);
    const std::string text = jsonString(obj, "text");
    if (!on || ver <= 0 || text.empty() || ver <= confirmedAnnounceVer_
        || ver <= shownAnnounceVer_) return;
    shownAnnounceVer_ = ver;
    QSettings st(QString::fromStdString(integrateDataDir()) + QStringLiteral("/xuan.ini"),
                 QSettings::IniFormat);
    st.setValue(QStringLiteral("shown_ver"), ver);
    st.sync();
    integrateShowAnnounce(text, ver);
}

void DesktopService::ackAnnounce(int ver) {
    if (ver <= 0) return;
    const QString iniPath = QString::fromStdString(integrateDataDir()) + QStringLiteral("/xuan.ini");
    {
        QSettings st(iniPath, QSettings::IniFormat);
        if (ver > confirmedAnnounceVer_) confirmedAnnounceVer_ = ver;
        st.setValue(QStringLiteral("confirmed_ver"), confirmedAnnounceVer_);
        if (pendingAckAnnounceVer_ < ver) pendingAckAnnounceVer_ = ver;
        st.setValue(QStringLiteral("pending_ack_ver"), pendingAckAnnounceVer_);
        st.sync();
    }
    spawnWorker([this]() { flushPendingAnnounceAck(); });
}

void DesktopService::flushPendingAnnounceAck() {
    const int ver = pendingAckAnnounceVer_;
    if (ver <= 0) return;
    HttpResponse resp;
    try {
        std::lock_guard<std::mutex> lock(clientMtx_);
        if (!client_.refresh()) return;
        resp = client_.post("ackannounce", "application/x-www-form-urlencoded",
                            "ver=" + std::to_string(ver), 8000);
    } catch (...) {
        return;
    }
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
    const std::string json(configJson.constData(), (size_t)configJson.size());
    size_t p = json.find("\"appicon\"");
    if (p == std::string::npos) return;
    const std::string icon = jsonString(json.substr(p), "icon");
    if (icon.empty() || icon == lastIcon_.toStdString()) return;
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
    const std::string json(configJson.constData(), (size_t)configJson.size());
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
    const std::string json(configJson.constData(), (size_t)configJson.size());
    const int code = jsonInt(json, "code", 0);
    const int cur = integrateAppVersionCode();
    if (code <= cur || code <= lastUpdateCode_) return;
    const std::string dl = jsonString(json, "dl");
    const std::string sha = jsonString(json, "sha256");
    const qint64 size = jsonInt(json, "size", 0);
    if (dl.empty()) return;
    auto toLower = [](std::string s) {
        for (auto &c : s) c = (char)std::tolower((unsigned char)c);
        return s;
    };
    const std::string low = toLower(dl);
    const std::string plat = client_.platform();
    const bool match = (plat == "windows" && low.find(".zip") != std::string::npos)
                    || (plat == "macos" && low.find(".dmg") != std::string::npos)
                    || (plat == "linux" && low.find(".tar.xz") != std::string::npos);
    if (!match) return;
    lastUpdateCode_ = code;
    maybeDownloadUpdate(QString::fromStdString(dl), QString::fromStdString(sha), code, size);
}

void DesktopService::maybeDownloadUpdate(const QString &url, const QString &sha256,
                                         int code, qint64 size) {
    const bool viaProxy = adminProxyRunning_;
    spawnWorker([this, url, sha256, code, size, viaProxy]() {
        if (stopping_.load()) return;
        HttpRequest req;
        req.url = url.toStdString();
        req.userAgent = Client::userAgent();
        req.timeoutMs = 60000;
        req.viaAdminProxy = viaProxy;
        HttpResponse resp;
        try {
            resp = bridge_.makeFn()(req);
        } catch (...) {
            return;
        }
        if (resp.status != 200 || resp.body.empty()) return;
        if (size > 0 && (qint64)resp.body.size() != size) return;
        if (!sha256.isEmpty()) {
            QByteArray digest = QCryptographicHash::hash(
                QByteArray(resp.body.data(), (int)resp.body.size()),
                QCryptographicHash::Sha256).toHex();
            if (QString::fromLatin1(digest).compare(sha256, Qt::CaseInsensitive) != 0) return;
        }
        const QString dir = QString::fromStdString(integrateDataDir()) + QStringLiteral("/updates");
        QDir().mkpath(dir);
        const QString path = dir + QStringLiteral("/XuanChat-update-") + QString::number(code)
            + (url.endsWith(".exe") ? QStringLiteral(".exe")
               : url.endsWith(".dmg") ? QStringLiteral(".dmg")
               : url.endsWith(".zip") ? QStringLiteral(".zip")
                                      : QStringLiteral(".tar.xz"));
        QFile f(path);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(resp.body.data(), (qint64)resp.body.size());
            f.close();
            QMetaObject::invokeMethod(QCoreApplication::instance(), [path]() {
                QDesktopServices::openUrl(QUrl::fromLocalFile(path));
            }, Qt::QueuedConnection);
        }
    });
}

void DesktopService::writeStatus() const {
    QDir().mkpath(xboxDir());
    QJsonObject o;
    o.insert(QStringLiteral("running"), singBox_.state() == QProcess::Running);
    o.insert(QStringLiteral("adminProxyReady"), adminProxyRunning_);
    o.insert(QStringLiteral("pid"), double(singBox_.state() == QProcess::Running ? singBox_.processId() : 0));
    o.insert(QStringLiteral("socksPort"), kAdminSocksPort);
    o.insert(QStringLiteral("tempLoginProxy"), tempLoginProxy_);
    o.insert(QStringLiteral("proxyApplied"), integrateIsOurProxyApplied());
    o.insert(QStringLiteral("serverProxyEnabled"), !adminDisabledByServer_);
    o.insert(QStringLiteral("lastExitCode"), lastExitCode_);
    o.insert(QStringLiteral("lastError"), lastCoreError_);
    o.insert(QStringLiteral("coreLog"), xboxDir() + QStringLiteral("/sing-box.log"));
    o.insert(QStringLiteral("updatedAt"), QDateTime::currentDateTime().toString(Qt::ISODate));
    QSaveFile f(xboxDir() + QStringLiteral("/status.json"));
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(o).toJson(QJsonDocument::Compact));
        f.commit();
    }
}

void DesktopService::appendCoreLog(const QByteArray &data) {
    if (data.isEmpty()) return;
    QDir().mkpath(xboxDir());
    QFile f(xboxDir() + QStringLiteral("/sing-box.log"));
    if (f.open(QIODevice::WriteOnly | QIODevice::Append)) {
        f.write(data);
    }
}

} // namespace xuan
