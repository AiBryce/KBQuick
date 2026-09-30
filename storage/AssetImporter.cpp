#include "AssetImporter.h"
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>
#include <QUrl>

namespace
{
// 图片扩展名集合（小写）。注意 .gif 属于图片，不是视频。
const QStringList kImageExtensions = {
    QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"),
    QStringLiteral("gif"), QStringLiteral("webp"), QStringLiteral("bmp"),
    QStringLiteral("svg")};

// 视频扩展名集合（小写）——全项目唯一来源，渲染层复用同一份判定集合。
const QStringList kVideoExtensions = {
    QStringLiteral("mp4"), QStringLiteral("webm"), QStringLiteral("mov"),
    QStringLiteral("m4v"), QStringLiteral("ogv"), QStringLiteral("ogg")};

// 把路径分隔符统一为正斜杠——写入 Markdown 的引用必须如此。
QString ToReferencePath(const QString &path)
{
    return QDir::fromNativeSeparators(path);
}

// 规范化路径：转成绝对路径 + cleanPath（消除 "."、".."、重复分隔符），
// 并统一为正斜杠，供目录前缀比较使用。
QString NormalizePath(const QString &path)
{
    if (path.isEmpty())
        return QString();
    return QDir::fromNativeSeparators(
        QDir::cleanPath(QFileInfo(path).absoluteFilePath()));
}

// 目标目录中已存在同名文件时，在扩展名之前追加 _1、_2…，直到不冲突。
// 例如 logo.png 已存在则返回 logo_1.png，绝不覆盖已有文件。
QString MakeUniqueTarget(const QString &dirPath, const QString &fileName)
{
    const QDir dir(dirPath);
    if (!dir.exists(fileName))
        return fileName;

    const QFileInfo info(fileName);
    const QString base = info.completeBaseName();
    const QString ext = info.suffix();

    for (int i = 1;; ++i)
    {
        QString candidate = base + "_" + QString::number(i);
        if (!ext.isEmpty())
            candidate += "." + ext;
        if (!dir.exists(candidate))
            return candidate;
    }
}

// QFile::copy 的回退实现：分块读取源文件写入目标文件，可跨盘符 / 跨卷。
// 中途失败时删除写到一半的目标文件，避免留下残缺副本。
bool CopyFileByStream(const QString &srcPath, const QString &dstPath)
{
    QFile src(srcPath);
    if (!src.open(QIODevice::ReadOnly))
        return false;

    QFile dst(dstPath);
    if (!dst.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;

    constexpr qint64 kChunkSize = 1024 * 1024; // 1MB
    while (!src.atEnd())
    {
        const QByteArray chunk = src.read(kChunkSize);
        if (chunk.isEmpty())
        {
            if (src.error() != QFile::NoError)
            {
                dst.close();
                dst.remove();
                return false;
            }
            break;
        }
        if (dst.write(chunk) != chunk.size())
        {
            dst.close();
            dst.remove();
            return false;
        }
    }

    dst.close();
    return true;
}
} // namespace

AssetImporter::Kind AssetImporter::classify(const QString &filePath)
{
    const QString suffix = QFileInfo(filePath).suffix().toLower();
    if (kImageExtensions.contains(suffix))
        return Kind::Image;
    if (IsVideoExtension(suffix))
        return Kind::Video;
    return Kind::None;
}

bool AssetImporter::IsVideoExtension(const QString &suffix)
{
    return kVideoExtensions.contains(suffix.toLower());
}

QString AssetImporter::importToBundle(const QString &srcFilePath,
                                      const QString &bundleDir)
{
    if (srcFilePath.isEmpty() || bundleDir.isEmpty())
        return QString();

    const Kind kind = classify(srcFilePath);
    if (kind == Kind::None)
        return QString();

    const QFileInfo srcInfo(srcFilePath);
    if (!srcInfo.exists() || !srcInfo.isFile())
        return QString();

    const QDir bundle(QDir(bundleDir).absolutePath());
    const QString srcAbs = srcInfo.absoluteFilePath();

    // 源文件已在 bundle 内：不复制，直接返回相对 bundle 的引用路径
    if (isInsideBundle(srcAbs, bundleDir))
        return ToReferencePath(bundle.relativeFilePath(srcAbs));

    const QString subDir = (kind == Kind::Image) ? "images" : "videos";
    const QString targetDir = bundle.absoluteFilePath("assets/" + subDir);
    if (!QDir().mkpath(targetDir))
        return QString();

    const QString targetName = MakeUniqueTarget(targetDir, srcInfo.fileName());
    const QString targetAbs = QDir(targetDir).absoluteFilePath(targetName);

    // 优先直接复制；失败（跨盘符、权限等）时退回字节流分块拷贝
    if (!QFile::copy(srcAbs, targetAbs))
    {
        if (!CopyFileByStream(srcAbs, targetAbs))
            return QString();
    }

    return ToReferencePath(bundle.relativeFilePath(targetAbs));
}

QString AssetImporter::buildAbsoluteReference(const QString &filePath)
{
    if (filePath.isEmpty())
        return QString();

    const QString abs = QFileInfo(filePath).absoluteFilePath();
    // Windows 下形如 "file:///C:/Users/me/my%20v.mp4"（空格转义为 %20）
    return QUrl::fromLocalFile(abs).toString();
}

bool AssetImporter::isInsideBundle(const QString &filePath, const QString &bundleDir)
{
    if (filePath.isEmpty() || bundleDir.isEmpty())
        return false;

    const QString fileNorm = NormalizePath(filePath);
    const QString dirNorm = NormalizePath(bundleDir);
    if (fileNorm.isEmpty() || dirNorm.isEmpty())
        return false;

    // 补上目录分隔符后再比较前缀，避免 "/a/b" 误判 "/a/bc" 这类同前缀目录
    QString dirPrefix = dirNorm;
    if (!dirPrefix.endsWith(QLatin1Char('/')))
        dirPrefix += QLatin1Char('/');

#ifdef Q_OS_WIN
    const Qt::CaseSensitivity cs = Qt::CaseInsensitive; // Windows 路径大小写不敏感
#else
    const Qt::CaseSensitivity cs = Qt::CaseSensitive;
#endif

    return fileNorm.startsWith(dirPrefix, cs);
}