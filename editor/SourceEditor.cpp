#include "editor/SourceEditor.h"
#include "editor/MediaEditor.h"
#include "editor/LineNumberOverlay.h"
#include "Qsci/qsciscintilla.h"
#include "Qsci/qsciscintillabase.h"
#include "Qsci/qscilexer.h"
#include <QVBoxLayout>
#include <QMouseEvent>
#include <QScrollBar>

static const int kScrollbarHoverZone = 20;
static const int kScrollbarHideDelay = 800;

SourceEditor::SourceEditor(QWidget *parent)
    : QWidget(parent), sci_(new MediaEditor(this))
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(sci_);

    sci_->setUtf8(true);
    sci_->setTabWidth(4);
    sci_->setAutoIndent(true);
    sci_->setIndentationGuides(true);
    sci_->setEolMode(QsciScintilla::EolWindows);
    sci_->setWrapMode(QsciScintilla::WrapCharacter);

    sci_->setBraceMatching(QsciScintilla::SloppyBraceMatch);

    sci_->SendScintilla(QsciScintillaBase::SCI_SETWRAPVISUALFLAGS,
                        QsciScintillaBase::SC_WRAPVISUALFLAG_END);

    sci_->setWhitespaceVisibility(QsciScintilla::WsVisibleAfterIndent);
    sci_->setWhitespaceSize(2);
    sci_->setWhitespaceForegroundColor(QColor(180, 180, 180));

    sci_->setCaretLineVisible(true);
    sci_->setCaretLineBackgroundColor(QColor(240, 240, 245));

    sci_->SendScintilla(QsciScintillaBase::SCI_SETMULTIPLESELECTION, 1);
    sci_->SendScintilla(QsciScintillaBase::SCI_SETADDITIONALSELECTIONTYPING, 1);
    sci_->SendScintilla(QsciScintillaBase::SCI_SETVIRTUALSPACEOPTIONS,
                        QsciScintillaBase::SCVS_RECTANGULARSELECTION);

    sci_->setSelectionBackgroundColor(QColor(100, 100, 100));

    QFont editorFont("Consolas", 12);
    sci_->setFont(editorFont);

    sci_->setMarginLineNumbers(0, false);
    sci_->setMarginWidth(0, 0);
    sci_->setMarginWidth(1, 0);
    sci_->setMarginWidth(2, 0);

    overlay_ = new LineNumberOverlay(sci_, this);

    connect(overlay_, &LineNumberOverlay::clicked,
            this, [this]()
            {
                overlay_->hide();
                line_numbers_visible_ = false; });

    sci_->setAttribute(Qt::WA_Hover, true);
    sci_->setMouseTracking(true);
    sci_->viewport()->installEventFilter(this);

    connect(sci_->verticalScrollBar(), &QScrollBar::valueChanged,
            this, [this]()
            {
                if (line_numbers_visible_) {
                    overlay_->hide();
                    line_numbers_visible_ = false;
                } });

    connect(sci_, &QsciScintilla::textChanged,
            this, [this]()
            {
                emit contentChanged();
                undo_break_timer_->start(500); });

    // 信号到信号：直接转发媒体文件拖拽/粘贴事件
    connect(sci_, &MediaEditor::mediaFilesDropped,
            this, &SourceEditor::mediaFilesDropped);
    connect(sci_, &MediaEditor::imagePasted,
            this, &SourceEditor::imagePasted);

    undo_break_timer_ = new QTimer(this);
    undo_break_timer_->setSingleShot(true);
    connect(undo_break_timer_, &QTimer::timeout, this, [this]()
            {
        sci_->SendScintilla(QsciScintillaBase::SCI_BEGINUNDOACTION);
        sci_->SendScintilla(QsciScintillaBase::SCI_ENDUNDOACTION); });

    initScrollbarStyle();
    setFocusProxy(sci_);
}

SourceEditor::~SourceEditor()
{
    if (thin_style_)
    {
        sci_->verticalScrollBar()->setStyle(nullptr);
        delete thin_style_;
    }
}

void SourceEditor::initScrollbarStyle()
{
    thin_style_ = new ThinScrollbarStyle;
    sci_->verticalScrollBar()->setStyle(thin_style_);

    sci_->verticalScrollBar()->setStyleSheet(
        "QScrollBar:vertical {"
        "  background: transparent;"
        "  width: 6px;"
        "  margin: 0;"
        "  border: none;"
        "}"
        "QScrollBar::handle:vertical {"
        "  background: rgba(140, 140, 150, 120);"
        "  min-height: 30px;"
        "  border-radius: 3px;"
        "}"
        "QScrollBar::handle:vertical:hover {"
        "  background: rgba(120, 120, 130, 180);"
        "}"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {"
        "  height: 0;"
        "}"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {"
        "  background: none;"
        "}"
        "QScrollBar::up-arrow:vertical, QScrollBar::down-arrow:vertical {"
        "  width: 0;"
        "  height: 0;"
        "}");

    sci_->verticalScrollBar()->installEventFilter(this);

    scrollbar_hide_timer_ = new QTimer(this);
    scrollbar_hide_timer_->setSingleShot(true);
    connect(scrollbar_hide_timer_, &QTimer::timeout, this, &SourceEditor::hideScrollbar);

    hideScrollbar();
}

void SourceEditor::showScrollbar()
{
    if (scrollbar_visible_)
        return;
    scrollbar_visible_ = true;
    sci_->verticalScrollBar()->show();
    scrollbar_hide_timer_->stop();
}

void SourceEditor::hideScrollbar()
{
    if (!scrollbar_visible_)
        return;
    scrollbar_visible_ = false;
    sci_->verticalScrollBar()->hide();
}

void SourceEditor::setText(const QString &text) { sci_->setText(text); }
QString SourceEditor::text() const { return sci_->text(); }
void SourceEditor::setReadOnly(bool ro) { sci_->setReadOnly(ro); }
bool SourceEditor::isReadOnly() const { return sci_->isReadOnly(); }
void SourceEditor::undo() { sci_->undo(); }
void SourceEditor::redo() { sci_->redo(); }
bool SourceEditor::canUndo() const { return sci_->isUndoAvailable(); }
bool SourceEditor::canRedo() const { return sci_->isRedoAvailable(); }
void SourceEditor::setLexer(QsciLexer *lexer) { sci_->setLexer(lexer); }
bool SourceEditor::isModified() const { return sci_->isModified(); }
void SourceEditor::setModified(bool modified) { sci_->setModified(modified); }
void SourceEditor::applyTheme() {}
QsciScintilla *SourceEditor::scintilla() const { return sci_; }

void SourceEditor::insertMarkdown(const QString &mdText)
{
    if (mdText.isEmpty() || sci_->isReadOnly())
        return;

    // 多行引用用 "\n" 拼接；换成文档当前的换行符，避免在 CRLF 文档里混入单独的 LF
    QString text = mdText;
    switch (sci_->eolMode())
    {
    case QsciScintilla::EolWindows:
        text.replace(QLatin1Char('\n'), QLatin1String("\r\n"));
        break;
    case QsciScintilla::EolMac:
        text.replace(QLatin1Char('\n'), QLatin1Char('\r'));
        break;
    default:
        break;
    }

    // 与普通粘贴一致：替换选中内容（没有选区时在光标处插入），光标移到插入内容之后。
    // insert() 不移动光标，连续粘贴时后一个引用会出现在前一个之前。
    // SCI_REPLACESEL 本身是一个 undo 动作。
    sci_->replaceSelectedText(text);
}

void SourceEditor::toggleLineNumbers()
{
    if (line_numbers_visible_)
    {
        overlay_->hide();
        line_numbers_visible_ = false;
    }
    else
    {
        overlay_->syncWithEditor();
        overlay_->show();
        overlay_->raise();
        line_numbers_visible_ = true;
    }
}

bool SourceEditor::isLineNumbersVisible() const
{
    return line_numbers_visible_;
}

void SourceEditor::zoomIn()
{
    sci_->zoomIn();
}

void SourceEditor::zoomOut()
{
    sci_->zoomOut();
}

void SourceEditor::zoomReset()
{
    sci_->zoomTo(0);
}

bool SourceEditor::eventFilter(QObject *obj, QEvent *event)
{

    if (obj == sci_->verticalScrollBar())
    {
        if (event->type() == QEvent::Enter)
        {
            showScrollbar();
            scrollbar_hide_timer_->stop();
        }
        else if (event->type() == QEvent::Leave)
        {
            scrollbar_hide_timer_->start(kScrollbarHideDelay);
        }
        else if (event->type() == QEvent::MouseButtonPress)
        {
            showScrollbar();
            scrollbar_hide_timer_->stop();
        }
        else if (event->type() == QEvent::MouseButtonRelease)
        {
            scrollbar_hide_timer_->start(kScrollbarHideDelay);
        }
        return QWidget::eventFilter(obj, event);
    }

    if (event->type() == QEvent::MouseMove)
    {
        auto *me = static_cast<QMouseEvent *>(event);
        int x = static_cast<int>(me->position().x());
        int vw = sci_->viewport()->width();
        if (x >= vw - kScrollbarHoverZone)
        {
            showScrollbar();
            scrollbar_hide_timer_->start(kScrollbarHideDelay);
        }
    }
    else if (event->type() == QEvent::Resize)
    {

        if (line_numbers_visible_)
        {
            overlay_->syncWithEditor();
        }
    }

    return QWidget::eventFilter(obj, event);
}
