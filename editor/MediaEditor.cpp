#include "editor/MediaEditor.h"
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

MediaEditor::MediaEditor(QWidget *parent)
    : QsciScintilla(parent)
{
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

// Ctrl+V 且剪贴板含本地媒体文件时接管粘贴；其余情况交回基类，保证普通文本粘贴不变。
void MediaEditor::keyPressEvent(QKeyEvent *e)
{
    if (e->matches(QKeySequence::Paste))
    {
        const QStringList files =
            mediaFilesFromMime(QApplication::clipboard()->mimeData());
        if (!files.isEmpty())
        {
            emit mediaFilesDropped(files);
            e->accept();
            return;
        }
    }
    QsciScintilla::keyPressEvent(e);
}