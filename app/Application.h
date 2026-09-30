#pragma once
#include <memory>
#include <QObject>
#include <QTimer>
#include <QLockFile>
#include <QStringList>
#include <filesystem>

class MainWindow;
class EditorView;
class Document;
class TrayManager;
class HotkeyManager;
class ConfigManager;
class PreviewManager;
class ClipboardMonitor;
class ClipboardStore;
class ClipboardPanel;

class AppCore : public QObject
{
    Q_OBJECT
public:
    AppCore();

    ~AppCore();

    void Start();

    void Shutdown();

    MainWindow *GetMainWindow() const;

    ConfigManager *GetConfigManager() const;

    void OnEnterEditor();

    void SaveCurrentDocument();

    void CreateNewDocumentInWorkDir();

    void OpenDocumentDialog();

    void SetNewWorkDirectory();

    void RenameCurrentDocument(const QString &filePath, const QString &newName);

    void ToggleWindowVisibility();

    void EnableAutoStart();

    void DisableAutoStart();

    bool IsAutoStartEnabled() const;

    void ToggleAutoStart();

    void TogglePreview();

    void ToggleClipboardPanel();

    void OnContentChangedForAutoSave();

    void OnAutoSaveTimeout();

private:
    void InitConfig();

    void CreateMainWindow();

    void InitTray();

    void InitHotkeys();

    void InitPreview();

    void InitClipboard();

    void OpenDocument(const std::filesystem::path &note_path);

    QString GetCurrentDocumentPath() const;

    // 编排媒体文件导入：读阈值 → 超限弹窗决策 → 复制/绝对引用 → 插入 Markdown
    void OnMediaFilesDropped(const QStringList &localFiles);

    QStringList GetWorkDirectoryFiles() const;

    void InitWorkDirectory();

    void CreateNewNoteInDirectory(const std::filesystem::path &dir);

    MainWindow *main_window_;
    EditorView *editor_view_;
    Document *current_doc_;
    TrayManager *tray_manager_;
    HotkeyManager *hotkey_manager_;
    ConfigManager *config_manager_;
    PreviewManager *preview_manager_;
    ClipboardMonitor *clipboard_monitor_ = nullptr;
    ClipboardStore *clipboard_store_ = nullptr;
    ClipboardPanel *clipboard_panel_ = nullptr;
    QLockFile *single_lock_;
    QTimer *auto_save_timer_ = nullptr;

    bool is_running_;
    bool work_dir_initialized_ = false;
};
