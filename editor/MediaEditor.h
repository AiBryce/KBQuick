#pragma once
#include "Qsci/qsciscintilla.h"
#include <QByteArray>
#include <QImage>
#include <QString>
#include <QStringList>

class QMimeData;
class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
class QKeyEvent;

// QsciScintilla 子类：拦截「拖拽 / 粘贴本地媒体文件」和「粘贴剪贴板里的图片数据」，
// 仅识别并发信号，不做落盘、不生成 Markdown、不感知 bundle 目录。
class MediaEditor : public QsciScintilla
{
    Q_OBJECT
public:
    explicit MediaEditor(QWidget *parent = nullptr);

signals:
    // 本地媒体文件的绝对路径列表
    void mediaFilesDropped(const QStringList &localFiles);

    // 粘贴剪贴板里的图片数据（不是文件，如截图、网页"复制图片"）。
    // encoded 非空时是剪贴板里已编码的图片，suffix 为按文件头识别出的扩展名，应原样保存；
    // 否则 encoded 为空，image 是位图，保存时编码为 PNG
    void imagePasted(const QByteArray &encoded, const QString &suffix, const QImage &image);

protected:
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

private:
    // 从 mimeData 中提取「本地 + 图片/视频」的文件路径
    static QStringList mediaFilesFromMime(const QMimeData *mime);

    // 从 mimeData 中取出要保存的图片：优先取已编码的数据（保留原格式），没有时取位图。
    // 两者都取不到时返回 false
    static bool pastedImageFromMime(const QMimeData *mime, QByteArray *encoded,
                                    QString *suffix, QImage *image);
};