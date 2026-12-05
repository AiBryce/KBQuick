#pragma once
#include <QObject>
#include <QHash>
#include <QPoint>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <filesystem>
#include <optional>


// some configuration settings of the qt application all are saved to this class
// the settings are loaded from the config.json file
// the settings are saved to the config.json file
class ConfigManager : public QObject
{
    Q_OBJECT
public:
    explicit ConfigManager(QObject *parent = nullptr);

    // load the configuration from the config.json file
    void Load();

    void MarkDirty();

    void SaveNow();

    QPoint GetWindowPosition() const;

    void SetWindowPosition(const QPoint &pos);

    QSize GetWindowSize() const;

    void SetWindowSize(const QSize &size);

    QString GetWorkDocument() const;

    void SetWorkDocument(const QString &docPath);

    const QStringList &GetRecentFiles() const;

    void AddRecentFile(const QString &filePath);

    void RemoveRecentFile(const QString &filePath);

    // 最近文件的光标位置，行列均从 0 开始。与 recent_files 平级存放：
    // 旧的 recent_files 结构保持原样，旧版本读到新键会直接忽略
    std::optional<QPoint> GetRecentCursorPosition(const QString &filePath) const;

    void SetRecentCursorPosition(const QString &filePath, int line, int col);

    // 文档重命名后把光标记录迁到新路径，旧键不存在时什么也不做
    void MoveRecentCursor(const QString &oldPath, const QString &newPath);

    std::filesystem::path GetWorkDirectory() const;

    bool HasWorkDocument() const;

    // 统一路径写法：正斜杠 + cleanPath。std::filesystem 拼出的 "D:/Notes\a.kbqnote"
    // 和 Qt 给出的 "D:/Notes/a.kbqnote" 按字符串比较不相等，会造成最近文件重复、高亮失效
    static QString NormalizePath(const QString &path);

    // 规范化后比较两个路径是否指向同一位置（Windows 下不区分大小写）
    static bool SamePath(const QString &a, const QString &b);

    int GetClipboardMaxEntries() const { return clipboard_max_entries_; }

    void SetClipboardMaxEntries(int max)
    {
        clipboard_max_entries_ = qMax(1, max);
        emit ClipboardMaxEntriesChanged(clipboard_max_entries_);
    }

    bool IsClipboardMonitorEnabled() const { return clipboard_monitor_enabled_; }

    void SetClipboardMonitorEnabled(bool enabled) { clipboard_monitor_enabled_ = enabled; }

    int GetClipboardHistoryDays() const { return clipboard_history_days_; }

    void SetClipboardHistoryDays(int days)
    {
        clipboard_history_days_ = qMax(1, days);
        emit ClipboardHistoryDaysChanged(clipboard_history_days_);
    }

    int GetClipboardFileMaxLines() const { return clipboard_file_max_lines_; }

    void SetClipboardFileMaxLines(int lines)
    {
        clipboard_file_max_lines_ = qMax(100, lines);
        emit ClipboardFileMaxLinesChanged(clipboard_file_max_lines_);
    }

    int GetMediaSizeLimitMb() const { return media_size_limit_mb_; }

    void SetMediaSizeLimitMb(int mb)
    {
        media_size_limit_mb_ = qMax(0, mb); // 0 = 不限制
        MarkDirty();
    }

    bool IsAlwaysOnTop() const { return always_on_top_; }

    void SetAlwaysOnTop(bool on)
    {
        always_on_top_ = on;
        MarkDirty();
    }

signals:

    void ClipboardMaxEntriesChanged(int max);

    void ClipboardHistoryDaysChanged(int days);

    void ClipboardFileMaxLinesChanged(int lines);

private:
    void ensureSettingDir();

    // 光标表的键：规范化 + Windows 下统一小写，让同一文件的不同写法落到同一项，
    // 只改大小写的重命名也不会产生第二个键
    static QString CursorKey(const QString &filePath);

    QString configFilePath() const;

    void doSave();

    QPoint window_pos_;
    QSize window_size_;
    QString work_document_;
    QStringList recent_files_;
    QHash<QString, QPoint> recent_cursors_;
    int clipboard_max_entries_ = 2000;
    bool clipboard_monitor_enabled_ = true;
    int clipboard_history_days_ = 180;
    int clipboard_file_max_lines_ = 10000;
    int media_size_limit_mb_ = 10; // 媒体导入大小阈值（MB），0 = 不限制
    bool always_on_top_ = true;
    bool dirty_ = false;
    QTimer save_timer_;
};
