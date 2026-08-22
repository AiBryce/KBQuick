#pragma once
#include <QWidget>
#include <QString>
#include <QFont>
#include <QProxyStyle>
#include <QTimer>

class QsciScintilla;
class QsciLexer;
class LineNumberOverlay;

class ThinScrollbarStyle : public QProxyStyle
{
public:
    int pixelMetric(PixelMetric metric, const QStyleOption *opt,
                    const QWidget *widget) const override
    {
        if (metric == PM_ScrollBarExtent)
            return 6;
        return QProxyStyle::pixelMetric(metric, opt, widget);
    }
};

class SourceEditor : public QWidget
{
    Q_OBJECT
public:
    explicit SourceEditor(QWidget *parent = nullptr);
    ~SourceEditor() override;

    void setText(const QString &text);
    QString text() const;
    void setReadOnly(bool ro);
    bool isReadOnly() const;
    void undo();
    void redo();
    bool canUndo() const;
    bool canRedo() const;
    void setLexer(QsciLexer *lexer);
    bool isModified() const;
    void setModified(bool modified);
    void applyTheme();
    QsciScintilla *scintilla() const;

    void toggleLineNumbers();

    bool isLineNumbersVisible() const;

    void zoomIn();
    void zoomOut();
    void zoomReset();

signals:
    void contentChanged();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    void initScrollbarStyle();
    void showScrollbar();
    void hideScrollbar();

    QsciScintilla *sci_;
    LineNumberOverlay *overlay_;
    ThinScrollbarStyle *thin_style_ = nullptr;
    QTimer *scrollbar_hide_timer_ = nullptr;
    QTimer *undo_break_timer_ = nullptr;
    bool scrollbar_visible_ = false;
    bool line_numbers_visible_ = false;
};
