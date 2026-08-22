#pragma once
#include <QWidget>
#include <QLabel>
#include <QScrollArea>
#include <QPixmap>

class QRect;
class QImage;

class ClipboardPreview : public QWidget
{
    Q_OBJECT
public:
    explicit ClipboardPreview(QWidget *parent = nullptr);

    void ShowText(const QString &text, const QRect &panelGeo, const QRect &itemGeo);

    void ShowImage(const QImage &image, const QRect &panelGeo, const QRect &itemGeo);

    void HidePreview();

private:
    void ApplyGeometry(const QRect &panelGeo, const QRect &itemGeo);

    QScrollArea *scroll_area_ = nullptr;
    QWidget *content_widget_ = nullptr;
    QLabel *content_label_ = nullptr;
    QPixmap image_pixmap_;
    bool is_image_ = false;
};
