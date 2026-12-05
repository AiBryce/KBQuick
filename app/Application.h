#pragma once
#include <memory>
#include <QObject>
#include <QTimer>
#include <QLockFile>
#include <QStringList>
#include <QDateTime>
#include <QByteArray>
#include <QThreadPool>
#include <filesystem>

class QImage;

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

    // 返回 false 表示应直接退出、不进入事件循环（已有实例在运行、已交给提权进程、初始化失败）。
    // 此时事件循环尚未启动，QApplication::quit() 不起作用，必须由 main() 直接返回。
    bool Start();

    void Shutdown();

    MainWindow *GetMainWindow() const;

    ConfigManager *GetConfigManager() const;

    void OnEnterEditor();

    // 保存当前文档。返回 true 表示保存成功或没有需要保存的内容；
    // 失败时文档保持未保存状态（色块保持红色），失败原因记录在 last_save_error_，并安排自动重试。
    bool SaveCurrentDocument();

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

    // 打开文档；内容读取失败时不切换文档。showErrors=false 时不弹窗（开机自启静默模式）。
    bool OpenDocument(const std::filesystem::path &note_path, bool showErrors = true);

    // 把编辑器当前光标位置写进最近文件记录。切换文档、窗口隐藏、失去焦点、退出时调用；
    // 重复调用无副作用，值没变时不会标记配置为待写盘
    void RecordCursorPosition();

    // 打开文档后把上次记下的光标位置还原，行列超出当前文本时按边界钳位
    void RestoreCursorPosition(const QString &docPath);

    // 切换文档/工作目录前保存当前文档；失败时提示并返回 false，调用方应取消切换
    bool SaveBeforeSwitch();

    // 托盘"退出"：先保存，保存失败时让用户确认是否仍要退出
    void OnExitRequested();

    // ── 外部修改检测（同步盘、其他编辑器修改了 content.md）──
    // 记录当前文档 content.md 在磁盘上的大小和修改时间（打开、保存、重载后调用）
    void RememberDiskState();

    // 磁盘上的 content.md 是否在上次记录之后被其他程序修改过
    bool DiskChangedExternally() const;

    // 把被外部修改的 content.md 另存为 content.external-<时间>.md，返回副本路径；失败返回空串
    QString BackupExternalVersion(QString *error);

    // 窗口被激活时调用：文档没有未保存修改且磁盘上的文件已变化时，重新载入磁盘上的版本
    void CheckExternalChange();

    void ReloadCurrentDocumentFromDisk();

    QString GetCurrentDocumentPath() const;

    // 编排媒体文件导入：读阈值 → 超限弹窗决策 → 复制/绝对引用 → 插入 Markdown
    void OnMediaFilesDropped(const QStringList &localFiles);

    // 粘贴剪贴板里的图片数据：预留文件名 → 立即插入 Markdown 引用 → 后台线程写文件。
    // 写完之前底栏色块为橙色（参数含义见 MediaEditor::imagePasted）
    void OnImagePasted(const QByteArray &encoded, const QString &suffix, const QImage &image);

    // 后台写完一张粘贴的图片（在界面线程上调用）
    void OnPastedImageSaved(const QString &path, bool ok, const QString &error);

    // 按当前状态设置底栏色块颜色：保存失败为红色，图片后台保存中为橙色，
    // 有未保存修改为红色，否则为绿色
    void RefreshIndicator();

    QStringList GetWorkDirectoryFiles() const;

    // 返回是否成功打开了文档
    bool InitWorkDirectory();

    // 返回是否成功创建并打开了新文档
    bool CreateNewNoteInDirectory(const std::filesystem::path &dir);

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

    // 最近一次保存失败的文件与原因（成功保存或打开新文档后清空）
    QString last_save_error_;
    // 本轮连续保存失败是否已提示过用户（自动保存只提示一次，保存成功后重置）
    bool save_failure_notified_ = false;

    // 上次打开/保存/重载时 content.md 的大小与修改时间；disk_size_ < 0 表示未知
    qint64 disk_size_ = -1;
    QDateTime disk_mtime_;

    // 写入粘贴图片的后台线程（单线程，按粘贴顺序依次写，避免同时占用多份大图内存）
    QThreadPool image_save_pool_;
    // 已插入引用、但文件还没写完的粘贴图片数量
    int pending_image_saves_ = 0;
};
