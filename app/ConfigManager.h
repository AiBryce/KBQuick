#pragma once
#include <QObject>
#include <QPoint>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <filesystem>

class ConfigManager : public QObject
{
    Q_OBJECT
public:
    explicit ConfigManager(QObject *parent = nullptr);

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

    std::filesystem::path GetWorkDirectory() const;

    bool HasWorkDocument() const;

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

    QString configFilePath() const;

    void doSave();

    QPoint window_pos_;
    QSize window_size_;
    QString work_document_;
    QStringList recent_files_;
    int clipboard_max_entries_ = 2000;
    bool clipboard_monitor_enabled_ = true;
    int clipboard_history_days_ = 180;
    int clipboard_file_max_lines_ = 10000;
    bool always_on_top_ = true;
    bool dirty_ = false;
    QTimer save_timer_;
};
