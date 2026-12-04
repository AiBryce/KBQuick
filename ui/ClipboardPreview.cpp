#include "ui/ClipboardPreview.h"
#include <QGuiApplication>
#include <QScreen>
#include <QImage>
#include <QVBoxLayout>

ClipboardPreview::ClipboardPreview(QWidget *parent)
    : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::WindowDoesNotAcceptFocus)
{

    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_StyledBackground, true);
    setFocusPolicy(Qt::NoFocus);
    setObjectName("ClipboardPreview");
    setStyleSheet(
        "#ClipboardPreview { background: #ffffff; border: 2px solid #d0d0d0; }"
        "QScrollArea { background: #ffffff; border: none; }"
        "QScrollArea > QWidget > QWidget { background: #ffffff; }"
        "QLabel { background: transparent; color: #222222; font-size: 12px; }");

    scroll_area_ = new QScrollArea(this);
    scroll_area_->setWidgetResizable(false);
    scroll_area_->setFrameShape(QFrame::NoFrame);
    scroll_area_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_area_->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    content_widget_ = new QWidget;
    content_label_ = new QLabel(content_widget_);
    content_label_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    content_label_->setWordWrap(true);
    // 默认 Qt::AutoText 会把像 HTML 的文本当富文本渲染；剪贴板内容一律按原文显示
    content_label_->setTextFormat(Qt::PlainText);

    QVBoxLayout *lay = new QVBoxLayout(content_widget_);
    lay->setContentsMargins(8, 8, 8, 8);
    lay->addWidget(content_label_);
    scroll_area_->setWidget(content_widget_);

    setMinimumSize(0, 0);
    setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
}

void ClipboardPreview::ShowText(const QString &text, const QRect &panelGeo, const QRect &itemGeo)
{
    is_image_ = false;
    content_label_->setPixmap(QPixmap());
    content_label_->setWordWrap(true);

    // 超长文本的自动换行排版很慢，鼠标划过条目时界面会卡顿；预览只需要开头部分
    constexpr qsizetype kMaxPreviewChars = 5000;
    constexpr qsizetype kMaxPreviewLines = 200;
    QString shown = text;
    qsizetype cut = qMin(shown.size(), kMaxPreviewChars);
    qsizetype lineEnd = -1;
    for (qsizetype n = 0; n < kMaxPreviewLines; ++n)
    {
        lineEnd = shown.indexOf(QLatin1Char('\n'), lineEnd + 1);
        if (lineEnd < 0)
            break;
    }
    if (lineEnd >= 0)
        cut = qMin(cut, lineEnd);
    if (cut < shown.size())
    {
        shown.truncate(cut);
        shown += QString::fromUtf8("\n…（仅预览前一部分，共 %1 个字符）").arg(text.size());
    }

    content_label_->setText(shown.isEmpty() ? QString::fromUtf8("(空)") : shown);
    ApplyGeometry(panelGeo, itemGeo);
    show();
    raise();
}

void ClipboardPreview::ShowImage(const QImage &image, const QRect &panelGeo, const QRect &itemGeo)
{
    image_pixmap_ = QPixmap::fromImage(image);
    if (image_pixmap_.isNull())
    {

        is_image_ = false;
        content_label_->setWordWrap(true);
        content_label_->setText(QString::fromUtf8("[图片加载失败]"));
    }
    else
    {
        is_image_ = true;
        content_label_->setWordWrap(false);
        content_label_->clear();
        const QSize d = image_pixmap_.size().scaled(QSize(480, 480), Qt::KeepAspectRatio);
        content_label_->setPixmap(image_pixmap_.scaled(d, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    ApplyGeometry(panelGeo, itemGeo);
    show();
    raise();
}

void ClipboardPreview::HidePreview()
{
    hide();
}

void ClipboardPreview::ApplyGeometry(const QRect &panelGeo, const QRect &itemGeo)
{
    QScreen *screen = QGuiApplication::screenAt(panelGeo.center());
    if (!screen)
        screen = QGuiApplication::primaryScreen();
    const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);

    const int rightSpace = avail.right() - panelGeo.right();
    const int leftSpace = panelGeo.left() - avail.left();
    const bool onRight = rightSpace >= leftSpace;
    const int sideAvail = qMax(0, (onRight ? rightSpace : leftSpace) - 16);

    int pw = is_image_ ? content_label_->sizeHint().width() + 18 : 320;
    pw = qBound(170, pw, sideAvail);

    const int labelW = pw - 18;
    int labelH;
    if (is_image_)
    {
        QSize d = image_pixmap_.size().scaled(QSize(labelW, 440), Qt::KeepAspectRatio);
        content_label_->setFixedSize(d);
        content_label_->setPixmap(image_pixmap_.scaled(d, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        labelH = d.height();
    }
    else
    {

        labelH = qMax(1, content_label_->heightForWidth(labelW));
        content_label_->setFixedSize(labelW, labelH);
    }

    const int ph = qBound(90, labelH + 18, avail.height() - 32);
    content_widget_->setFixedSize(pw - 2, labelH + 18);

    int x = onRight ? panelGeo.right() + 1 : panelGeo.left() - pw - 1;
    if (onRight)
        x = qMin(x, avail.right() - pw + 1);
    else
        x = qMax(x, avail.left());
    const int y = qBound(avail.top(), itemGeo.center().y() - ph / 2, avail.bottom() - ph);

    setGeometry(x, y, pw, ph);

    scroll_area_->setGeometry(2, 2, pw - 4, ph - 4);
}
