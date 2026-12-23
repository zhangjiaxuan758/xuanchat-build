// 小轩通讯 · 桌面端 Xuan 服务（Qt 集成层）
// 与安卓端 XuanGuard / XuanRoutingManager / XuanNotice / XuanV2Ray / XuanIconManager 对齐。
#pragma once
#include "xuan_core.h"
#include "xuan_proxy.h"

#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QString>
#include <QByteArray>

class QNetworkAccessManager;

namespace xuan {

// 把 xuan::HttpFn 用 Qt QNetworkAccessManager 实现，支持经本地 SOCKS5 10860 转发。
class QtHttpBridge : public QObject {
    Q_OBJECT
public:
    explicit QtHttpBridge(QObject *parent = nullptr);
    HttpFn makeFn(); // 返回可注入 Client 的 HTTP 函数
};

// 桌面端 Xuan 总控单例：动态路径心跳、管理员代理、首启登录临时代理、
// 公告/更新/订阅/封禁/图标下发。全部后台执行，不阻塞登录页与 UI。
class DesktopService : public QObject {
    Q_OBJECT
public:
    explicit DesktopService(QObject *parent = nullptr);
    ~DesktopService() override;

    static DesktopService *instance();
    void start();                 // main.cpp 启动（不阻塞登录页）

    // 公告弹窗点「确定」后上报 ackannounce（与安卓端 XuanNotice.confirm 一致）
    void ackAnnounce(int ver);

    // 由登录页（Intro::Widget）在首启未登录时调用：临时开启管理员代理加载二维码
    void enableTemporaryLoginProxy();
    // 由心跳在登录成功后调用：关闭首启临时管理员代理
    void clearTemporaryLoginProxy();

    Client &client() { return client_; }
    QString platform() const { return QString::fromStdString(client_.platform()); }
    bool adminProxyRunning() const { return adminProxyRunning_; }

Q_SIGNALS:
    void configReady(const QString &notes, const QString &version, int code);

private Q_SLOTS:
    void tick();                  // 15s 心跳：刷新动态路径 + 拉 config + 拉节点
    void onConfigFetched(const QByteArray &body);
    void onProxyNodeFetched(const QByteArray &body, bool enabled);
    void onSocksProbe();

private:
    void startAdminProxy(const ProxyNode &node);
    void stopAdminProxy();
    void applyMtprotoToLocalSocks();
    void clearMtprotoProxy();
    void handleAnnounce(const QByteArray &configJson);
    void handleIcon(const QByteArray &configJson);
    void handleUiConfig(const QByteArray &configJson);
    void handleUpdate(const QByteArray &configJson);
    void maybeDownloadUpdate(const QString &url, const QString &sha256, int code, qint64 size);
    void writeTempSingBoxConfig(const std::string &cfg);
    std::string tempSingBoxConfigPath() const;
    std::string loadOrCreateUid(const std::string &dir);
    void reconcileBlock();
    void flushPendingAnnounceAck();

    QtHttpBridge bridge_;
    Client client_;
    QTimer tick_;
    QProcess singBox_;
    QTimer socksProbe_;
    int socksProbeLeft_ = 0;

    bool adminProxyRunning_ = false;
    bool tempLoginProxy_ = false;      // 首启临时登录代理标记
    bool tempLoginProxyUsed_ = false;  // 本次登录流程已开过
    bool adminDisabledByServer_ = false;
    bool serverBanned_ = false;
    bool adminBanned_ = false;
    int lastAdminVer_ = -1;
    int confirmedAnnounceVer_ = 0;
    int shownAnnounceVer_ = 0;
    int pendingAckAnnounceVer_ = 0;
    QString lastIcon_ = "DEFAULT";
    int lastUpdateCode_ = 0;
    QByteArray lastConfig_;
};

// —— 与 Telegram Desktop 核心的集成钩子（由 xuan_integrate.cpp 实现）——
void integrateApplyMtprotoProxy(const std::string &host, int port);
void integrateClearMtprotoProxy();
bool integrateHasLoggedInAccount();
bool integrateHasUserProxy();
void integrateShowAnnounce(const std::string &text, int ver);
void integrateSetAppIcon(const std::string &key);
void integrateSetUiConfig(const std::string &json);
std::string integrateSingBoxBinaryPath();
std::string integrateDataDir();
int integrateAppVersionCode();

} // namespace xuan
