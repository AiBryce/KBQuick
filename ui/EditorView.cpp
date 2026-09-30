#include "EditorView.h"
#include "core/Document.h"
#include "editor/SourceEditor.h"
#include "app/Logger.h"
#include "Qsci/qsciscintilla.h"
#include "Qsci/qsciscintillabase.h"
#include <QVBoxLayout>
#include <QShortcut>
#include <QKeySequence>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QLabel>
#include <QScrollArea>
#include <QRegularExpression>
#include <QMenu>

EditorView::EditorView(QWidget *parent)
    : QWidget(parent), doc_(nullptr), owned_doc_(std::make_unique<Document>()), source_editor_(new SourceEditor(this)), home_widget_(nullptr), home_title_(nullptr), home_shortcuts_(nullptr)
{

    doc_ = owned_doc_.get();

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(source_editor_);

    InitHomeWidget();
    layout->addWidget(home_widget_);
    home_widget_->hide();

    connect(source_editor_, &SourceEditor::contentChanged,
            this, [this]()
            {
                if (setting_document_) return;
                if (doc_) {
                    doc_->MarkDirty();
                }
                emit ContentChanged(); });

    // 信号到信号：仅转发媒体文件拖拽/粘贴事件，决策与文件 IO 交由上层处理
    connect(source_editor_, &SourceEditor::mediaFilesDropped,
            this, &EditorView::mediaFilesDropped);

    connect(source_editor_->scintilla(), &QsciScintilla::cursorPositionChanged,
            this, &EditorView::CursorMoved);

    auto *saveShortcut = new QShortcut(QKeySequence("Ctrl+S"), this);
    connect(saveShortcut, &QShortcut::activated, this, &EditorView::SaveRequested);

    auto *openShortcut = new QShortcut(QKeySequence("Ctrl+O"), this);
    connect(openShortcut, &QShortcut::activated, this, &EditorView::OpenRequested);

    auto *newShortcut = new QShortcut(QKeySequence("Ctrl+N"), this);
    connect(newShortcut, &QShortcut::activated, this, &EditorView::NewFileRequested);

    auto *dirShortcut = new QShortcut(QKeySequence("Ctrl+Shift+S"), this);
    connect(dirShortcut, &QShortcut::activated, this, &EditorView::SetDefaultDirRequested);

    auto *previewShortcut = new QShortcut(QKeySequence("Ctrl+B"), this);
    connect(previewShortcut, &QShortcut::activated, this, [this]()
            {
        KB_LOG_INFO("EditorView: Ctrl+B shortcut activated, emitting PreviewToggleRequested");
        emit PreviewToggleRequested(); });
    KB_LOG_INFO("EditorView: Ctrl+B shortcut registered, shortcutId={}", (void *)previewShortcut);

    auto *zoomInShortcut = new QShortcut(QKeySequence("Ctrl+="), this);
    connect(zoomInShortcut, &QShortcut::activated, this, [this]()
            { source_editor_->zoomIn(); });

    auto *zoomOutShortcut = new QShortcut(QKeySequence("Ctrl+-"), this);
    connect(zoomOutShortcut, &QShortcut::activated, this, [this]()
            { source_editor_->zoomOut(); });

    auto *zoomResetShortcut = new QShortcut(QKeySequence("Ctrl+0"), this);
    connect(zoomResetShortcut, &QShortcut::activated, this, [this]()
            { source_editor_->zoomReset(); });

    source_editor_->scintilla()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(source_editor_->scintilla(), &QsciScintilla::customContextMenuRequested,
            this, [this](const QPoint &pos)
            {
        QMenu menu;
        QAction* renameAction = menu.addAction(QString::fromUtf8("重命名当前文件"));
        QAction* chosen = menu.exec(
            source_editor_->scintilla()->viewport()->mapToGlobal(pos));
        if (chosen == renameAction) {
            emit RenameCurrentFileRequested();
        } });

    source_editor_->setFocus();
    setFocusProxy(source_editor_);

    InitSearchIndicators();
}

EditorView::~EditorView() = default;

void EditorView::InitHomeWidget()
{
    home_widget_ = new QWidget(this);
    home_widget_->setStyleSheet("background: white;");

    auto *outerLayout = new QVBoxLayout(home_widget_);
    outerLayout->setContentsMargins(0, 0, 0, 0);

    auto *scrollArea = new QScrollArea(home_widget_);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setStyleSheet("background: white; border: none;");

    auto *contentWidget = new QWidget(scrollArea);
    contentWidget->setStyleSheet("background: white;");

    auto *contentLayout = new QVBoxLayout(contentWidget);
    contentLayout->setContentsMargins(60, 40, 60, 40);
    contentLayout->setSpacing(12);

    home_title_ = new QLabel(contentWidget);
    home_title_->setText("KBQuick Demo V0.15.0 from Bryce Ai");
    home_title_->setStyleSheet("font-size: 20px; font-weight: bold; color: #333;");
    home_title_->setAlignment(Qt::AlignCenter);

    auto *subtitle = new QLabel(contentWidget);
    subtitle->setText("高性能本地Markdown笔记编辑器(测试版，不保证数据安全，请勿编辑重要文档)");
    subtitle->setStyleSheet("font-size: 14px; color: #888;");
    subtitle->setAlignment(Qt::AlignCenter);

    contentLayout->addWidget(home_title_);
    contentLayout->addWidget(subtitle);
    contentLayout->addSpacing(20);

    home_shortcuts_ = new QLabel(contentWidget);

    QString shortcuts =
        "编辑快捷键\n\n"
        "  Ctrl+S           保存文档\n"
        "  Ctrl+N           在工作目录新建文档\n"
        "  Ctrl+O           打开文档并设为工作目录\n"
        "  Ctrl+Shift+S     设置新的工作目录\n"
        "  Ctrl+B           浏览器预览\n"
        "  Ctrl+Alt+/       搜索\n"
        "  Ctrl+=           放大\n"
        "  Ctrl+-           缩小\n"
        "  Ctrl+0           重置缩放\n\n"
        "搜索\n\n"
        "  F3 / Shift+F3    下一个/上一个匹配\n"
        "  Esc              关闭搜索\n\n"
        "文件管理\n\n"
        "  双击底栏文件名   进入文件管理\n"
        "  双击文件列表项   打开文件\n\n"
        "github: https://github.com/AiBryce/KBQuick";

    home_shortcuts_->setText(shortcuts);
    home_shortcuts_->setStyleSheet(
        "font-size: 13px; color: #555; font-family: Consolas, monospace; line-height: 1.7;");
    home_shortcuts_->setAlignment(Qt::AlignLeft);
    home_shortcuts_->setWordWrap(false);

    contentLayout->addWidget(home_shortcuts_);
    contentLayout->addSpacing(20);

    auto *hint = new QLabel(contentWidget);
    hint->setText("点击任意位置 或 按 Esc 进入编辑器");
    hint->setStyleSheet("font-size: 12px; color: #aaa;");
    hint->setAlignment(Qt::AlignCenter);

    contentLayout->addWidget(hint);
    contentLayout->addStretch();

    scrollArea->setWidget(contentWidget);
    outerLayout->addWidget(scrollArea);
}

void EditorView::ShowHome()
{
    home_visible_ = true;
    source_editor_->hide();
    home_widget_->show();
    setFocus();
}

void EditorView::ShowEditor()
{
    home_visible_ = false;
    home_widget_->hide();
    source_editor_->show();
    source_editor_->setFocus();
}

void EditorView::ToggleLineNumbers()
{
    source_editor_->toggleLineNumbers();
}

bool EditorView::IsHomeVisible() const
{
    return home_visible_;
}

void EditorView::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape)
    {
        if (home_visible_)
        {
            emit EnterEditorRequested();
        }
        else
        {
            ShowHome();
        }
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void EditorView::mousePressEvent(QMouseEvent *event)
{
    if (home_visible_)
    {
        emit EnterEditorRequested();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void EditorView::SetDocument(Document *doc)
{

    setting_document_ = true;

    if (doc)
    {
        owned_doc_.reset();
        doc_ = doc;
    }
    else
    {
        owned_doc_ = std::make_unique<Document>();
        doc_ = owned_doc_.get();
    }

    auto *sci = source_editor_->scintilla();

    sci->SendScintilla(QsciScintillaBase::SCI_SETUNDOCOLLECTION, 0);
    source_editor_->setText(QString::fromStdString(doc_->Text()));

    sci->SendScintilla(QsciScintillaBase::SCI_SETUNDOCOLLECTION, 1);

    sci->SendScintilla(QsciScintillaBase::SCI_EMPTYUNDOBUFFER);

    sci->SendScintilla(QsciScintillaBase::SCI_SETSAVEPOINT);

    doc->SetTextProvider([this]() -> std::string
                         { return source_editor_->text().toStdString(); });

    doc->ReleaseInitialContent();

    setting_document_ = false;
}

Document *EditorView::GetDocument() const
{
    return doc_;
}

SourceEditor *EditorView::GetSourceEditor() const
{
    return source_editor_;
}

void EditorView::setText(const QString &text)
{
    source_editor_->setText(text);
}

QString EditorView::text() const
{
    return source_editor_->text();
}

void EditorView::InitSearchIndicators()
{
    auto *sci = source_editor_->scintilla();

    sci->SendScintilla(QsciScintillaBase::SCI_INDICSETSTYLE,
                       kSearchIndicator, QsciScintillaBase::INDIC_ROUNDBOX);
    sci->SendScintilla(QsciScintillaBase::SCI_INDICSETFORE,
                       kSearchIndicator, 0x00FFFF);
    sci->SendScintilla(QsciScintillaBase::SCI_INDICSETALPHA,
                       kSearchIndicator, 80);

    sci->SendScintilla(QsciScintillaBase::SCI_INDICSETUNDER,
                       kSearchIndicator, 1);

    sci->SendScintilla(QsciScintillaBase::SCI_INDICSETSTYLE,
                       kCurrentMatchIndicator, QsciScintillaBase::INDIC_ROUNDBOX);
    sci->SendScintilla(QsciScintillaBase::SCI_INDICSETFORE,
                       kCurrentMatchIndicator, 0x0080FF);
    sci->SendScintilla(QsciScintillaBase::SCI_INDICSETALPHA,
                       kCurrentMatchIndicator, 120);
    sci->SendScintilla(QsciScintillaBase::SCI_INDICSETOUTLINEALPHA,
                       kCurrentMatchIndicator, 200);
    sci->SendScintilla(QsciScintillaBase::SCI_INDICSETUNDER,
                       kCurrentMatchIndicator, 1);
}

int EditorView::FindAllMatches(const QString &pattern, bool caseSensitive,
                               bool wholeWord, bool regex)
{
    search_matches_.clear();
    if (pattern.isEmpty())
        return 0;

    search_matches_.reserve(256);

    auto *sci = source_editor_->scintilla();

    if (!regex)
    {

        int searchFlags = 0;
        if (caseSensitive)
            searchFlags |= QsciScintillaBase::SCFIND_MATCHCASE;
        if (wholeWord)
            searchFlags |= QsciScintillaBase::SCFIND_WHOLEWORD;

        sci->SendScintilla(QsciScintillaBase::SCI_SETSEARCHFLAGS, searchFlags);

        QByteArray patternUtf8 = pattern.toUtf8();
        int docLen = sci->SendScintilla(QsciScintillaBase::SCI_GETLENGTH);
        int pos = 0;

        while (pos < docLen)
        {
            sci->SendScintilla(QsciScintillaBase::SCI_SETTARGETSTART, pos);
            sci->SendScintilla(QsciScintillaBase::SCI_SETTARGETEND, docLen);
            int found = sci->SendScintilla(QsciScintillaBase::SCI_SEARCHINTARGET,
                                           patternUtf8.size(), patternUtf8.constData());
            if (found == -1)
                break;

            int start = sci->SendScintilla(QsciScintillaBase::SCI_GETTARGETSTART);
            int end = sci->SendScintilla(QsciScintillaBase::SCI_GETTARGETEND);
            search_matches_.append({start, end - start});

            pos = end > start ? end : start + 1;
        }
    }
    else
    {

        int docLen = sci->SendScintilla(QsciScintillaBase::SCI_GETLENGTH);
        QByteArray rawBytes(docLen + 1, Qt::Uninitialized);
        sci->SendScintilla(QsciScintillaBase::SCI_GETTEXT, docLen + 1, rawBytes.data());
        rawBytes.resize(docLen);

        QString text = QString::fromUtf8(rawBytes);

        text.remove('\r');

        QRegularExpression::PatternOptions opts = QRegularExpression::UseUnicodePropertiesOption;
        if (!caseSensitive)
            opts |= QRegularExpression::CaseInsensitiveOption;
        QRegularExpression re(pattern, opts);
        if (!re.isValid())
            return 0;
        QRegularExpressionMatchIterator it = re.globalMatch(text);
        while (it.hasNext())
        {
            QRegularExpressionMatch match = it.next();

            if (wholeWord)
            {
                int start = match.capturedStart();
                int end = match.capturedEnd();
                if (start > 0 && text[start - 1].isLetterOrNumber())
                    continue;
                if (end < text.size() && text[end].isLetterOrNumber())
                    continue;
            }

            int byteStart = sci->SendScintilla(QsciScintillaBase::SCI_POSITIONRELATIVE,
                                               0, match.capturedStart());
            int byteEnd = sci->SendScintilla(QsciScintillaBase::SCI_POSITIONRELATIVE,
                                             0, match.capturedEnd());
            search_matches_.append({byteStart, byteEnd - byteStart});
        }
    }
    return search_matches_.size();
}

void EditorView::Search(const QString &pattern, bool caseSensitive,
                        bool wholeWord, bool regex)
{

    last_search_pattern_ = pattern;
    last_search_case_ = caseSensitive;
    last_search_word_ = wholeWord;
    last_search_regex_ = regex;

    ClearSearchHighlights();

    int count = FindAllMatches(pattern, caseSensitive, wholeWord, regex);
    emit SearchMatchCountChanged(count);

    if (count == 0)
    {
        current_match_index_ = -1;
        return;
    }

    auto *sci = source_editor_->scintilla();
    int totalLen = sci->length();

    sci->SendScintilla(QsciScintillaBase::SCI_SETINDICATORCURRENT, kSearchIndicator);
    for (const auto &match : search_matches_)
    {
        if (match.first <= totalLen)
            sci->SendScintilla(QsciScintillaBase::SCI_INDICATORFILLRANGE,
                               match.first, qMin(match.second, totalLen - match.first));
    }

    int cursorPos = sci->SendScintilla(QsciScintillaBase::SCI_GETCURRENTPOS);
    current_match_index_ = 0;
    for (int i = 0; i < search_matches_.size(); ++i)
    {
        if (search_matches_[i].first >= cursorPos)
        {
            current_match_index_ = i;
            break;
        }
    }

    DoSearch(true);
}

void EditorView::SearchNext()
{
    if (search_matches_.isEmpty())
        return;
    DoSearch(true);
}

void EditorView::SearchPrev()
{
    if (search_matches_.isEmpty())
        return;
    DoSearch(false);
}

void EditorView::DoSearch(bool forward)
{
    if (search_matches_.isEmpty())
        return;

    auto *sci = source_editor_->scintilla();

    sci->SendScintilla(QsciScintillaBase::SCI_SETINDICATORCURRENT, kCurrentMatchIndicator);
    if (current_match_index_ >= 0 && current_match_index_ < search_matches_.size())
    {
        const auto &prev = search_matches_[current_match_index_];
        sci->SendScintilla(QsciScintillaBase::SCI_INDICATORCLEARRANGE,
                           prev.first, prev.second);
    }

    if (forward)
    {
        current_match_index_++;
        if (current_match_index_ >= search_matches_.size())
            current_match_index_ = 0;
    }
    else
    {
        current_match_index_--;
        if (current_match_index_ < 0)
            current_match_index_ = search_matches_.size() - 1;
    }

    const auto &match = search_matches_[current_match_index_];
    sci->SendScintilla(QsciScintillaBase::SCI_SETINDICATORCURRENT, kCurrentMatchIndicator);
    sci->SendScintilla(QsciScintillaBase::SCI_INDICATORFILLRANGE,
                       match.first, match.second);

    sci->SendScintilla(QsciScintillaBase::SCI_SETSEL, match.first, match.first + match.second);
    sci->SendScintilla(QsciScintillaBase::SCI_SCROLLCARET);
}

void EditorView::ClearSearchHighlights()
{
    auto *sci = source_editor_->scintilla();
    int totalLen = sci->length();

    sci->SendScintilla(QsciScintillaBase::SCI_SETINDICATORCURRENT, kSearchIndicator);
    sci->SendScintilla(QsciScintillaBase::SCI_INDICATORCLEARRANGE, 0, totalLen);

    sci->SendScintilla(QsciScintillaBase::SCI_SETINDICATORCURRENT, kCurrentMatchIndicator);
    sci->SendScintilla(QsciScintillaBase::SCI_INDICATORCLEARRANGE, 0, totalLen);

    search_matches_.clear();
    current_match_index_ = -1;
}

int EditorView::SearchMatchCount() const
{
    return search_matches_.size();
}
