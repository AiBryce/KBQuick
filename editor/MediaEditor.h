#pragma once
#include "Qsci/qsciscintilla.h"
#include <QStringList>

class QMimeData;
class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
class QKeyEvent;

// QsciScintilla 子类：拦截「拖拽 / 粘贴本地媒体文件」，
// 仅识别并发信号，不做落盘、不生成 Markdown、不感知 bundle 目录。
class MediaEditor : public QsciScintilla
{
    Q_OBJECT
public:
    explicit MediaEditor(QWidget *parent = nullptr);

signals:
    // 本地媒体文件的绝对路径列表
    void mediaFilesDropped(const QStringList &localFiles);

protected:
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

private:
    // 从 mimeData 中提取「本地 + 图片/视频」的文件路径
    static QStringList mediaFilesFromMime(const QMimeData *mime);
};