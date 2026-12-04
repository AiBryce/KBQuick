#pragma once
#include <QObject>
#include <QSystemTrayIcon>
#include <QMenu>

class TrayManager : public QObject
{
    Q_OBJECT
public:
    explicit TrayManager(QObject *parent = nullptr);

    ~TrayManager() override;

    void Show();

    void Hide();

    void SetVisible(bool visible);

    bool IsVisible() const;

    void SetAlwaysOnTopChecked(bool checked);

    // 按配置设置"暂停监控"的勾选状态（不触发 ClipboardMonitoringToggled）
    void SetClipboardPausedChecked(bool paused);

    QSystemTrayIcon *GetTrayIcon() const { return tray_icon_; }

signals:

    void ShowWindowRequested();

    void HideWindowRequested();

    void ToggleWindowRequested();

    void ExitRequested();

    void AutoStartToggled();

    void AlwaysOnTopToggled(bool enabled);

    void ClipboardPanelToggleRequested();

    void ClipboardMonitoringToggled(bool enabled);

    void ClipboardClearRequested();

private slots:

    void OnTrayActivated(QSystemTrayIcon::ActivationReason reason);

private:
    QSystemTrayIcon *tray_icon_;
    QMenu *tray_menu_;
    QAction *auto_start_action_;
    QAction *always_on_top_action_;
    QAction *monitor_action_ = nullptr;
};
