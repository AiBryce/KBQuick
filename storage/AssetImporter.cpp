#include "AssetImporter.h"
#include <QByteArray>
#include <QByteArrayView>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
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

// 对会破坏 Markdown 链接地址或 URL 的字符做百分号编码：
// CommonMark 的链接地址不能含空格；括号不成对时会提前结束链接；
// % # ? 在 URL 里分别表示转义、片段和查询。中文等其他字符保持原样，便于阅读。
// 例如 "屏幕截图 2024-05-01.png" → "屏幕截图%202024-05-01.png"，"image (1).png" → "image%20%281%29.png"。
QString EncodeForMarkdownUrl(const QString &url)
{
    QString out;
    out.reserve(url.size());
    for (const QChar c : url)
    {
        switch (c.unicode())
        {
        case ' ':
            out += QLatin1String("%20");
            break;
        case '%':
            out += QLatin1String("%25");
            break;
        case '#':
            out += QLatin1String("%23");
            break;
        case '?':
            out += QLatin1String("%3F");
            break;
        case '(':
            out += QLatin1String("%28");
            break;
        case ')':
            out += QLatin1String("%29");
            break;
        default:
            out += c;
            break;
        }
    }
    return out;
}

// 把相对路径转成写入 Markdown 的引用：分隔符统一为正斜杠，并做必要的百分号编码。
QString ToReferencePath(const QString &path)
{
    return EncodeForMarkdownUrl(QDir::fromNativeSeparators(path));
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
    // Windows 下形如 "file:///C:/Users/me/my%20v.mp4"。
    // QUrl::toString() 默认会把空格显示为原样，需要 EncodeSpaces 才会写成 %20；
    // fromLocalFile 已把路径里的 % # ? 编码，括号仍需手动编码，避免不成对时截断链接。
    QString url = QUrl::fromLocalFile(abs).toString(QUrl::EncodeSpaces);
    url.replace(QLatin1Char('('), QLatin1String("%28"));
    url.replace(QLatin1Char(')'), QLatin1String("%29"));
    return url;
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

QString AssetImporter::detectImageSuffix(const QByteArray &data)
{
    // 只看文件头（魔数），不依赖剪贴板格式名；剪贴板格式名只用于挑候选
    static const char kPng[] = {char(0x89), 'P', 'N', 'G', '\r', '\n', char(0x1A), '\n'};
    static const char kJpeg[] = {char(0xFF), char(0xD8), char(0xFF)};

    if (data.startsWith(QByteArrayView(kPng, sizeof(kPng))))
        return QStringLiteral("png");
    if (data.startsWith(QByteArrayView(kJpeg, sizeof(kJpeg))))
        return QStringLiteral("jpg");
    if (data.startsWith("GIF87a") || data.startsWith("GIF89a"))
        return QStringLiteral("gif");
    if (data.size() >= 12 && data.startsWith("RIFF") && data.mid(8, 4) == "WEBP")
        return QStringLiteral("webp");
    return QString();
}

QString AssetImporter::reservePastedImage(const QString &bundleDir, const QString &suffix,
                                          QString *error)
{
    if (bundleDir.isEmpty() || suffix.isEmpty())
    {
        *error = QString::fromUtf8("没有可保存的位置");
        return QString();
    }

    const QDir bundle(QDir(bundleDir).absolutePath());
    const QString targetDir = bundle.absoluteFilePath(QStringLiteral("assets/images"));
    if (!QDir().mkpath(targetDir))
    {
        *error = QString::fromUtf8("无法创建目录：%1").arg(QDir::toNativeSeparators(targetDir));
        return QString();
    }

    const QString wanted = QStringLiteral("pasted_") +
                           QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")) +
                           QLatin1Char('.') + suffix;

    // MakeUniqueTarget 只检查文件是否存在；再用 NewOnly 创建占位文件，
    // 万一检查之后同名文件被抢先创建，NewOnly 会失败，换下一个名字重试，绝不覆盖已有文件
    for (int attempt = 0; attempt < 100; ++attempt)
    {
        const QString name = MakeUniqueTarget(targetDir, wanted);
        const QString path = QDir(targetDir).absoluteFilePath(name);
        QFile placeholder(path);
        if (placeholder.open(QIODevice::WriteOnly | QIODevice::NewOnly))
        {
            placeholder.close();
            return path;
        }
        if (!QFileInfo::exists(path))
        {
            *error = placeholder.errorString();
            return QString();
        }
    }
    *error = QString::fromUtf8("无法生成不重名的文件名");
    return QString();
}

QString AssetImporter::referenceInBundle(const QString &absolutePath, const QString &bundleDir)
{
    const QDir bundle(QDir(bundleDir).absolutePath());
    return ToReferencePath(bundle.relativeFilePath(absolutePath));
}

bool AssetImporter::writePastedImage(const QString &path, const QByteArray &encoded,
                                     const QImage &image, QString *error)
{
    // 直接写入预留的占位文件。写的过程中预览页即使读到不完整的图片，
    // 写完后也会再刷新一次预览；直接写入不会因为浏览器正打开着占位文件而失败
    QFile file(path);
    bool ok = file.open(QIODevice::WriteOnly | QIODevice::Truncate);
    if (ok)
    {
        if (!encoded.isEmpty())
            ok = file.write(encoded) == encoded.size();
        else
            ok = !image.isNull() && image.save(&file, "PNG");
        ok = ok && file.flush();
    }

    if (!ok)
    {
        if (file.error() != QFileDevice::NoError)
            *error = file.errorString();
        else
            *error = image.isNull() ? QString::fromUtf8("图片数据为空")
                                    : QString::fromUtf8("PNG 编码失败");
        file.close();
        // 不留下空的或写了一半的文件
        QFile::remove(path);
        return false;
    }

    file.close();
    return true;
}
