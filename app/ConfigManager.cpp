#include "ConfigManager.h"
#include <QApplication>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSaveFile>
#include <QFile>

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
        work_document_ = obj["work_document"].toString();

    if (obj.contains("recent_files"))
    {
        recent_files_.clear();
        QJsonArray arr = obj["recent_files"].toArray();
        for (const QJsonValue &v : arr)
            recent_files_.append(v.toString());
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

void ConfigManager::SetWindowPosition(const QPoint &pos) { window_pos_ = pos; }

QSize ConfigManager::GetWindowSize() const { return window_size_; }

void ConfigManager::SetWindowSize(const QSize &size) { window_size_ = size; }

QString ConfigManager::GetWorkDocument() const { return work_document_; }

void ConfigManager::SetWorkDocument(const QString &docPath) { work_document_ = docPath; }

const QStringList &ConfigManager::GetRecentFiles() const { return recent_files_; }

void ConfigManager::AddRecentFile(const QString &filePath)
{

    recent_files_.removeAll(filePath);

    recent_files_.prepend(filePath);

    while (recent_files_.size() > 20)
        recent_files_.removeLast();
}

void ConfigManager::RemoveRecentFile(const QString &filePath)
{
    recent_files_.removeAll(filePath);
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
