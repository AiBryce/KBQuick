#include "DocumentLoader.h"
#include <QFile>

std::string DocumentLoader::Load(const std::filesystem::path &path)
{

    QString qpath = QString::fromStdWString(path.wstring());
    QFile file(qpath);
    if (!file.open(QIODevice::ReadOnly))
    {
        return {};
    }

    qint64 size = file.size();
    std::string content;
    content.resize(static_cast<size_t>(size));
    qint64 read = file.read(content.data(), size);
    content.resize(static_cast<size_t>(read));
    return content;
}

bool DocumentLoader::Exists(const std::filesystem::path &path)
{
    return std::filesystem::exists(path);
}
