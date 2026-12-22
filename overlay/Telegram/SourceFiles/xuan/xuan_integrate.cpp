// 小轩通讯 · Telegram Desktop 核心集成钩子
// 把 Xuan 服务接入 MTProto 代理、登录页、公告弹窗、窗口图标、版本与数据目录。
#include "xuan_qt.h"

#include "boxes/abstract_box.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "core/core_settings_proxy.h"
#include "core/version.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "mtproto/mtproto_proxy_data.h"
#include "ui/boxes/confirm_box.h"

#include <crl/crl.h>
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QPixmap>
#include <QSettings>
#include <QStandardPaths>
#include <QStringList>

namespace xuan {

void integrateApplyMtprotoProxy(const std::string &host, int port) {
    crl::on_main([host, port]() {
        MTP::ProxyData p;
        p.type = MTP::ProxyData::Type::Socks5;
        p.host = QString::fromStdString(host);
        p.port = (uint32)port;
        // 用官方公开入口 setCurrentProxy 应用并触发所有账号 MTProto 重连
        // （Account::watchProxyChanges -> _mtp->restart + reInitConnection）
        Core::App().setCurrentProxy(p, MTP::ProxyData::Settings::Enabled);
    });
}

void integrateClearMtprotoProxy() {
    crl::on_main([]() {
        Core::App().setCurrentProxy(MTP::ProxyData(), MTP::ProxyData::Settings::System);
    });
}

bool integrateHasLoggedInAccount() {
    // 仅在主线程调用（登录页 / 心跳槽）
    for (const auto &[index, account] : Core::App().domain().accounts()) {
        if (account->sessionExists()) return true;
    }
    return false;
}

bool integrateHasUserProxy() {
    return Core::App().settings().proxy().isEnabled();
}

void integrateShowAnnounce(const std::string &text, int ver) {
    crl::on_main([text, ver]() {
        // 公告弹窗：inform=true 只有「确定」，必须点确定；与安卓端 XuanNotice 一致
        const auto title = QStringLiteral("公告");
        const auto body = QString::fromStdString(text);
        Ui::show(Ui::MakeInformBox({
            .text = body,
            .confirmed = [ver]() {
                xuan::DesktopService::instance()->ackAnnounce(ver);
            },
            .title = title,
            .inform = true,
        }));
    });
}

void integrateSetAppIcon(const std::string &key) {
    crl::on_main([key]() {
        // 从应用资源目录加载预置图标（按管理端下发 key 切换），不存在则回退默认图标
        const QString name = QString::fromStdString(key) + QStringLiteral(".png");
        const QString appDir = QCoreApplication::applicationDirPath();
        const QStringList dirs = {
            appDir + QStringLiteral("/xuan_icons"),
            appDir + QStringLiteral("/Resources/xuan_icons"),
            QString::fromStdString(integrateDataDir()) + QStringLiteral("/xuan_icons"),
        };
        for (const auto &d : dirs) {
            QString path = d + QStringLiteral("/") + name;
            if (QFileInfo::exists(path)) {
                QApplication::setWindowIcon(QIcon(QPixmap(path)));
                break;
            }
        }
        // 持久化下发图标 key，下次启动即用
        QSettings s(QString::fromStdString(integrateDataDir()) + QStringLiteral("/xuan.ini"),
                    QSettings::IniFormat);
        s.setValue(QStringLiteral("icon"), QString::fromStdString(key));
    });
}

void integrateSetUiConfig(const std::string &json) {
    QSettings s(QString::fromStdString(integrateDataDir()) + QStringLiteral("/xuan.ini"),
                QSettings::IniFormat);
    s.setValue(QStringLiteral("uiconfig"), QString::fromStdString(json));
}

std::string integrateDataDir() {
    QString d = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (d.isEmpty()) d = QDir::homePath() + QStringLiteral("/.xuan_chat");
    QDir().mkpath(d);
    return d.toStdString();
}

std::string integrateSingBoxBinaryPath() {
    QString dir = QCoreApplication::applicationDirPath();
#ifdef Q_OS_WIN
    QString name = QStringLiteral("sing-box.exe");
#else
    QString name = QStringLiteral("sing-box");
#endif
    QString path = dir + QStringLiteral("/") + name;
    if (!QFileInfo::exists(path)) {
        // 也尝试 xuan 子目录
        QString alt = dir + QStringLiteral("/xuan/") + name;
        if (QFileInfo::exists(alt)) path = alt;
        else return "";
    }
    return path.toStdString();
}

int integrateAppVersionCode() {
    return AppVersion; // 7005004（Telegram Desktop 7.5.4）
}

} // namespace xuan
