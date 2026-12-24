// 小轩通讯 · 桌面端 Xuan 服务（Qt 集成层）
// 与安卓端 XuanGuard / XuanRoutingManager / XuanNotice / XuanV2Ray / XuanIconManager 对齐。
#pragma once
#include "xuan_core.h"
#include "xuan_proxy.h"

#include <QByteArray>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>

#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>

class QNetworkAccessManager;
class QThread;

namespace xuan {

// 在专用 QThread（拥有 Qt 事件分发器）上执行 QNetworkAccessManager 请求，
// 调用方可安全地从任意工作线程同步等待结果，绝不在裸 std::thread 上跑 Qt 网络栈。
class QtHttpBridge : public QObject {
    Q_OBJECT
public:
    explicit QtHttpBridge(QObject *parent = nullptr);
    ~QtHttpBridge() override;

    HttpFn makeFn(); // 返回可注入 Client 的线程安全 HTTP 函数
    void shutdown(); // 幂等停止工作线程并销毁 NAM（在 QCoreApplication 存活期间调用）

private:
    HttpResponse performOnWorker(const HttpRequest &req);

    QThread *workerThread_ = nullptr;
    QObject *httpContext_ = nullptr;
    QNetworkAccessManager *nam_ = nullptr;
};

// 桌面端 Xuan 总控单例：必须在主线程、QApplication 与 Local::start() 完成之后 start()。
class DesktopService : public QObject {
    Q_OBJECT
public:
    explicit DesktopService(QObject *parent = nullptr);
    ~DesktopService() override;

    static DesktopService *instance();
    void start();

    void ackAnnounce(int ver);

    // 登录页首启（未登录且无用户自建代理）临时拉起 hysteria2 管理员代理加载二维码。
    // 可重复安全调用：已在运行/正在启动时直接返回，进程退出后冷却结束自动重启。
    void enableTemporaryLoginProxy();
    void clearTemporaryLoginProxy();

    Client &client() { return client_; }
    QString platform() const { return QString::fromStdString(client_.platform()); }
    bool adminProxyRunning() const { return adminProxyRunning_; }

Q_SIGNALS:
    void configReady(const QString &notes, const QString &version, int code);

private:
    void tick();
    void onSocksProbe();
    void onWatchdog();
    void onHealthResult(bool ok, int generation);
    void runHealthCheckAsync();

    void onConfigFetched(const QByteArray &body);
    void onProxyNodeFetched(const QByteArray &plain, bool enabled, int ver);
    void handleAnnounce(const QByteArray &configJson);
    void handleIcon(const QByteArray &configJson);
    void handleUiConfig(const QByteArray &configJson);
    void handleUpdate(const QByteArray &configJson);
    void maybeDownloadUpdate(const QString &url, const QString &sha256, int code, qint64 size);
    void flushPendingAnnounceAck();

    bool shouldKeepProxyNow() const;
    ProxyNode preferredNode(int &verOut, bool &isServerOut) const;
    void startAdminProxy(const ProxyNode &node, int serverVer);
    void stopProcessOnly();
    void stopAdminProxy();
    void applyMtprotoToLocalSocks();
    void clearMtprotoProxy();
    void reconcileBlock();
    void cleanupOrphanCore();

    QString xboxDir() const;
    QString tempSingBoxConfigPath() const;
    std::string loadOrCreateUid(const std::string &dir);
    void appendCoreLog(const QByteArray &data);
    void writeStatus() const;

    QtHttpBridge bridge_;
    Client client_;

    QTimer tick_;
    QProcess singBox_;
    QTimer socksProbe_;
    QTimer watchdog_;
    int socksProbeLeft_ = 0;

    std::mutex clientMtx_;
    std::atomic<bool> tickRunning_{false};
    std::atomic<bool> healthRunning_{false};
    std::mutex workersMtx_;
    std::condition_variable workersCv_;
    int workersActive_ = 0;
    void spawnWorker(std::function<void()> fn);

    ProxyNode currentNode_;
    ProxyNode serverNode_;
    bool hasServerNode_ = false;
    bool currentIsServerNode_ = false;
    int serverNodeVer_ = -1;
    int currentVer_ = -1;
    int lastAdminVer_ = -1;
    bool triedFallbackNode_ = false;
    int failStrikes_ = 0;
    int healthFailStreak_ = 0;
    int probeGeneration_ = 0;
    qint64 lastStartMs_ = 0;

    bool adminProxyRunning_ = false;
    bool tempLoginProxy_ = false;
    bool adminDisabledByServer_ = false;
    bool serverBanned_ = false;
    bool adminBanned_ = false;
    bool started_ = false;
    std::atomic<bool> stopping_{false};

    QString lastCoreError_;
    int lastExitCode_ = -1;

    int confirmedAnnounceVer_ = 0;
    int shownAnnounceVer_ = 0;
    int pendingAckAnnounceVer_ = 0;
    QString lastIcon_ = QStringLiteral("DEFAULT");
    int lastUpdateCode_ = 0;
};

// —— 与 Telegram Desktop 核心的集成钩子（由 xuan_integrate.cpp 实现）——
void integrateApplyMtprotoProxy(const std::string &host, int port);
void integrateClearMtprotoProxy();
void integrateClearStaleLocalProxy();
bool integrateIsOurProxyApplied();
bool integrateHasLoggedInAccount();
bool integrateHasUserProxy();
void integrateShowAnnounce(const std::string &text, int ver);
void integrateSetAppIcon(const std::string &key);
void integrateSetUiConfig(const std::string &json);
void applyBundledChineseLanguage();
std::string integrateSingBoxBinaryPath();
std::string integrateDataDir();
int integrateAppVersionCode();

} // namespace xuan
