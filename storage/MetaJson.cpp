#include "MetaJson.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <ctime>

DocumentMeta MetaJson::Load(const std::filesystem::path &meta_path)
{
    DocumentMeta meta{};
    QString qpath = QString::fromStdWString(meta_path.wstring());
    QFile file(qpath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return meta;

    QByteArray data = file.readAll();
    file.close();

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject())
    {

        return meta;
    }

    QJsonObject obj = doc.object();

    if (obj.contains("title"))
        meta.title = obj["title"].toString().toUtf8().toStdString();
    if (obj.contains("created_at"))
        meta.created_at = obj["created_at"].toVariant().toLongLong();
    if (obj.contains("updated_at"))
        meta.updated_at = obj["updated_at"].toVariant().toLongLong();
    if (obj.contains("version"))
        meta.version = obj["version"].toInt();

    return meta;
}

void MetaJson::Save(const std::filesystem::path &meta_path, const DocumentMeta &meta)
{
    QString qpath = QString::fromStdWString(meta_path.wstring());
    QFile file(qpath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return;

    QJsonObject obj;
    obj["title"] = QString::fromUtf8(meta.title);
    obj["created_at"] = static_cast<qint64>(meta.created_at);
    obj["updated_at"] = static_cast<qint64>(meta.updated_at);
    obj["version"] = meta.version;

    QJsonDocument doc(obj);
    file.write(doc.toJson(QJsonDocument::Indented));
}

DocumentMeta MetaJson::Create(const std::string &title)
{
    DocumentMeta meta;
    meta.title = title;
    meta.created_at = std::time(nullptr);
    meta.updated_at = meta.created_at;
    meta.version = 1;
    return meta;
}
