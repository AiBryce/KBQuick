#include "editor/LineNumberOverlay.h"
#include "Qsci/qsciscintilla.h"
#include <QPainter>
#include <QFontMetrics>
#include <QMouseEvent>
#include <algorithm>

static const int kOverlayWidth = 52;

#ifndef SCI_DOCLINEFROMVISIBLE
#define SCI_DOCLINEFROMVISIBLE 2221
#endif

LineNumberOverlay::LineNumberOverlay(QsciScintilla *editor, QWidget *parent)
    : QWidget(parent), sci_(editor)
{
    setFixedWidth(kOverlayWidth);
    setAttribute(Qt::WA_TransparentForMouseEvents, false);
    setAttribute(Qt::WA_NoSystemBackground, false);
    hide();
}

void LineNumberOverlay::syncWithEditor()
{
    if (!sci_)
        return;
    setFixedHeight(sci_->viewport()->height());
    move(0, sci_->viewport()->pos().y());
    update();
}

void LineNumberOverlay::paintEvent(QPaintEvent *)
{
    if (!sci_)
        return;

    QPainter painter(this);

    painter.fillRect(rect(), QColor(245, 245, 248, 240));

    painter.setPen(QColor(200, 200, 210));
    painter.drawLine(rect().topRight(), rect().bottomRight());

    int firstVisLine = static_cast<int>(sci_->firstVisibleLine());
    int lineHeight = sci_->textHeight(0);

    if (lineHeight <= 0)
        return;

    int visibleLines = height() / lineHeight + 1;

    if (!font_initialized_)
    {
        cached_line_font_ = sci_->font();
        cached_line_font_.setPointSize(cached_line_font_.pointSize() - 1);
        font_initialized_ = true;
    }
    painter.setFont(cached_line_font_);
    painter.setPen(QColor(150, 155, 160));

    int lastDocLine = -1;

    for (int i = 0; i < visibleLines; ++i)
    {
        int visLine = firstVisLine + i;

        int docLine = static_cast<int>(sci_->SendScintilla(SCI_DOCLINEFROMVISIBLE, visLine));

        if (docLine < 0)
            break;

        QRect lineRect(0, i * lineHeight, width() - 4, lineHeight);

        if (docLine != lastDocLine)
        {

            char buf[16];
            int len = snprintf(buf, sizeof(buf), "%d", docLine + 1);
            painter.drawText(lineRect, Qt::AlignRight | Qt::AlignVCenter,
                             QString::fromLatin1(buf, len));
            lastDocLine = docLine;
        }
    }
}

void LineNumberOverlay::mousePressEvent(QMouseEvent *event)
{
    emit clicked();
    event->accept();
}
