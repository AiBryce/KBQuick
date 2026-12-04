#pragma once

#include <QWidget>
#include <QLabel>

class QKeyEvent;

class StatusIndicatorView : public QWidget
{
    Q_OBJECT
public:
    explicit StatusIndicatorView(QWidget *parent = nullptr);

    // pendingImages：正在后台保存的粘贴图片数量，大于 0 时额外显示一行橙色提示
    void UpdateStatus(bool saved, const QString &saveTime, const QString &docPath,
                      int pendingImages = 0);

signals:

    void EscPressed();

protected:
    void keyPressEvent(QKeyEvent *event) override;

private:
    QLabel *status_icon_;
    QLabel *status_text_;
    QLabel *save_time_label_;
    QLabel *doc_path_label_;
    QLabel *pending_images_label_;
};
