#include "ConfigManager.h"
#include <QApplication>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSaveFile>
#include <QFile>
#include <QSet>
#include <algorithm>

ConfigManager::ConfigManager(QObject *parent)
    : QObject(parent), window_pos_(100, 100), window_size_(800, 600)
{

    save_timer_.setSingleShot(true);
    save_timer_.setInterval(2000);
    QObject::connect(&save_timer_, &QTimer::timeout, [this]()
                     { doSave(); });
}

void ConfigManager::ensureSettingDir()
{
    QString dir = QApplication::applicationDirPath() + "/setting";
    QDir().mkpath(dir);
}

QString ConfigManager::configFilePath() const
{
    return QApplication::applicationDirPath() + "/setting/config.json";
}

void ConfigManager::Load()
{
    ensureSettingDir();
    QString path = configFilePath();

    if (!QFile::exists(path))
        return;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return;

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    if (!doc.isObject())
        return;
    QJsonObject obj = doc.object();

    if (obj.contains("window_x") && obj.contains("window_y"))
        window_pos_ = QPoint(obj["window_x"].toInt(), obj["window_y"].toInt());

    if (obj.contains("window_w") && obj.contains("window_h"))
        window_size_ = QSize(obj["window_w"].toInt(), obj["window_h"].toInt());

    if (obj.contains("work_document"))
        work_document_ = NormalizePath(obj["work_document"].toString());

    if (obj.contains("recent_files"))
    {
        // 旧版本可能存下了分隔符写法不同的重复项，读入时规范化并去重（保持原顺序）
        recent_files_.clear();
        QJsonArray arr = obj["recent_files"].toArray();
        for (const QJsonValue &v : arr)
        {
            const QString path = NormalizePath(v.toString());
            if (path.isEmpty())
                continue;
            const bool duplicate = std::any_of(recent_files_.cbegin(), recent_files_.cend(),
                                               [&path](const QString &f)
                                               { return SamePath(f, path); });
            if (!duplicate)
                recent_files_.append(path);
        }
    }

    if (obj.contains("recent_cursors"))
    {
        // 值写成 "行:列" 便于手改；格式不对的条目直接丢掉，不影响最近文件本身
        recent_cursors_.clear();
        const QJsonObject cursors = obj["recent_cursors"].toObject();
        for (auto it = cursors.constBegin(); it != cursors.constEnd(); ++it)
        {
            const QStringList parts = it.value().toString().split(QLatin1Char(':'));
            if (parts.size() != 2)
                continue;

            bool lineOk = false;
            bool colOk = false;
            const int line = parts.at(0).toInt(&lineOk);
            const int col = parts.at(1).toInt(&colOk);
            if (!lineOk || !colOk || line < 0 || col < 0)
                continue;

            const QString key = CursorKey(it.key());
            if (key.isEmpty())
                continue;
            recent_cursors_.insert(key, QPoint(line, col));
        }
    }

    if (obj.contains("clipboard_max_entries"))
        clipboard_max_entries_ = qMax(1, obj["clipboard_max_entries"].toInt());
    if (obj.contains("clipboard_monitor_enabled"))
        clipboard_monitor_enabled_ = obj["clipboard_monitor_enabled"].toBool();
    if (obj.contains("clipboard_history_days"))
        clipboard_history_days_ = qMax(1, obj["clipboard_history_days"].toInt());
    if (obj.contains("clipboard_file_max_lines"))
        clipboard_file_max_lines_ = qMax(100, obj["clipboard_file_max_lines"].toInt());
    if (obj.contains("media_size_limit_mb"))
        media_size_limit_mb_ = qMax(0, obj["media_size_limit_mb"].toInt());

    if (obj.contains("always_on_top"))
        always_on_top_ = obj["always_on_top"].toBool();
}

void ConfigManager::MarkDirty()
{
    dirty_ = true;
    save_timer_.start();
}

void ConfigManager::SaveNow()
{

    save_timer_.stop();
    if (dirty_)
    {
        doSave();
    }
}

void ConfigManager::doSave()
{
    ensureSettingDir();

    QJsonObject obj;
    obj["window_x"] = window_pos_.x();
    obj["window_y"] = window_pos_.y();
    obj["window_w"] = window_size_.width();
    obj["window_h"] = window_size_.height();
    if (!work_document_.isEmpty())
        obj["work_document"] = work_document_;
    if (!recent_files_.isEmpty())
    {
        QJsonArray arr;
        for (const QString &f : recent_files_)
            arr.append(f);
        obj["recent_files"] = arr;
    }

    // 只写仍在最近列表里的光标记录：路径被挤出列表后条目已无人读取，
    // 留着会让配置文件随使用不断变长
    if (!recent_cursors_.isEmpty())
    {
        QSet<QString> activeKeys;
        for (const QString &f : recent_files_)
            activeKeys.insert(CursorKey(f));

        QStringList staleKeys;
        QJsonObject cursors;
        for (auto it = recent_cursors_.constBegin(); it != recent_cursors_.constEnd(); ++it)
        {
            if (!activeKeys.contains(it.key()))
            {
                staleKeys.append(it.key());
                continue;
            }
            cursors[it.key()] = QStringLiteral("%1:%2").arg(it.value().x()).arg(it.value().y());
        }
        for (const QString &key : staleKeys)
            recent_cursors_.remove(key);

        if (!cursors.isEmpty())
            obj["recent_cursors"] = cursors;
    }
    obj["clipboard_max_entries"] = clipboard_max_entries_;
    obj["clipboard_monitor_enabled"] = clipboard_monitor_enabled_;
    obj["clipboard_history_days"] = clipboard_history_days_;
    obj["clipboard_file_max_lines"] = clipboard_file_max_lines_;
    obj["media_size_limit_mb"] = media_size_limit_mb_;
    obj["always_on_top"] = always_on_top_;

    QString path = configFilePath();
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly))
    {
        file.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
        file.commit();
    }

    dirty_ = false;
}

QPoint ConfigManager::GetWindowPosition() const { return window_pos_; }

void ConfigManager::SetWindowPosition(const QPoint &pos)
{
    // 只有标记为已修改，SaveNow() 才会写盘
    if (window_pos_ == pos)
        return;
    window_pos_ = pos;
    MarkDirty();
}

QSize ConfigManager::GetWindowSize() const { return window_size_; }

void ConfigManager::SetWindowSize(const QSize &size)
{
    if (window_size_ == size)
        return;
    window_size_ = size;
    MarkDirty();
}

QString ConfigManager::GetWorkDocument() const { return work_document_; }

void ConfigManager::SetWorkDocument(const QString &docPath) { work_document_ = NormalizePath(docPath); }

const QStringList &ConfigManager::GetRecentFiles() const { return recent_files_; }

QString ConfigManager::NormalizePath(const QString &path)
{
    if (path.isEmpty())
        return QString();
    return QDir::cleanPath(QDir::fromNativeSeparators(path));
}

bool ConfigManager::SamePath(const QString &a, const QString &b)
{
#ifdef Q_OS_WIN
    const Qt::CaseSensitivity cs = Qt::CaseInsensitive;
#else
    const Qt::CaseSensitivity cs = Qt::CaseSensitive;
#endif
    return QString::compare(NormalizePath(a), NormalizePath(b), cs) == 0;
}

void ConfigManager::AddRecentFile(const QString &filePath)
{
    const QString normalized = NormalizePath(filePath);
    RemoveRecentFile(normalized);

    recent_files_.prepend(normalized);

    while (recent_files_.size() > 20)
    {
        // 被挤出列表的路径不会再被打开，它的光标记录同步清掉，避免无限增长。
        // 这里不能反过来放进 RemoveRecentFile：AddRecentFile 自己就会调用它，
        // 那样每次打开文档都会把刚恢复的位置抹掉
        recent_cursors_.remove(CursorKey(recent_files_.last()));
        recent_files_.removeLast();
    }
}

std::optional<QPoint> ConfigManager::GetRecentCursorPosition(const QString &filePath) const
{
    const auto it = recent_cursors_.constFind(CursorKey(filePath));
    if (it == recent_cursors_.constEnd())
        return std::nullopt;
    return it.value();
}

void ConfigManager::SetRecentCursorPosition(const QString &filePath, int line, int col)
{
    const QString key = CursorKey(filePath);
    if (key.isEmpty())
        return;

    // 行列 0 与编辑器默认位置相同，不写条目：否则每打开一篇文档都会留下一条
    // 「回到开头」的冗余记录，凭空增加配置体积
    if (line <= 0 && col <= 0)
    {
        if (recent_cursors_.remove(key))
            MarkDirty();
        return;
    }

    const QPoint pos(qMax(0, line), qMax(0, col));
    const auto it = recent_cursors_.constFind(key);
    if (it != recent_cursors_.constEnd() && it.value() == pos)
        return;

    recent_cursors_.insert(key, pos);
    MarkDirty();
}

void ConfigManager::MoveRecentCursor(const QString &oldPath, const QString &newPath)
{
    const QString oldKey = CursorKey(oldPath);
    const QString newKey = CursorKey(newPath);
    // 只改大小写时两个键相同，不能当成「删掉自己」
    if (oldKey.isEmpty() || newKey.isEmpty() || oldKey == newKey)
        return;

    const auto it = recent_cursors_.constFind(oldKey);
    if (it == recent_cursors_.constEnd())
        return;

    recent_cursors_.insert(newKey, it.value());
    recent_cursors_.remove(oldKey);
    MarkDirty();
}

QString ConfigManager::CursorKey(const QString &filePath)
{
    const QString normalized = NormalizePath(filePath);
    if (normalized.isEmpty())
        return QString();
#ifdef Q_OS_WIN
    return normalized.toLower();
#else
    return normalized;
#endif
}

void ConfigManager::RemoveRecentFile(const QString &filePath)
{
    recent_files_.removeIf([&filePath](const QString &f)
                           { return SamePath(f, filePath); });
}

bool ConfigManager::HasWorkDocument() const
{
    if (work_document_.isEmpty())
        return false;
    return QDir(work_document_).exists();
}

std::filesystem::path ConfigManager::GetWorkDirectory() const
{
    if (work_document_.isEmpty())
        return {};
    QDir dir(work_document_);
    if (!dir.exists())
        return {};

    return std::filesystem::path(work_document_.toStdWString()).parent_path();
}
