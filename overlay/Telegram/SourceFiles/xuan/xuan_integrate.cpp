// 小轩通讯 · Telegram Desktop 核心集成钩子
// 把 Xuan 服务接入 MTProto 代理、登录页、公告弹窗、窗口图标、内置简体中文语言包与数据目录。
#include "xuan_qt.h"
#include "xuan_zh_strings.h"

#include "boxes/abstract_box.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "core/core_settings_proxy.h"
#include "core/version.h"
#include "lang/lang_instance.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "mtproto/mtproto_proxy_data.h"
#include "storage/localstorage.h"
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
namespace {

// 以下静态变量只在主线程读写（所有 apply/clear 入口经 crl::on_main 落到主线程）
bool g_ourProxyApplied = false;
bool g_savedUserProxyValid = false;
MTP::ProxyData g_savedUserProxy;
MTP::ProxyData::Settings g_savedProxySettings = MTP::ProxyData::Settings::Disabled;

bool IsOurLocalProxy(const MTP::ProxyData &p) {
    return p.type == MTP::ProxyData::Type::Socks5
        && (p.host == u"127.0.0.1"_q || p.host.compare(QStringLiteral("localhost"), Qt::CaseInsensitive) == 0)
        && p.port == (uint32)kAdminSocksPort;
}

void ApplyOurProxyNow(const QString &host, uint32 port) {
    auto &pr = Core::App().settings().proxy();
    if (g_ourProxyApplied && pr.isEnabled() && IsOurLocalProxy(pr.selected())) {
        if (pr.selected().host == host && pr.selected().port == port) {
            return; // 已指向本地代理，不重复重启 MTProto 连接
        }
    }
    // 保存真正的用户自建代理，方便退出/登录成功后原样恢复
    if (!g_ourProxyApplied && pr.isEnabled() && !IsOurLocalProxy(pr.selected())) {
        g_savedUserProxy = pr.selected();
        g_savedProxySettings = pr.settings();
        g_savedUserProxyValid = true;
    }
    MTP::ProxyData p;
    p.type = MTP::ProxyData::Type::Socks5;
    p.host = host;
    p.port = port;
    g_ourProxyApplied = true;
    Core::App().setCurrentProxy(p, MTP::ProxyData::Settings::Enabled);
}

void ClearOurProxyNow() {
    auto &pr = Core::App().settings().proxy();
    if (!g_ourProxyApplied && !IsOurLocalProxy(pr.selected())) return;
    if (g_savedUserProxyValid && !IsOurLocalProxy(g_savedUserProxy)) {
        Core::App().setCurrentProxy(g_savedUserProxy, g_savedProxySettings);
    } else {
        Core::App().setCurrentProxy(MTP::ProxyData(), MTP::ProxyData::Settings::Disabled);
    }
    g_ourProxyApplied = false;
    g_savedUserProxyValid = false;
}

} // namespace

void integrateApplyMtprotoProxy(const std::string &host, int port) {
    const QString h = QString::fromStdString(host);
    crl::on_main([h, port]() { ApplyOurProxyNow(h, (uint32)port); });
}

void integrateClearMtprotoProxy() {
    crl::on_main([]() { ClearOurProxyNow(); });
}

void integrateClearStaleLocalProxy() {
    // 启动时如果旧版本残留了 127.0.0.1:10860 代理，直接清掉；之后内核健康探测通过会重新开启
    ClearOurProxyNow();
}

bool integrateIsOurProxyApplied() {
    return g_ourProxyApplied || IsOurLocalProxy(Core::App().settings().proxy().selected());
}

bool integrateHasLoggedInAccount() {
    for (const auto &[index, account] : Core::App().domain().accounts()) {
        if (account->sessionExists()) return true;
    }
    return false;
}

bool integrateHasUserProxy() {
    const auto &pr = Core::App().settings().proxy();
    return pr.isEnabled() && !IsOurLocalProxy(pr.selected());
}

void integrateShowAnnounce(const std::string &text, int ver) {
    crl::on_main([text, ver]() {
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
        const QString name = QString::fromStdString(key) + QStringLiteral(".png");
        const QString appDir = QCoreApplication::applicationDirPath();
        const QStringList dirs = {
            appDir + QStringLiteral("/xuan_icons"),
            appDir + QStringLiteral("/../Resources/xuan_icons"),
            appDir + QStringLiteral("/Resources/xuan_icons"),
            QString::fromStdString(integrateDataDir()) + QStringLiteral("/xuan_icons"),
        };
        for (const auto &d : dirs) {
            QString path = QDir(d).filePath(name);
            if (QFileInfo::exists(path)) {
                QApplication::setWindowIcon(QIcon(QPixmap(path)));
                break;
            }
        }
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

void applyBundledChineseLanguage() {
    // 内置 9215 个键 100% 覆盖的官方简体中文包；首次安装或从旧版升级时应用一次。
    // 用户此后在设置里手动切换语言不会被强制改回中文。
    const QString marker = QStringLiteral("zh-hans-754-20261224-v1");
    const QString iniPath = QString::fromStdString(integrateDataDir()) + QStringLiteral("/xuan.ini");
    {
        QSettings st(iniPath, QSettings::IniFormat);
        if (st.value(QStringLiteral("bundled_lang_ver")).toString() == marker) {
            return;
        }
    }

    const QByteArray raw = qUncompress(kBundledZhHans, (int)kBundledZhHansSize);
    if (raw.isEmpty()) return;

    Lang::Language lang{
        u"zh-hans"_q,
        QString(),
        QString(),
        u"简体中文"_q,
        u"简体中文"_q,
    };
    // version 设为较大值，避免云端增量包版本号比较覆盖本地完整包；
    // 即使收到云端中文增量，译文本身也是中文。
    Lang::GetInstance().applyBundledLanguage(lang, raw, 1000000);
    Local::writeLangPack();

    QSettings st(iniPath, QSettings::IniFormat);
    st.setValue(QStringLiteral("bundled_lang_ver"), marker);
    st.sync();
}

std::string integrateDataDir() {
    // 单例统一在 Application::run() 内 Local::start() 之后首次调用，AppName 已稳定
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (base.isEmpty()) base = QDir::homePath() + QStringLiteral("/.xuan_chat");
    const QString d = base + QStringLiteral("/xuan");
    QDir().mkpath(d);
    return d.toStdString();
}

std::string integrateSingBoxBinaryPath() {
    const QString dir = QCoreApplication::applicationDirPath();
#ifdef Q_OS_WIN
    const QString name = QStringLiteral("sing-box.exe");
#else
    const QString name = QStringLiteral("sing-box");
#endif
    const QStringList candidates = {
        dir + QStringLiteral("/") + name,
        dir + QStringLiteral("/xuan/") + name,
        dir + QStringLiteral("/../Resources/") + name,
    };
    for (const QString &p : candidates) {
        if (QFileInfo::exists(p)) {
            return QDir(p).absolutePath().toStdString();
        }
    }
    return std::string();
}

int integrateAppVersionCode() {
    return AppVersion;
}

} // namespace xuan
