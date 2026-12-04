#pragma once
#include <QObject>
#include <QTimer>
#include <QVector>

#include "clipboard/ClipboardEntry.h"

class ClipboardStore : public QObject
{
    Q_OBJECT
public:
    explicit ClipboardStore(const QString &dataDir, QObject *parent = nullptr);

    void Load();

    void Flush();

    void SetMaxEntries(int max);

    int MaxEntries() const { return max_entries_; }

    void SetHistoryDays(int days);

    int HistoryDays() const { return history_days_; }

    void SetFileMaxLines(int lines);

    int FileMaxLines() const { return file_max_lines_; }

    const QVector<ClipboardEntry> &Entries() const { return entries_; }

    int Count() const { return entries_.size(); }

    QString ResolvePath(const QString &relative) const;

    void Clear();

    // 把超出显示边界（history_days_）的记录移出内存窗口（磁盘数据保留）
    void PruneExpired();

    int LoadOlder(int count);

    int LoadNewer(int count);

public slots:

    void Append(const CapturedContent &content);

    void Remove(qint64 id);

    void SetPinned(qint64 id, bool pinned);

signals:

    void WindowShifted(int prepended, int insertedBack, int droppedFront, int droppedBack);

private:
    QString ChunkName(qint64 tsMs) const;

    void MigrateLegacyFile();

    void ScanChunks();

    QVector<ClipboardEntry> ReadChunkFile(const QString &fileName) const;

    void LoadWindowFromDisk();

    void AppendPendingLines();

    void RewriteChunk(int index, qint64 excludeId = -1);

    int RotateTail();

    void TrimToCap();

    void TrimByCutoff();

    void DropFront(qint64 count);

    void DropBack(qint64 count);

    qint64 CutoffMs() const;

    void ScheduleSave();

    void SaveImage(const QImage &image, ClipboardEntry &entry);

    void RemoveImageFiles(const ClipboardEntry &entry);

    QString data_dir_;
    QString history_dir_;
    QVector<QString> chunk_files_;
    QVector<int> chunk_unloaded_front_;
    QVector<int> chunk_unloaded_back_;
    QVector<int> dirty_chunks_;
    QVector<ClipboardEntry> entries_;
    QVector<int> entry_chunk_;
    QVector<ClipboardEntry> pending_appends_;
    int max_entries_ = 2000;
    int history_days_ = 180;
    int file_max_lines_ = 10000;
    int tail_disk_lines_ = 0;
    int append_count_ = 0;
    qint64 next_id_ = 1;
    bool dirty_ = false;
    QTimer save_timer_;
};
