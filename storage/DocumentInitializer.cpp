#include "DocumentInitializer.h"
#include <QFile>
#include <QDir>
#include <QDateTime>
#include <system_error>

std::filesystem::path DocumentInitializer::CreateNoteBundle(
    const std::filesystem::path &parent_dir,
    const std::wstring &title)
{
    QString qParent = QString::fromStdWString(parent_dir.wstring());
    QString qTitle = QString::fromStdWString(title);
    QString noteDir = qParent + "/" + qTitle + kBundleExtension;

    QDir().mkpath(noteDir + "/assets");

    {
        QFile file(noteDir + "/content.md");
        if (file.open(QIODevice::WriteOnly | QIODevice::Text))
        {
            file.write(QString("# %1\n\n").arg(qTitle).toUtf8());
            file.close();
        }
    }

    {
        QFile file(noteDir + "/meta.json");
        if (file.open(QIODevice::WriteOnly | QIODevice::Text))
        {
            qint64 now = QDateTime::currentSecsSinceEpoch();
            QString json = QString(
                               "{\n"
                               "    \"title\": \"%1\",\n"
                               "    \"created_at\": %2,\n"
                               "    \"updated_at\": %3,\n"
                               "    \"version\": 1\n"
                               "}\n")
                               .arg(qTitle)
                               .arg(now)
                               .arg(now);
            file.write(json.toUtf8());
            file.close();
        }
    }

    return std::filesystem::path(noteDir.toStdWString());
}

bool DocumentInitializer::IsValidNoteBundle(const std::filesystem::path &path)
{
    std::error_code ec;
    if (!std::filesystem::is_directory(path, ec))
        return false;
    if (ec)
        return false;
    auto ext = path.extension();
    if (ext != ".kbqnote" && ext != ".note")
        return false;

    bool has_content = std::filesystem::exists(path / "content.md", ec);
    bool has_meta = std::filesystem::exists(path / "meta.json", ec);

    return has_content && has_meta;
}
