#include "TrayManager.h"
#include <QApplication>
#include <QPainter>
#include <QPixmap>
#include <QSettings>
#include <QSignalBlocker>

static QIcon CreateDefaultIcon()
{
    QPixmap pixmap(88, 88);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);

    p.setRenderHint(QPainter::Antialiasing);

    p.setBrush(QColor(27, 27, 27));
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(2, 2, 88, 88, 8, 8);

    p.setPen(QPen(Qt::white, 3));
    QFont f("Segoe UI", 50, QFont::Bold);
    p.setFont(f);
    p.drawText(QRect(0, 0, 88, 88), Qt::AlignCenter, "K");
    p.end();
    return QIcon(pixmap);
}

TrayManager::TrayManager(QObject *parent)
    : QObject(parent), tray_icon_(new QSystemTrayIcon(this)), tray_menu_(new QMenu())
{

    QIcon icon = QApplication::windowIcon();
    if (icon.isNull())
    {

        icon = QIcon(":/ICON_500x500.png");
    }
    if (icon.isNull())
    {
        icon = CreateDefaultIcon();
    }
    if (QApplication::windowIcon().isNull())
    {
        QApplication::setWindowIcon(icon);
    }
    tray_icon_->setIcon(icon);
    tray_icon_->setToolTip("KBQuick");

    QAction *clipboard_action = tray_menu_->addAction("剪贴板历史");

    tray_menu_->addSeparator();

    QAction *monitor_action = tray_menu_->addAction("暂停监控");
    monitor_action->setCheckable(true);
    monitor_action_ = monitor_action;

    QAction *clear_action = tray_menu_->addAction("清空历史");

    tray_menu_->addSeparator();

    QAction *show_action = tray_menu_->addAction("显示/隐藏");

    tray_menu_->addSeparator();

    auto_start_action_ = tray_menu_->addAction("开机自启");
    auto_start_action_->setCheckable(true);

    QSettings reg("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                  QSettings::NativeFormat);
    auto_start_action_->setChecked(reg.contains("KBQuick"));

    tray_menu_->addSeparator();

    always_on_top_action_ = tray_menu_->addAction("窗口置顶");
    always_on_top_action_->setCheckable(true);

    tray_menu_->addSeparator();

    QAction *exit_action = tray_menu_->addAction("退出");

    tray_icon_->setContextMenu(tray_menu_);

    connect(clipboard_action, &QAction::triggered, this, &TrayManager::ClipboardPanelToggleRequested);
    connect(monitor_action, &QAction::toggled, this, &TrayManager::ClipboardMonitoringToggled);
    connect(clear_action, &QAction::triggered, this, &TrayManager::ClipboardClearRequested);
    connect(show_action, &QAction::triggered, this, &TrayManager::ToggleWindowRequested);
    connect(auto_start_action_, &QAction::toggled, this, &TrayManager::AutoStartToggled);
    connect(always_on_top_action_, &QAction::toggled, this, &TrayManager::AlwaysOnTopToggled);
    connect(exit_action, &QAction::triggered, this, &TrayManager::ExitRequested);

    connect(tray_icon_, &QSystemTrayIcon::activated, this, &TrayManager::OnTrayActivated);
}

TrayManager::~TrayManager()
{
    delete tray_menu_;
}

void TrayManager::Show()
{
    tray_icon_->show();
}

void TrayManager::Hide()
{
    tray_icon_->hide();
}

void TrayManager::SetVisible(bool visible)
{
    if (visible)
        Show();
    else
        Hide();
}

bool TrayManager::IsVisible() const
{
    return tray_icon_->isVisible();
}

void TrayManager::SetAlwaysOnTopChecked(bool checked)
{
    if (always_on_top_action_)
        always_on_top_action_->setChecked(checked);
}

void TrayManager::SetClipboardPausedChecked(bool paused)
{
    if (!monitor_action_)
        return;
    // 只同步显示状态，不发出 toggled，避免反过来改写监控开关和配置
    const QSignalBlocker blocker(monitor_action_);
    monitor_action_->setChecked(paused);
}

void TrayManager::OnTrayActivated(QSystemTrayIcon::ActivationReason reason)
{
    if (reason == QSystemTrayIcon::Trigger)
    {
        emit ClipboardPanelToggleRequested();
    }
}
