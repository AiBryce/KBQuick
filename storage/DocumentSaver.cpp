#include "DocumentSaver.h"
#include <QFile>
#include <QDir>
#include <system_error>

DocumentSaver::DocumentSaver()
    : dirty_(false), auto_save_enabled_(true)
{
}

void DocumentSaver::Save(const std::filesystem::path &path, const std::string &content)
{

    QString dirPath = QString::fromStdWString(path.parent_path().wstring());
    if (!QDir(dirPath).exists())
    {
        QDir().mkpath(dirPath);
    }

    std::filesystem::path tmp_path = path;
    tmp_path += ".tmp";

    {
        QString qpath = QString::fromStdWString(tmp_path.wstring());
        QFile file(qpath);
        if (!file.open(QIODevice::WriteOnly))
            return;
        file.write(content.data(), static_cast<qint64>(content.size()));
        file.close();
    }

    std::error_code ec;
    std::filesystem::rename(tmp_path, path, ec);

    if (!ec)
    {
        dirty_ = false;
        last_save_path_ = path;
    }
}

void DocumentSaver::MarkDirty()
{
    dirty_ = true;
}

void DocumentSaver::SetAutoSaveEnabled(bool enabled)
{
    auto_save_enabled_ = enabled;
}

bool DocumentSaver::IsDirty() const
{
    return dirty_;
}

std::filesystem::path DocumentSaver::GetLastSavePath() const
{
    return last_save_path_;
}
