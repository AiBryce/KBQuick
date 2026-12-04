#include "editor/MediaEditor.h"
#include "clipboard/ClipboardContent.h"
#include "storage/AssetImporter.h"
#include <QApplication>
#include <QClipboard>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMimeData>
#include <QUrl>

namespace
{
    // 剪贴板格式是否可能是已编码的图片，返回选用顺序（越小越优先）；不是返回 -1。
    // Windows 上常见的注册格式名有 "PNG"、"JFIF"、"GIF"，有的程序直接用 MIME 写法；
    // Qt 把未知的注册格式暴露为 application/x-qt-windows-mime;value="格式名"。
    // 同时有多种时按 PNG、JPEG、WebP、GIF 的顺序选：Office 会把同一张图同时转成 PNG/JFIF/GIF
    // 放进剪贴板，其中 GIF 只有 256 色，PNG 无损。
    int EncodedImagePriority(const QString &mimeFormat)
    {
        static const QString kWinMimePrefix = QStringLiteral("application/x-qt-windows-mime;value=\"");
        QString name = mimeFormat;
        if (name.startsWith(kWinMimePrefix, Qt::CaseInsensitive) && name.endsWith(QLatin1Char('"')))
            name = name.mid(kWinMimePrefix.size(), name.size() - kWinMimePrefix.size() - 1);
        name = name.toLower();

        if (name == QLatin1String("png") || name == QLatin1String("image/png"))
            return 0;
        if (name == QLatin1String("jfif") || name == QLatin1String("jpeg") || name == QLatin1String("jpg") ||
            name == QLatin1String("image/jpeg") || name == QLatin1String("image/jpg") ||
            name == QLatin1String("image/pjpeg"))
            return 1;
        if (name == QLatin1String("webp") || name == QLatin1String("image/webp"))
            return 2;
        if (name == QLatin1String("gif") || name == QLatin1String("image/gif"))
            return 3;
        return -1;
    }

    constexpr int kEncodedImagePriorityCount = 4;
}

MediaEditor::MediaEditor(QWidget *parent)
    : QsciScintilla(parent)
{
}

bool MediaEditor::pastedImageFromMime(const QMimeData *mime, QByteArray *encoded,
                                      QString *suffix, QImage *image)
{
    if (!mime)
        return false;

    // 剪贴板里有已编码的图片时原样保存，保留原格式，也省去重新编码。
    // 格式名只用来挑候选，实际格式按文件头识别，名不副实的数据直接跳过
    const QStringList formats = mime->formats();
    for (int priority = 0; priority < kEncodedImagePriorityCount; ++priority)
    {
        for (const QString &format : formats)
        {
            if (EncodedImagePriority(format) != priority)
                continue;
            const QByteArray data = mime->data(format);
            const QString detected = AssetImporter::detectImageSuffix(data);
            if (!detected.isEmpty())
            {
                *encoded = data;
                *suffix = detected;
                return true;
            }
        }
    }

    // 只有位图（截图工具、微信/QQ 截图、KBQuick 剪贴板历史里复制的图片等）：交给上层编码为 PNG
    const QImage img = qvariant_cast<QImage>(mime->imageData());
    if (img.isNull())
        return false;
    *image = img;
    return true;
}

// 提取 mimeData 中的本地媒体文件路径：
// 过滤非本地 URL、空串、不存在的文件与目录，再按扩展名判定是否为媒体。
QStringList MediaEditor::mediaFilesFromMime(const QMimeData *mime)
{
    QStringList out;
    if (!mime || !mime->hasUrls())
        return out;

    for (const QUrl &url : mime->urls())
    {
        if (!url.isLocalFile())
            continue;

        const QString path = url.toLocalFile();
        if (path.isEmpty())
            continue;

        const QFileInfo info(path);
        if (!info.exists() || info.isDir())
            continue;

        if (AssetImporter::classify(path) != AssetImporter::Kind::None)
            out << path;
    }
    return out;
}

// 含媒体文件时接受拖入，否则交回基类保持原有文本拖放行为。
void MediaEditor::dragEnterEvent(QDragEnterEvent *e)
{
    if (!mediaFilesFromMime(e->mimeData()).isEmpty())
    {
        e->acceptProposedAction();
        return;
    }
    QsciScintilla::dragEnterEvent(e);
}

void MediaEditor::dragMoveEvent(QDragMoveEvent *e)
{
    if (!mediaFilesFromMime(e->mimeData()).isEmpty())
    {
        e->acceptProposedAction();
        return;
    }
    QsciScintilla::dragMoveEvent(e);
}

// 含媒体文件时仅发信号并消费事件，不调用基类，避免文件路径被当作文本插入。
void MediaEditor::dropEvent(QDropEvent *e)
{
    const QStringList files = mediaFilesFromMime(e->mimeData());
    if (!files.isEmpty())
    {
        e->acceptProposedAction();
        emit mediaFilesDropped(files);
        return;
    }
    QsciScintilla::dropEvent(e);
}

// Ctrl+V 且剪贴板含本地媒体文件或图片数据时接管粘贴；其余情况交回基类，保证普通文本粘贴不变。
void MediaEditor::keyPressEvent(QKeyEvent *e)
{
    // QScintilla 默认把 Esc 绑定为"取消"并吃掉按键，父控件收不到，编辑器里按 Esc 就无法
    // 回到欢迎页或退出搜索。只有一个选区时把 Esc 交给父控件（EditorView）；
    // 有多个光标/矩形选区时仍由 QScintilla 先取消多选，再按一次 Esc 才交给父控件。
    if (e->key() == Qt::Key_Escape && e->modifiers() == Qt::NoModifier &&
        SendScintilla(SCI_GETSELECTIONS) <= 1)
    {
        e->ignore();
        return;
    }

    if (e->matches(QKeySequence::Paste))
    {
        const QMimeData *mime = QApplication::clipboard()->mimeData();
        const QStringList files = mediaFilesFromMime(mime);
        if (!files.isEmpty())
        {
            emit mediaFilesDropped(files);
            e->accept();
            return;
        }

        // 剪贴板里是图片数据而不是文件。按图片还是按文本处理，与剪贴板历史用同一判断：
        // Excel/Word 等 Office 内容按文本交给基类粘贴，其余有图片的按图片处理
        if (!isReadOnly() && ClipboardContent::PrefersImage(mime))
        {
            QByteArray encoded;
            QString suffix;
            QImage image;
            if (pastedImageFromMime(mime, &encoded, &suffix, &image))
            {
                emit imagePasted(encoded, suffix, image);
                e->accept();
                return;
            }
        }
    }
    QsciScintilla::keyPressEvent(e);
}