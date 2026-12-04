#pragma once
#include <QByteArray>
#include <QString>

class QImage;

// 媒体资源导入器：负责媒体文件的类型判定、复制落盘、
// 引用路径生成（相对 / 绝对），以及判断文件是否已在文档 bundle 内；
// 也负责把粘贴的图片数据（不是文件）写入 bundle。
// 本类只做纯逻辑与文件 IO，不涉及任何 UI、信号或 Markdown 生成。
class AssetImporter
{
public:
    enum class Kind
    {
        Image,
        Video,
        None
    };

    // 依据扩展名判定类型（大小写不敏感）
    static Kind classify(const QString &filePath);

    // 扩展名是否属于视频集合；classify() 内部也用它，
    // 并可供渲染层复用，避免两处维护同一份扩展名表
    static bool IsVideoExtension(const QString &suffix);

    // 把 srcFilePath 复制到 bundleDir/assets/{images|videos}/，
    // 返回相对 bundleDir 的引用路径（如 "assets/images/pic.png"），
    // 空格、括号、% # ? 已做百分号编码，可直接写进 Markdown 链接；
    // 失败返回空串；源文件已在 bundle 内则不复制、直接返回相对路径
    static QString importToBundle(const QString &srcFilePath,
                                  const QString &bundleDir);

    // 生成绝对地址引用（file:/// URL），例如 "file:///C:/Users/me/my%20v.mp4"（空格和括号已编码）
    static QString buildAbsoluteReference(const QString &filePath);

    // 判断 filePath 是否已位于 bundleDir 之内（用于跳过复制与跳过大小检查）
    static bool isInsideBundle(const QString &filePath, const QString &bundleDir);

    // ── 粘贴的图片数据 ──

    // 按文件头判断已编码图片的格式，返回扩展名 "png" / "jpg" / "gif" / "webp"；无法识别返回空串
    static QString detectImageSuffix(const QByteArray &data);

    // 在 bundleDir/assets/images/ 下为粘贴的图片预留一个文件：创建空文件占位，
    // 返回其绝对路径（文件名形如 pasted_20261104_153012.png，重名时追加 _1、_2…）。
    // 占位保证后台写完之前，再次粘贴或导入同名文件也不会重名。失败返回空串，error 写入原因
    static QString reservePastedImage(const QString &bundleDir, const QString &suffix,
                                      QString *error);

    // bundle 内某个文件的 Markdown 引用（相对 bundleDir，已做必要的百分号编码）
    static QString referenceInBundle(const QString &absolutePath, const QString &bundleDir);

    // 把粘贴的图片写入 path（reservePastedImage 预留的文件），可在后台线程调用：
    // encoded 非空时原样写入（保留剪贴板里的原格式），否则把 image 编码为 PNG。
    // 失败时删除该文件并返回 false，error 写入原因
    static bool writePastedImage(const QString &path, const QByteArray &encoded,
                                 const QImage &image, QString *error);
};