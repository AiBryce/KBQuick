#include "clipboard/ClipboardStore.h"
#include "app/Logger.h"
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDateTime>
#include <QTimeZone>
#include <QRegularExpression>
#include <QHash>
#include <algorithm>
#include <utility>

namespace
{
    // 分片名是创建时间。新分片用 UTC 并带 "Z" 后缀；旧版本按本地时间命名、没有后缀。
    // 本地时间在夏令时回拨时会倒退，按名字排序会把新分片排到旧分片前面，所以统一换算成时间再排序
    const QString kChunkPattern = QStringLiteral("^\\d{8}_\\d{6}_\\d{3}Z?\\.jsonl$");
    const QString kChunkTimeFormat = QStringLiteral("yyyyMMdd_HHmmss_zzz");

    qint64 ChunkEpochMs(const QString &name)
    {
        QDateTime dt = QDateTime::fromString(name.left(19), kChunkTimeFormat);
        if (!dt.isValid())
            return 0;
        if (name.size() > 19 && name.at(19) == QLatin1Char('Z'))
            dt.setTimeZone(QTimeZone::UTC); // 保持各字段不变，按 UTC 解释
        return dt.toMSecsSinceEpoch();
    }

    QByteArray SerializeEntry(const ClipboardEntry &e)
    {
        QJsonObject obj;
        obj["id"] = e.id;
        obj["type"] = static_cast<int>(e.type);
        if (!e.text.isEmpty())
            obj["text"] = e.text;
        if (!e.image_path.isEmpty())
            obj["image"] = e.image_path;
        if (!e.thumb_path.isEmpty())
            obj["thumb"] = e.thumb_path;
        obj["ts"] = e.timestamp;
        obj["pinned"] = e.pinned;
        obj["hash"] = QString::fromLatin1(e.content_hash.toHex());
        return QJsonDocument(obj).toJson(QJsonDocument::Compact) + "\n";
    }

    ClipboardEntry ParseLine(const QByteArray &line)
    {
        ClipboardEntry e;
        QJsonDocument doc = QJsonDocument::fromJson(line);
        if (!doc.isObject())
            return e;
        const QJsonObject obj = doc.object();
        e.id = obj["id"].toVariant().toLongLong();
        e.type = static_cast<ContentType>(obj["type"].toInt());
        e.text = obj["text"].toString();
        e.image_path = obj["image"].toString();
        e.thumb_path = obj["thumb"].toString();
        e.timestamp = obj["ts"].toVariant().toLongLong();
        e.pinned = obj["pinned"].toBool();
        e.content_hash = QByteArray::fromHex(obj["hash"].toString().toLatin1());
        return e;
    }
}

ClipboardStore::ClipboardStore(const QString &dataDir, QObject *parent)
    : QObject(parent), data_dir_(dataDir), history_dir_(dataDir + "/history")
{

    save_timer_.setSingleShot(true);
    save_timer_.setInterval(1000);
    connect(&save_timer_, &QTimer::timeout,
            this, &ClipboardStore::Flush);
}

void ClipboardStore::Load()
{
    QDir().mkpath(data_dir_);
    QDir().mkpath(history_dir_);

    MigrateLegacyFile();
    ScanChunks();
    LoadWindowFromDisk();
    TrimToCap();

    KB_LOG_INFO("ClipboardStore: loaded {} entries from {} chunks, next_id={}, days={}",
                entries_.size(), chunk_files_.size(), next_id_, history_days_);
}

void ClipboardStore::MigrateLegacyFile()
{
    const QString legacy = data_dir_ + "/history.jsonl";
    if (!QFile::exists(legacy))
        return;

    QVector<ClipboardEntry> old;
    QFile file(legacy);
    if (file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        while (!file.atEnd())
        {
            const QByteArray line = file.readLine().trimmed();
            if (line.isEmpty())
                continue;
            ClipboardEntry e = ParseLine(line);
            if (e.id > 0)
                old.append(e);
        }
        file.close();
    }
    QFile::remove(legacy);
    if (old.isEmpty())
        return;

    const qint64 ts = old.last().timestamp > 0 ? old.last().timestamp
                                               : QDateTime::currentMSecsSinceEpoch();
    const QString name = ChunkName(ts);
    QSaveFile out(history_dir_ + "/" + name);
    if (out.open(QIODevice::WriteOnly))
    {
        for (const ClipboardEntry &e : old)
            out.write(SerializeEntry(e));
        if (out.commit())
        {
            KB_LOG_INFO("ClipboardStore: migrated legacy history.jsonl -> {}", name.toStdString());
        }
    }
}

void ClipboardStore::ScanChunks()
{
    chunk_files_.clear();
    chunk_unloaded_front_.clear();
    chunk_unloaded_back_.clear();
    dirty_chunks_.clear();
    tail_disk_lines_ = 0;

    const QRegularExpression re(kChunkPattern);
    const QStringList names = QDir(history_dir_).entryList({"*.jsonl"}, QDir::Files, QDir::Name);
    QVector<std::pair<qint64, QString>> sorted;
    for (const QString &n : names)
    {
        if (!re.match(n).hasMatch())
            continue;
        sorted.append({ChunkEpochMs(n), n});
    }
    // 按分片名对应的时间排序（同时兼容旧的本地时间命名和新的 UTC 命名）
    std::stable_sort(sorted.begin(), sorted.end(),
                     [](const auto &a, const auto &b)
                     { return a.first < b.first; });
    for (const auto &item : sorted)
    {
        chunk_files_.append(item.second);
        chunk_unloaded_front_.append(0);
        chunk_unloaded_back_.append(0);
    }
    if (chunk_files_.isEmpty())
        return;

    // 启动时只读末尾分片：需要它的行数决定何时轮换，并修复可能写了一半的最后一行。
    // 较早分片的未加载计数只在 LoadWindowFromDisk / LoadOlder 真正读取该分片时才会用到并设置，
    // 不必在启动时把全部历史读一遍（历史越多启动越慢）
    const int last = chunk_files_.size() - 1;
    QFile f(history_dir_ + "/" + chunk_files_[last]);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QByteArray all = f.readAll();
    f.close();

    int lines = 0;
    int lastLineStart = -1;
    const char *data = all.constData();
    int prev = 0;
    for (int k = 0; k < all.size(); ++k)
    {
        if (data[k] == '\n')
        {
            ++lines;
            prev = k + 1;
        }
    }
    if (prev < all.size())
    {
        ++lines;
        lastLineStart = prev;
    }

    if (lastLineStart >= 0 && !QJsonDocument::fromJson(all.mid(lastLineStart)).isObject())
    {
        QFile tf(history_dir_ + "/" + chunk_files_[last]);
        if (tf.open(QIODevice::WriteOnly | QIODevice::Truncate))
        {
            tf.write(all.left(lastLineStart));
            tf.close();
            --lines;
            KB_LOG_WARN("ClipboardStore: truncated partial tail line in {}",
                        chunk_files_[last].toStdString());
        }
    }
    tail_disk_lines_ = lines;
}

void ClipboardStore::LoadWindowFromDisk()
{
    entries_.clear();
    entry_chunk_.clear();
    pending_appends_.clear();
    append_count_ = 0;
    next_id_ = 1;

    qint64 maxId = 0;
    int need = max_entries_;
    const qint64 cutoff = CutoffMs();
    for (int i = chunk_files_.size() - 1; i >= 0 && need > 0; --i)
    {
        const QVector<ClipboardEntry> disk = ReadChunkFile(chunk_files_[i]);
        QVector<ClipboardEntry> loadable;
        for (const ClipboardEntry &e : disk)
        {
            // 最大 id 要算上已过期的记录：最新分片全部过期时若只看未过期的，
            // next_id_ 会回到 1，与磁盘上已有的 id 重复
            maxId = qMax(maxId, e.id);
            if (e.timestamp >= cutoff)
            {
                loadable.append(e);
            }
        }
        if (loadable.isEmpty())
        {
            // An empty or unreadable chunk must not hide older history.
            // If the chunk has records but all are outside the retention
            // window, older chunks are outside it as well.
            if (disk.isEmpty())
                continue;
            break;
        }
        const int take = qMin(need, loadable.size());
        // The window is filled from the newest chunk backwards, so a chunk
        // that only partially fits must contribute its newest entries.
        const int start = loadable.size() - take;
        for (int k = take - 1; k >= 0; --k)
        {
            entries_.prepend(loadable[start + k]);
            entry_chunk_.prepend(i);
        }
        chunk_unloaded_front_[i] = disk.size() - take;
        chunk_unloaded_back_[i] = 0;
        need -= take;
    }
    next_id_ = maxId + 1;
}

void ClipboardStore::SetMaxEntries(int max)
{
    max_entries_ = qMax(1, max);
    TrimToCap();
}

void ClipboardStore::SetHistoryDays(int days)
{
    history_days_ = qMax(1, days);
    TrimByCutoff();
}

void ClipboardStore::SetFileMaxLines(int lines)
{
    file_max_lines_ = qMax(100, lines);
}

void ClipboardStore::Append(const CapturedContent &content)
{
    ClipboardEntry e;
    e.id = next_id_++;
    e.type = content.type;
    e.timestamp = QDateTime::currentMSecsSinceEpoch();
    e.content_hash = content.content_hash;
    e.text = content.text;

    if (content.type == ContentType::Image && !content.image.isNull())
    {
        SaveImage(content.image, e);
    }

    if (chunk_files_.isEmpty())
        RotateTail();
    const int back = chunk_files_.size() - 1;
    entries_.append(e);
    entry_chunk_.append(back);
    pending_appends_.append(e);
    ++append_count_;
    ScheduleSave();
    TrimToCap();
    KB_LOG_DEBUG("ClipboardStore: appended id={} window={}", e.id, entries_.size());
}

void ClipboardStore::Flush()
{
    save_timer_.stop();
    if (!dirty_)
        return;
    AppendPendingLines();
    for (int idx : dirty_chunks_)
        RewriteChunk(idx);
    dirty_chunks_.clear();
    dirty_ = false;
}

void ClipboardStore::AppendPendingLines()
{
    if (pending_appends_.isEmpty())
        return;
    if (chunk_files_.isEmpty())
        RotateTail();

    QFile file;
    int written = 0;
    for (int j = 0; j < pending_appends_.size(); ++j)
    {
        if (tail_disk_lines_ >= file_max_lines_)
        {
            if (file.isOpen())
                file.close();
            const int newIndex = RotateTail();
            const int base = entries_.size() - pending_appends_.size();
            for (int k = j; k < pending_appends_.size(); ++k)
            {
                entry_chunk_[base + k] = newIndex;
            }
        }
        if (!file.isOpen())
        {
            file.setFileName(history_dir_ + "/" + chunk_files_.last());
            if (!file.open(QIODevice::Append | QIODevice::Text))
            {
                KB_LOG_ERROR("ClipboardStore: append tail open failed");
                break;
            }
        }
        file.write(SerializeEntry(pending_appends_[j]));
        ++tail_disk_lines_;
        ++written;
    }
    if (file.isOpen())
        file.close();
    if (written > 0)
        pending_appends_.remove(0, written);
    KB_LOG_DEBUG("ClipboardStore: flushed {} pending lines, tail_lines={}",
                 written, tail_disk_lines_);
}

void ClipboardStore::RewriteChunk(int index, qint64 excludeId)
{
    const QString path = history_dir_ + "/" + chunk_files_[index];

    QHash<qint64, ClipboardEntry> map;
    if (QFile::exists(path))
    {
        const QVector<ClipboardEntry> disk = ReadChunkFile(chunk_files_[index]);
        for (const ClipboardEntry &e : disk)
            map.insert(e.id, e);
    }
    // 只合并已经写到磁盘上的记录；待追加的记录稍后由 AppendPendingLines 写入，
    // 在这里写进去会导致同一条记录出现两次
    const int pendingBase = entries_.size() - pending_appends_.size();
    for (int i = 0; i < pendingBase; ++i)
    {
        if (entry_chunk_[i] == index)
            map.insert(entries_[i].id, entries_[i]);
    }
    if (excludeId > 0)
        map.remove(excludeId);

    QVector<qint64> ids = map.keys();
    std::sort(ids.begin(), ids.end());
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly))
    {
        KB_LOG_ERROR("ClipboardStore: rewrite chunk open failed: {}",
                     chunk_files_[index].toStdString());
        return;
    }
    for (qint64 id : ids)
        out.write(SerializeEntry(map.value(id)));
    if (!out.commit())
    {
        KB_LOG_ERROR("ClipboardStore: rewrite chunk commit failed: {}",
                     chunk_files_[index].toStdString());
    }
    else if (index == chunk_files_.size() - 1)
    {
        // 末尾分片的行数决定何时轮换到新分片，重写后同步
        tail_disk_lines_ = static_cast<int>(ids.size());
    }
    KB_LOG_DEBUG("ClipboardStore: rewrote chunk {} ({} lines)",
                 chunk_files_[index].toStdString(), ids.size());
}

void ClipboardStore::Remove(qint64 id)
{
    // RewriteChunk 会把内存里属于该分片的记录都写进文件；还没追加到磁盘的记录
    // 之后会被 AppendPendingLines 再追加一次，造成重复。先把待追加的记录落盘
    AppendPendingLines();
    for (int i = 0; i < entries_.size(); ++i)
    {
        if (entries_[i].id != id)
            continue;
        RemoveImageFiles(entries_[i]);
        const int chunk = entry_chunk_[i];
        // 追加失败时记录可能仍在待追加队列里，一并移除，否则之后会被重新写回
        const int pendingBase = entries_.size() - pending_appends_.size();
        if (i >= pendingBase)
            pending_appends_.removeAt(i - pendingBase);
        entries_.removeAt(i);
        entry_chunk_.removeAt(i);
        RewriteChunk(chunk, id);
        KB_LOG_DEBUG("ClipboardStore: removed id={}", id);
        return;
    }
}

void ClipboardStore::SetPinned(qint64 id, bool pinned)
{
    AppendPendingLines(); // 原因同 Remove()
    for (int i = 0; i < entries_.size(); ++i)
    {
        if (entries_[i].id != id)
            continue;
        entries_[i].pinned = pinned;
        RewriteChunk(entry_chunk_[i]);
        return;
    }
}

int ClipboardStore::LoadOlder(int count)
{
    if (count <= 0 || entries_.isEmpty())
        return 0;
    Flush();

    int loadedTotal = 0;
    const qint64 cutoff = CutoffMs();
    while (loadedTotal < count)
    {
        const int frontChunk = entry_chunk_.front();
        QVector<ClipboardEntry> slice;
        int srcChunk = -1;

        if (chunk_unloaded_front_[frontChunk] > 0)
        {

            const QVector<ClipboardEntry> disk = ReadChunkFile(chunk_files_[frontChunk]);
            const int unloaded = qMin<int>(chunk_unloaded_front_[frontChunk], disk.size());
            QVector<ClipboardEntry> loadable;
            for (int k = 0; k < unloaded; ++k)
            {
                if (disk[k].timestamp >= cutoff)
                    loadable.append(disk[k]);
            }
            if (loadable.isEmpty())
                break;
            const int take = qMin(count - loadedTotal, loadable.size());
            slice = loadable.mid(loadable.size() - take, take);
            srcChunk = frontChunk;
            chunk_unloaded_front_[frontChunk] = unloaded - take;
        }
        else if (frontChunk > 0)
        {

            const int prev = frontChunk - 1;
            const QVector<ClipboardEntry> disk = ReadChunkFile(chunk_files_[prev]);
            QVector<ClipboardEntry> loadable;
            for (const ClipboardEntry &e : disk)
            {
                if (e.timestamp >= cutoff)
                    loadable.append(e);
            }
            if (loadable.isEmpty())
                break;
            const int take = qMin(count - loadedTotal, loadable.size());
            slice = loadable.mid(loadable.size() - take, take);
            srcChunk = prev;
            chunk_unloaded_front_[prev] = disk.size() - take;
        }
        else
        {
            break;
        }

        for (int k = slice.size() - 1; k >= 0; --k)
        {
            entries_.prepend(slice[k]);
            entry_chunk_.prepend(srcChunk);
        }
        loadedTotal += slice.size();
    }

    if (loadedTotal == 0)
        return 0;

    const int excess = entries_.size() - max_entries_;
    int droppedBack = 0;
    if (excess > 0)
    {
        DropBack(excess);
        droppedBack = excess;
    }
    emit WindowShifted(loadedTotal, 0, 0, droppedBack);
    KB_LOG_DEBUG("ClipboardStore: LoadOlder loaded={} droppedBack={}", loadedTotal, droppedBack);
    return loadedTotal;
}

int ClipboardStore::LoadNewer(int count)
{
    if (count <= 0 || entries_.isEmpty())
        return 0;
    Flush();

    // Pick the oldest chunk that has entries unloaded from its back. It is
    // adjacent to the current window, so loading it first preserves order;
    // starting from the newest chunk would append later chunks before the
    // missing ones and leave a gap in the list.
    int srcChunk = -1;
    for (int c = 0; c < chunk_files_.size(); ++c)
    {
        if (chunk_unloaded_back_[c] > 0)
        {
            srcChunk = c;
            break;
        }
    }
    if (srcChunk < 0)
        return 0;

    const QVector<ClipboardEntry> disk = ReadChunkFile(chunk_files_[srcChunk]);
    const int unloaded = qMin<int>(chunk_unloaded_back_[srcChunk], disk.size());
    const qint64 cutoff = CutoffMs();
    QVector<ClipboardEntry> loadable;
    for (int k = disk.size() - unloaded; k < disk.size(); ++k)
    {
        if (disk[k].timestamp >= cutoff)
            loadable.append(disk[k]);
    }
    if (loadable.isEmpty())
    {
        chunk_unloaded_back_[srcChunk] = 0;
        return 0;
    }
    const int take = qMin(count, loadable.size());

    const int insertPos = entries_.size() - append_count_;
    QVector<ClipboardEntry> newEntries = entries_;
    QVector<int> newChunks = entry_chunk_;
    newEntries.insert(insertPos, take, ClipboardEntry());
    newChunks.insert(insertPos, take, srcChunk);
    for (int k = 0; k < take; ++k)
    {
        newEntries[insertPos + k] = loadable[k];
        newChunks[insertPos + k] = srcChunk;
    }
    entries_ = newEntries;
    entry_chunk_ = newChunks;
    chunk_unloaded_back_[srcChunk] = unloaded - take;

    const int excess = entries_.size() - max_entries_;
    int droppedFront = 0;
    if (excess > 0)
    {
        DropFront(excess);
        droppedFront = excess;
    }
    emit WindowShifted(0, take, droppedFront, 0);
    KB_LOG_DEBUG("ClipboardStore: LoadNewer loaded={} droppedFront={}", take, droppedFront);
    return take;
}

int ClipboardStore::RotateTail()
{
    qint64 ts = QDateTime::currentMSecsSinceEpoch();
    QString name = ChunkName(ts);

    while (QFile::exists(history_dir_ + "/" + name))
    {
        ++ts;
        name = ChunkName(ts);
    }
    chunk_files_.append(name);
    chunk_unloaded_front_.append(0);
    chunk_unloaded_back_.append(0);
    tail_disk_lines_ = 0;
    return chunk_files_.size() - 1;
}

QString ClipboardStore::ChunkName(qint64 tsMs) const
{
    // UTC 不受夏令时影响，分片名随时间单调递增
    return QDateTime::fromMSecsSinceEpoch(tsMs, QTimeZone::UTC).toString(kChunkTimeFormat) +
           QStringLiteral("Z.jsonl");
}

qint64 ClipboardStore::CutoffMs() const
{
    return QDateTime::currentMSecsSinceEpoch() - history_days_ * 86400000LL;
}

void ClipboardStore::ScheduleSave()
{
    dirty_ = true;
    save_timer_.start();
}

void ClipboardStore::TrimToCap()
{
    if (entries_.size() <= max_entries_)
        return;
    const int dropped = entries_.size() - max_entries_;
    DropFront(dropped);
    emit WindowShifted(0, 0, dropped, 0);
}

void ClipboardStore::PruneExpired()
{
    TrimByCutoff();
}

void ClipboardStore::TrimByCutoff()
{
    const qint64 cutoff = CutoffMs();
    int dropped = 0;
    while (!entries_.isEmpty() && entries_.front().timestamp < cutoff)
    {
        DropFront(1);
        ++dropped;
    }
    if (dropped > 0)
        emit WindowShifted(0, 0, dropped, 0);
}

void ClipboardStore::DropFront(qint64 count)
{
    for (qint64 k = 0; k < count && !entries_.isEmpty(); ++k)
    {
        const int chunk = entry_chunk_.front();
        const int pendingBase = entries_.size() - pending_appends_.size();
        const bool isPending = pendingBase <= 0 && !pending_appends_.isEmpty();
        if (isPending)
        {
            pending_appends_.removeFirst();
            if (append_count_ > 0)
                --append_count_;
        }
        else
        {
            ++chunk_unloaded_front_[chunk];
        }
        entries_.removeFirst();
        entry_chunk_.removeFirst();
    }
}

void ClipboardStore::DropBack(qint64 count)
{
    for (qint64 k = 0; k < count && !entries_.isEmpty(); ++k)
    {
        const int chunk = entry_chunk_.last();
        const int pendingBase = entries_.size() - pending_appends_.size();
        const bool isPending = !pending_appends_.isEmpty() && (entries_.size() - 1) >= pendingBase;
        if (isPending)
        {
            pending_appends_.pop_back();
        }
        else
        {
            ++chunk_unloaded_back_[chunk];
        }
        if (append_count_ > 0)
            --append_count_;
        entries_.removeLast();
        entry_chunk_.removeLast();
    }
}

void ClipboardStore::Clear()
{
    const int oldCount = entries_.size();
    entries_.clear();
    entry_chunk_.clear();
    pending_appends_.clear();
    append_count_ = 0;
    chunk_files_.clear();
    chunk_unloaded_front_.clear();
    chunk_unloaded_back_.clear();
    dirty_chunks_.clear();
    tail_disk_lines_ = 0;
    QDir(history_dir_).removeRecursively();
    QDir(data_dir_ + "/images").removeRecursively();
    QDir().mkpath(history_dir_);
    dirty_ = false;
    save_timer_.stop();
    KB_LOG_INFO("ClipboardStore: cleared all entries");
    emit WindowShifted(0, 0, oldCount, 0);
}

QVector<ClipboardEntry> ClipboardStore::ReadChunkFile(const QString &fileName) const
{
    QVector<ClipboardEntry> out;
    QFile file(history_dir_ + "/" + fileName);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return out;
    while (!file.atEnd())
    {
        const QByteArray line = file.readLine().trimmed();
        if (line.isEmpty())
            continue;
        ClipboardEntry e = ParseLine(line);
        if (e.id > 0)
            out.append(e);
    }
    file.close();
    return out;
}

void ClipboardStore::SaveImage(const QImage &image, ClipboardEntry &entry)
{
    const QString hashHex = QString::fromLatin1(entry.content_hash.toHex());
    const QString dirPath = data_dir_ + "/images/" + QDateTime::currentDateTime().toString("yyyy/MM/dd");
    if (!QDir().mkpath(dirPath))
    {
        KB_LOG_ERROR("ClipboardStore: mkpath failed: {}", dirPath.toStdString());
        return;
    }

    // 文件名带上条目 id：每条记录有自己的图片文件，同一天的两张图不会互相覆盖，
    // 删除一条记录也不会删掉另一条记录正在使用的文件
    const QString base = dirPath + "/" + QString::number(entry.id) + "_" + hashHex;
    if (image.save(base + ".png", "PNG"))
    {
        entry.image_path = QDir(data_dir_).relativeFilePath(base + ".png");
        const QImage thumb = image.scaled(QSize(200, 200),
                                          Qt::KeepAspectRatio,
                                          Qt::SmoothTransformation);
        if (thumb.save(base + "_thumb.png", "PNG"))
        {
            entry.thumb_path = QDir(data_dir_).relativeFilePath(base + "_thumb.png");
        }
    }
}

void ClipboardStore::RemoveImageFiles(const ClipboardEntry &entry)
{
    if (!entry.image_path.isEmpty())
    {
        QFile::remove(data_dir_ + "/" + entry.image_path);
    }
    if (!entry.thumb_path.isEmpty())
    {
        QFile::remove(data_dir_ + "/" + entry.thumb_path);
    }
}

QString ClipboardStore::ResolvePath(const QString &relative) const
{
    if (relative.isEmpty())
        return {};
    return QDir(data_dir_).absoluteFilePath(relative);
}
