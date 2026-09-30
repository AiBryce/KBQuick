#pragma once
#include <QString>

// 媒体资源导入器：负责媒体文件的类型判定、复制落盘、
// 引用路径生成（相对 / 绝对），以及判断文件是否已在文档 bundle 内。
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
    // 返回相对 bundleDir 的引用路径（如 "assets/images/pic.png"）；
    // 失败返回空串；源文件已在 bundle 内则不复制、直接返回相对路径
    static QString importToBundle(const QString &srcFilePath,
                                  const QString &bundleDir);

    // 生成绝对地址引用（file:/// URL），例如 "file:///C:/Users/me/my%20v.mp4"
    static QString buildAbsoluteReference(const QString &filePath);

    // 判断 filePath 是否已位于 bundleDir 之内（用于跳过复制与跳过大小检查）
    static bool isInsideBundle(const QString &filePath, const QString &bundleDir);
};