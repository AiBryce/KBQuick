#pragma once
#include <QWidget>

class QsciScintilla;

class LineNumberOverlay : public QWidget
{
    Q_OBJECT
public:
    explicit LineNumberOverlay(QsciScintilla *editor, QWidget *parent);

    void syncWithEditor();

signals:

    void clicked();

protected:
    void paintEvent(QPaintEvent *event) override;

    void mousePressEvent(QMouseEvent *event) override;

private:
    QsciScintilla *sci_;
    QFont cached_line_font_;
    bool font_initialized_ = false;
};
