#include "DocumentInitializer.h"
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <stdexcept>
#include <system_error>

namespace
{
    std::runtime_error MakeError(const QString &message)
    {
        return std::runtime_error(message.toStdString()); // UTF-8
    }

    // 以 NewOnly 方式新建并写入文件：文件已存在时直接失败，绝不覆盖。
    // 写入失败时删除这个刚创建的文件。
    bool WriteNewFile(const QString &path, const QByteArray &data, QString *error)
    {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly | QIODevice::Text))
        {
            *error = file.errorString();
            return false;
        }
        if (file.write(data) != data.size() || !file.flush())
        {
            *error = file.errorString();
            file.close();
            file.remove();
            return false;
        }
        file.close();
        return true;
    }
}

std::filesystem::path DocumentInitializer::CreateNoteBundle(
    const std::filesystem::path &parent_dir,
    const std::wstring &title)
{
    const QString qParent = QString::fromStdWString(parent_dir.wstring());
    const QString qTitle = QString::fromStdWString(title);
    const QString bundleName = qTitle + QLatin1String(kBundleExtension);
    const QString noteDir = qParent + QLatin1Char('/') + bundleName;
    const QString nativeNoteDir = QDir::toNativeSeparators(noteDir);

    // 目标已存在（目录、文件或隐藏项）时直接失败，绝不在已有文档上写入。
    // QDir::mkdir 在目录已存在时同样返回 false，检查之后被其他程序抢先创建也不会误用。
    if (QFileInfo::exists(noteDir))
        throw MakeError(QString::fromUtf8("文档已存在：%1").arg(nativeNoteDir));
    QDir parent(qParent);
    if (!parent.mkdir(bundleName))
        throw MakeError(QString::fromUtf8("无法创建文档目录：%1").arg(nativeNoteDir));

    // 之后任一步失败，都只删除本次新建的文件和空目录（rmdir 不会删除非空目录），
    // 不留下残缺的文档目录
    QDir bundle(noteDir);
    QString error;

    if (!bundle.mkdir(QStringLiteral("assets")))
    {
        parent.rmdir(bundleName);
        throw MakeError(QString::fromUtf8("无法创建资源目录：%1").arg(QDir::toNativeSeparators(bundle.filePath(QStringLiteral("assets")))));
    }

    const QString contentPath = bundle.filePath(QStringLiteral("content.md"));
    if (!WriteNewFile(contentPath, QString("# %1\n\n").arg(qTitle).toUtf8(), &error))
    {
        bundle.rmdir(QStringLiteral("assets"));
        parent.rmdir(bundleName);
        throw MakeError(QString::fromUtf8("无法写入 %1：%2").arg(QDir::toNativeSeparators(contentPath), error));
    }

    // 用 QJsonObject 生成 meta.json，标题中的引号、反斜杠会被正确转义
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QJsonObject meta;
    meta["title"] = qTitle;
    meta["created_at"] = now;
    meta["updated_at"] = now;
    meta["version"] = 1;

    const QString metaPath = bundle.filePath(QStringLiteral("meta.json"));
    if (!WriteNewFile(metaPath, QJsonDocument(meta).toJson(QJsonDocument::Indented), &error))
    {
        QFile::remove(contentPath);
        bundle.rmdir(QStringLiteral("assets"));
        parent.rmdir(bundleName);
        throw MakeError(QString::fromUtf8("无法写入 %1：%2").arg(QDir::toNativeSeparators(metaPath), error));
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
