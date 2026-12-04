#include "MainWindow.h"
#include "EditorView.h"
#include "FileManagementView.h"
#include "StatusIndicatorView.h"
#include "editor/SourceEditor.h"
#include "core/Document.h"
#include "app/Application.h"
#include "Qsci/qsciscintilla.h"
#include <QShowEvent>
#include <QHideEvent>
#include <QCloseEvent>
#include <QApplication>
#include <QScreen>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFont>
#include <QPalette>
#include <QFileInfo>

static const int kStatusBarHeight = 22;

static const int kEdgeMargin = 6;

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), editor_(nullptr), app_core_(nullptr), status_bar_(nullptr), status_stack_(nullptr), status_left_(nullptr), status_right_(nullptr), status_indicator_(nullptr), search_input_(nullptr), btn_search_prev_(nullptr), btn_search_next_(nullptr), btn_case_sensitive_(nullptr), btn_whole_word_(nullptr), btn_regex_(nullptr), btn_search_close_(nullptr), search_match_count_(nullptr), file_mgmt_name_label_(nullptr), file_mgmt_rename_edit_(nullptr), file_mgmt_close_btn_(nullptr), renaming_in_statusbar_(false), file_mgmt_view_(nullptr), status_view_(nullptr), is_dragging_(false), is_resizing_(false), resize_edge_(Qt::Edges()), shortcut_search_(nullptr), shortcut_search_next_(nullptr), shortcut_search_prev_(nullptr)
{
    setWindowTitle("KBQuick");

    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    setAutoFillBackground(true);
    {

        QPalette mpal = palette();
        mpal.setColor(QPalette::Window, QColor("#777777"));
        setPalette(mpal);
    }

    setMouseTracking(true);
    resize(800, 600);
    CenterOnScreen();

    editor_ = new EditorView(this);
    editor_->setStyleSheet("background: white;");

    InitStatusBar();

    QWidget *central = new QWidget(this);
    central->setStyleSheet("background: transparent;");
    QVBoxLayout *layout = new QVBoxLayout(central);
    layout->setContentsMargins(3, 3, 3, 3);
    layout->setSpacing(0);
    layout->addWidget(editor_, 1);
    layout->addWidget(status_bar_, 0);
    setCentralWidget(central);

    central->setMouseTracking(true);

    connect(editor_, &EditorView::CursorMoved, this, [this]()
            {
        auto* sci = editor_->GetSourceEditor()->scintilla();
        int line, col;
        sci->getCursorPosition(&line, &col);
        if (status_right_) {
            status_right_->setText(QString("行 %1, 列 %2")
                .arg(line + 1).arg(col));
        } });

    shortcut_search_ = new QShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Slash), this);
    connect(shortcut_search_, &QShortcut::activated, this, &MainWindow::EnterSearchMode);

    shortcut_search_next_ = new QShortcut(QKeySequence(Qt::Key_F3), this);
    connect(shortcut_search_next_, &QShortcut::activated, this, &MainWindow::SearchNextRequested);

    shortcut_search_prev_ = new QShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F3), this);
    connect(shortcut_search_prev_, &QShortcut::activated, this, &MainWindow::SearchPrevRequested);

    // Esc 不再用 ApplicationShortcut：快捷键先于 keyPressEvent 处理，会截走输入框、列表、
    // 欢迎页乃至剪贴板面板（另一个窗口）的 Esc。改为各控件自己处理 Esc，
    // 编辑区（欢迎页/编辑器）未处理的 Esc 由 EditorView 发出 EscapePressed，在这里按模式分派。
    connect(editor_, &EditorView::EscapePressed, this, &MainWindow::HandleEscape);

    UpdateStatusInfo("KBQuick", 0, 0);
}

MainWindow::~MainWindow()
{
}

void MainWindow::InitStatusBar()
{
    status_bar_ = new QWidget(this);
    status_bar_->setFixedHeight(kStatusBarHeight);
    status_bar_->setStyleSheet(
        "background-color:#f0f0f0; border-top:1px solid #d0d0d0;");
    status_bar_->setMouseTracking(true);

    QHBoxLayout *slayout = new QHBoxLayout(status_bar_);
    slayout->setContentsMargins(8, 0, 8, 0);
    slayout->setSpacing(0);

    status_stack_ = new QStackedWidget(status_bar_);
    slayout->addWidget(status_stack_);

    QWidget *normalPage = new QWidget(status_stack_);
    QHBoxLayout *normalLayout = new QHBoxLayout(normalPage);
    normalLayout->setContentsMargins(0, 0, 0, 0);
    normalLayout->setSpacing(0);

    status_indicator_ = new QLabel(normalPage);
    status_indicator_->setFixedWidth(kStatusBarHeight);
    status_indicator_->setStyleSheet("background:#4caf50;");
    status_indicator_->setMouseTracking(true);
    status_indicator_->installEventFilter(this);
    normalLayout->addWidget(status_indicator_);

    status_left_ = new QLabel("KBQuick", normalPage);
    status_left_->setStyleSheet("color:#888; font-size:11px;");
    status_left_->setMouseTracking(true);

    status_left_->installEventFilter(this);
    normalLayout->addWidget(status_left_, 1);

    status_right_ = new QLabel("行 1, 列 0", normalPage);
    status_right_->setStyleSheet("color:#888; font-size:11px;");
    status_right_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    status_right_->setMouseTracking(true);
    status_right_->installEventFilter(this);
    normalLayout->addWidget(status_right_);

    status_stack_->addWidget(normalPage);

    QWidget *searchPage = new QWidget(status_stack_);
    QHBoxLayout *searchLayout = new QHBoxLayout(searchPage);
    searchLayout->setContentsMargins(4, 1, 4, 1);
    searchLayout->setSpacing(4);

    search_input_ = new QLineEdit(searchPage);
    search_input_->setStyleSheet(
        "QLineEdit{background:#fff;border:1px solid #ccc;padding:1px 4px;"
        "font-size:11px;color:#444;border-radius:0;}"
        "QLineEdit:focus{border:1px solid #999;}");
    search_input_->setFixedHeight(18);
    search_input_->setPlaceholderText(QString::fromUtf8("搜索..."));
    searchLayout->addWidget(search_input_, 6);

    search_match_count_ = new QLabel(searchPage);
    search_match_count_->setStyleSheet("color:#888;font-size:11px;");
    search_match_count_->setFixedWidth(55);
    search_match_count_->setAlignment(Qt::AlignCenter);
    searchLayout->addWidget(search_match_count_);

    static const QString btnStyle =
        "QPushButton{background:transparent;border:1px solid transparent;"
        "padding:1px 5px;font-size:11px;color:#555;border-radius:0;"
        "font-family:'Segoe UI','Microsoft YaHei',sans-serif;}"
        "QPushButton:hover{background:#ddd;border:1px solid #ccc;}"
        "QPushButton:pressed{background:#ccc;}"
        "QPushButton:checked{background:#d0d0d0;border:1px solid #bbb;}";

    btn_search_prev_ = new QPushButton(QString::fromUtf8("\342\206\221"), searchPage);
    btn_search_prev_->setStyleSheet(btnStyle);
    btn_search_prev_->setFixedSize(24, 18);
    btn_search_prev_->setToolTip(QString::fromUtf8("上一个 (Shift+F3)"));
    searchLayout->addWidget(btn_search_prev_);

    btn_search_next_ = new QPushButton(QString::fromUtf8("\342\206\223"), searchPage);
    btn_search_next_->setStyleSheet(btnStyle);
    btn_search_next_->setFixedSize(24, 18);
    btn_search_next_->setToolTip(QString::fromUtf8("下一个 (F3)"));
    searchLayout->addWidget(btn_search_next_);

    btn_case_sensitive_ = new QPushButton("Aa", searchPage);
    btn_case_sensitive_->setStyleSheet(btnStyle);
    btn_case_sensitive_->setFixedSize(26, 18);
    btn_case_sensitive_->setCheckable(true);
    btn_case_sensitive_->setToolTip(QString::fromUtf8("区分大小写"));
    searchLayout->addWidget(btn_case_sensitive_);

    btn_whole_word_ = new QPushButton("ab", searchPage);
    btn_whole_word_->setStyleSheet(btnStyle);
    btn_whole_word_->setFixedSize(26, 18);
    btn_whole_word_->setCheckable(true);
    btn_whole_word_->setToolTip(QString::fromUtf8("全字匹配"));
    searchLayout->addWidget(btn_whole_word_);

    btn_regex_ = new QPushButton(".*", searchPage);
    btn_regex_->setStyleSheet(btnStyle);
    btn_regex_->setFixedSize(26, 18);
    btn_regex_->setCheckable(true);
    btn_regex_->setToolTip(QString::fromUtf8("正则表达式"));
    searchLayout->addWidget(btn_regex_);

    static const QString closeStyle =
        "QPushButton{background:transparent;border:none;"
        "padding:1px 6px;font-size:13px;color:#888;border-radius:0;"
        "font-family:'Segoe UI','Microsoft YaHei',sans-serif;}"
        "QPushButton:hover{background:#ddd;color:#555;}";

    btn_search_close_ = new QPushButton(QString::fromUtf8("\303\227"), searchPage);
    btn_search_close_->setStyleSheet(closeStyle);
    btn_search_close_->setFixedSize(24, 18);
    btn_search_close_->setToolTip(QString::fromUtf8("关闭搜索 (Ctrl+Alt+/)"));
    searchLayout->addWidget(btn_search_close_);

    status_stack_->addWidget(searchPage);

    QWidget *fileMgmtPage = new QWidget(status_stack_);
    QHBoxLayout *fileMgmtLayout = new QHBoxLayout(fileMgmtPage);
    fileMgmtLayout->setContentsMargins(0, 0, 0, 0);
    fileMgmtLayout->setSpacing(0);

    file_mgmt_name_label_ = new QLabel(fileMgmtPage);
    file_mgmt_name_label_->setStyleSheet("color:#888; font-size:11px;");
    fileMgmtLayout->addWidget(file_mgmt_name_label_, 1);

    file_mgmt_rename_edit_ = new QLineEdit(fileMgmtPage);
    file_mgmt_rename_edit_->setStyleSheet(
        "QLineEdit{background:#fff;border:1px solid #ccc;padding:1px 4px;"
        "font-size:11px;color:#444;border-radius:0;}"
        "QLineEdit:focus{border:1px solid #999;}");
    file_mgmt_rename_edit_->setFixedHeight(16);
    file_mgmt_rename_edit_->hide();
    fileMgmtLayout->addWidget(file_mgmt_rename_edit_, 1);

    file_mgmt_close_btn_ = new QPushButton(QString::fromUtf8("关闭"), fileMgmtPage);
    file_mgmt_close_btn_->setStyleSheet(btnStyle);
    file_mgmt_close_btn_->setFixedHeight(18);
    fileMgmtLayout->addWidget(file_mgmt_close_btn_);

    status_stack_->addWidget(fileMgmtPage);

    QWidget *statusPage = new QWidget(status_stack_);
    QHBoxLayout *statusLayout = new QHBoxLayout(statusPage);
    statusLayout->setContentsMargins(0, 0, 0, 0);
    statusLayout->setSpacing(0);

    QLabel *status_page_label = new QLabel(QStringLiteral("待处理项"), statusPage);
    status_page_label->setStyleSheet("color:#888; font-size:11px;");
    statusLayout->addWidget(status_page_label, 1);

    QPushButton *status_close_btn = new QPushButton(QString::fromUtf8("关闭"), statusPage);
    status_close_btn->setStyleSheet(btnStyle);
    status_close_btn->setFixedHeight(18);
    statusLayout->addWidget(status_close_btn);

    status_stack_->addWidget(statusPage);

    connect(search_input_, &QLineEdit::textChanged, this, &MainWindow::PerformSearch);

    connect(btn_search_next_, &QPushButton::clicked, this, &MainWindow::SearchNextRequested);
    connect(btn_search_prev_, &QPushButton::clicked, this, &MainWindow::SearchPrevRequested);

    connect(btn_case_sensitive_, &QPushButton::toggled, this, &MainWindow::PerformSearch);
    connect(btn_whole_word_, &QPushButton::toggled, this, &MainWindow::PerformSearch);
    connect(btn_regex_, &QPushButton::toggled, this, &MainWindow::PerformSearch);

    connect(btn_search_close_, &QPushButton::clicked, this, &MainWindow::ExitSearchMode);

    connect(file_mgmt_close_btn_, &QPushButton::clicked, this, &MainWindow::FileManagementClosed);

    connect(status_close_btn, &QPushButton::clicked, this, &MainWindow::StatusIndicatorClosed);

    connect(file_mgmt_rename_edit_, &QLineEdit::returnPressed, this, &MainWindow::FinishRename);

    search_input_->installEventFilter(this);
    file_mgmt_rename_edit_->installEventFilter(this);
    file_mgmt_name_label_->installEventFilter(this);

    status_stack_->setCurrentIndex(0);
}

void MainWindow::SetStatusBarMode(StatusBarMode mode)
{
    switch (mode)
    {
    case StatusBarMode::Normal:
        status_stack_->setCurrentIndex(0);
        break;
    case StatusBarMode::Search:
        status_stack_->setCurrentIndex(1);
        break;
    case StatusBarMode::FileManagement:
        status_stack_->setCurrentIndex(2);
        break;
    case StatusBarMode::StatusIndicator:
        status_stack_->setCurrentIndex(3);
        break;
    }
}

MainWindow::StatusBarMode MainWindow::GetStatusBarMode() const
{
    int idx = status_stack_->currentIndex();
    if (idx == 1)
        return StatusBarMode::Search;
    if (idx == 2)
        return StatusBarMode::FileManagement;
    if (idx == 3)
        return StatusBarMode::StatusIndicator;
    return StatusBarMode::Normal;
}

void MainWindow::SetDocument(Document *doc)
{
    editor_->SetDocument(doc);
}

EditorView *MainWindow::GetEditor() const
{
    return editor_;
}

void MainWindow::SetAppCore(AppCore *core)
{
    app_core_ = core;
}

void MainWindow::SetAlwaysOnTop(bool on)
{
    setWindowFlag(Qt::WindowStaysOnTopHint, on);

    if (isVisible())
    {
        hide();
        show();
        raise();
        activateWindow();
    }
}

void MainWindow::UpdateStatusInfo(const QString &doc_name, int line, int col)
{
    current_doc_name_ = doc_name;
    if (status_left_)
    {
        status_left_->setText(doc_name);
    }
    if (status_right_)
    {
        status_right_->setText(QString("行 %1, 列 %2")
                                   .arg(line + 1)
                                   .arg(col));
    }
}

void MainWindow::HandleEscape()
{
    switch (GetStatusBarMode())
    {
    case StatusBarMode::Search:
        ExitSearchMode();
        break;
    case StatusBarMode::FileManagement:
        if (renaming_in_statusbar_)
            CancelRename();
        else
            ExitFileManagement();
        break;
    case StatusBarMode::StatusIndicator:
        ExitStatusIndicator();
        break;
    case StatusBarMode::Normal:
        editor_->ToggleHome();
        break;
    }
}

void MainWindow::SetDocumentName(const QString &doc_name)
{
    current_doc_name_ = doc_name;
    if (status_left_)
    {
        status_left_->setText(doc_name);
    }
}

void MainWindow::EnterSearchMode()
{
    if (GetStatusBarMode() == StatusBarMode::Search)
    {
        ExitSearchMode();
        return;
    }
    if (GetStatusBarMode() == StatusBarMode::FileManagement)
        ExitFileManagement();
    if (GetStatusBarMode() == StatusBarMode::StatusIndicator)
        ExitStatusIndicator();

    SetStatusBarMode(StatusBarMode::Search);
    search_input_->setFocus();
    search_input_->selectAll();
}

void MainWindow::ExitSearchMode()
{
    SetStatusBarMode(StatusBarMode::Normal);
    search_input_->clear();

    btn_case_sensitive_->setChecked(false);
    btn_whole_word_->setChecked(false);
    btn_regex_->setChecked(false);
    search_match_count_->clear();
    emit SearchClosed();

    editor_->FocusCurrentView();
}

void MainWindow::EnterFileManagement(const QStringList &workDirFiles,
                                     const QStringList &recentFiles,
                                     const QString &currentFile)
{

    if (GetStatusBarMode() == StatusBarMode::Search)
        ExitSearchMode();

    if (!file_mgmt_view_)
    {
        file_mgmt_view_ = new FileManagementView(this);

        connect(file_mgmt_view_, &FileManagementView::FileSelected,
                this, [this](const QString &fp)
                {
            selected_file_path_ = fp;
            SetFileManagementSelection(fp);
            emit FileSelectedInManager(fp); });

        connect(file_mgmt_view_, &FileManagementView::FileDoubleClicked,
                this, [this](const QString &fp)
                { emit FileOpenRequested(fp); });

        connect(file_mgmt_view_, &FileManagementView::FileCtrlClicked,
                this, [this](const QString &fp)
                {
            selected_file_path_ = fp;
            SetFileManagementSelection(fp);
            StartRenameInStatusBar(); });

        connect(file_mgmt_view_, &FileManagementView::EscPressed,
                this, &MainWindow::ExitFileManagement);
    }

    // 插到最前面（编辑器位置），放在底栏之上；addWidget 会追加到底栏之后，把底栏挤到顶部
    auto *layout = qobject_cast<QBoxLayout *>(centralWidget()->layout());
    editor_->hide();
    layout->insertWidget(0, file_mgmt_view_, 1);
    file_mgmt_view_->show();

    file_mgmt_view_->FocusInitial();

    UpdateFileManagementLists(workDirFiles, recentFiles, currentFile);
    selected_file_path_ = currentFile;
    file_mgmt_name_label_->setText(QFileInfo(currentFile).fileName());

    SetStatusBarMode(StatusBarMode::FileManagement);
}

void MainWindow::ExitFileManagement()
{
    // 退出时结束未完成的重命名，否则下次进入文件管理会看到残留的输入框
    if (renaming_in_statusbar_)
        CancelRename();

    if (file_mgmt_view_)
    {
        file_mgmt_view_->hide();
        auto *central = centralWidget();
        auto *layout = central->layout();
        layout->removeWidget(file_mgmt_view_);
    }

    editor_->show();
    editor_->FocusCurrentView();
    SetStatusBarMode(StatusBarMode::Normal);
}

void MainWindow::SetIndicatorColor(const QColor &color)
{
    if (status_indicator_)
    {
        status_indicator_->setStyleSheet(
            QString("background:%1;").arg(color.name()));
    }
}

void MainWindow::EnterStatusIndicator(bool saved, const QString &saveTime, const QString &docPath,
                                      int pendingImages)
{

    if (GetStatusBarMode() == StatusBarMode::Search)
        ExitSearchMode();

    if (GetStatusBarMode() == StatusBarMode::FileManagement)
        ExitFileManagement();

    if (!status_view_)
    {
        status_view_ = new StatusIndicatorView(this);

        connect(status_view_, &StatusIndicatorView::EscPressed,
                this, &MainWindow::ExitStatusIndicator);
    }

    status_view_->UpdateStatus(saved, saveTime, docPath, pendingImages);

    auto *layout = qobject_cast<QBoxLayout *>(centralWidget()->layout());
    editor_->hide();
    layout->insertWidget(0, status_view_, 1);
    status_view_->show();

    status_view_->setFocus();

    SetStatusBarMode(StatusBarMode::StatusIndicator);
}

void MainWindow::ExitStatusIndicator()
{
    if (status_view_)
    {
        status_view_->hide();
        auto *central = centralWidget();
        auto *layout = central->layout();
        layout->removeWidget(status_view_);
    }

    editor_->show();
    editor_->FocusCurrentView();
    SetStatusBarMode(StatusBarMode::Normal);
}

void MainWindow::UpdateFileManagementLists(const QStringList &workDirFiles,
                                           const QStringList &recentFiles,
                                           const QString &currentFile)
{
    if (file_mgmt_view_)
    {
        file_mgmt_view_->SetWorkDirectoryFiles(workDirFiles, currentFile);
        file_mgmt_view_->SetRecentFiles(recentFiles, currentFile);
    }
}

void MainWindow::SetFileManagementSelection(const QString &filePath)
{
    file_mgmt_name_label_->setText(QFileInfo(filePath).fileName());
}

void MainWindow::UpdateSearchMatchCount(int count)
{
    if (search_match_count_)
    {
        search_match_count_->setText(
            count > 0 ? QString::fromUtf8("%1 个匹配").arg(count)
                      : QString::fromUtf8("无匹配"));
    }
}

void MainWindow::PerformSearch()
{
    QString pattern = search_input_->text();
    if (pattern.isEmpty())
    {
        search_match_count_->clear();
        return;
    }
    emit SearchRequested(pattern,
                         btn_case_sensitive_->isChecked(),
                         btn_whole_word_->isChecked(),
                         btn_regex_->isChecked());
}

void MainWindow::StartRenameInStatusBar()
{
    // 输入框只在文件管理页上可见
    if (GetStatusBarMode() != StatusBarMode::FileManagement)
        return;
    renaming_in_statusbar_ = true;
    file_mgmt_name_label_->hide();
    file_mgmt_rename_edit_->show();
    file_mgmt_rename_edit_->setText(file_mgmt_name_label_->text());
    file_mgmt_rename_edit_->selectAll();
    file_mgmt_rename_edit_->setFocus();
}

void MainWindow::FinishRename()
{
    QString oldName = file_mgmt_name_label_->text();
    QString newName = file_mgmt_rename_edit_->text().trimmed();
    renaming_in_statusbar_ = false;
    file_mgmt_rename_edit_->hide();
    file_mgmt_name_label_->show();

    if (!newName.isEmpty() && newName != oldName)
    {
        emit RenameRequested(selected_file_path_, newName);
    }
}

void MainWindow::CancelRename()
{
    renaming_in_statusbar_ = false;
    file_mgmt_rename_edit_->hide();
    file_mgmt_name_label_->show();
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    // 文件管理/待处理项视图打开时焦点留给它们（它们自己处理 Esc）
    if (GetStatusBarMode() == StatusBarMode::Normal)
        editor_->FocusCurrentView();
    emit WindowShown();
}

void MainWindow::hideEvent(QHideEvent *event)
{
    QMainWindow::hideEvent(event);

    if (app_core_)
    {
        app_core_->SaveCurrentDocument();
    }
    emit WindowHidden();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (app_core_)
    {
        hide();
        event->ignore();
    }
    else
    {
        QMainWindow::closeEvent(event);
    }
}

bool MainWindow::eventFilter(QObject *obj, QEvent *event)
{

    // 普通模式下双击文件名（含 Ctrl+双击）进入文件管理。
    // 重命名输入框在文件管理页上，普通模式下 Ctrl+双击开始重命名会得到一个看不见的输入框
    if (obj == status_left_ && event->type() == QEvent::MouseButtonDblClick)
    {
        emit StatusBarLeftDoubleClicked();
        return true;
    }

    // 文件管理模式下 Ctrl+双击底栏文件名进入重命名
    if (obj == file_mgmt_name_label_ && event->type() == QEvent::MouseButtonDblClick)
    {
        auto *me = static_cast<QMouseEvent *>(event);
        if ((me->modifiers() & Qt::ControlModifier) &&
            GetStatusBarMode() == StatusBarMode::FileManagement && !renaming_in_statusbar_)
        {
            StartRenameInStatusBar();
        }
        return true;
    }

    if (obj == status_indicator_ && event->type() == QEvent::MouseButtonDblClick)
    {
        emit StatusIndicatorDoubleClicked();
        return true;
    }

    if (obj == status_right_ && event->type() == QEvent::MouseButtonDblClick)
    {
        if (editor_)
        {
            editor_->ToggleLineNumbers();
        }
        return true;
    }

    if (obj == search_input_)
    {
        if (event->type() == QEvent::KeyPress)
        {
            auto *ke = static_cast<QKeyEvent *>(event);
            if (ke->key() == Qt::Key_Escape)
            {
                ExitSearchMode();
                return true;
            }
            if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter)
            {

                if (ke->modifiers() & Qt::ShiftModifier)
                    emit SearchPrevRequested();
                else
                    emit SearchNextRequested();
                return true;
            }
        }
    }

    if (obj == file_mgmt_rename_edit_)
    {
        if (event->type() == QEvent::KeyPress)
        {
            auto *ke = static_cast<QKeyEvent *>(event);
            if (ke->key() == Qt::Key_Escape)
            {
                CancelRename();
                return true;
            }
        }
    }

    return QMainWindow::eventFilter(obj, event);
}

void MainWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::ActivationChange)
    {
        if (!isActiveWindow() && isVisible())
        {
            emit FocusLost();
        }
        else if (isActiveWindow())
        {
            emit Activated();
        }
    }
    QMainWindow::changeEvent(event);
}

bool MainWindow::IsOnEdge(const QPoint &pos, Qt::Edges &edge, int margin)
{
    edge = Qt::Edges();
    int w = width();
    int h = height();

    if (pos.x() < margin)
        edge |= Qt::LeftEdge;
    if (pos.x() >= w - margin)
        edge |= Qt::RightEdge;
    if (pos.y() < margin)
        edge |= Qt::TopEdge;
    if (pos.y() >= h - margin)
        edge |= Qt::BottomEdge;

    return edge != Qt::Edges();
}

void MainWindow::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
    {
        QMainWindow::mousePressEvent(event);
        return;
    }

    QPoint pos = event->pos();

    Qt::Edges edge;
    if (IsOnEdge(pos, edge, kEdgeMargin))
    {
        is_resizing_ = true;
        resize_edge_ = edge;
        resize_start_geo_ = geometry();
        resize_start_global_ = event->globalPosition().toPoint();
        setCursor(Qt::SizeAllCursor);
        event->accept();
        return;
    }

    if (pos.y() >= height() - kStatusBarHeight)
    {
        is_dragging_ = true;
        drag_start_pos_ = event->globalPosition().toPoint() - frameGeometry().topLeft();
        event->accept();
        return;
    }

    QMainWindow::mousePressEvent(event);
}

void MainWindow::mouseMoveEvent(QMouseEvent *event)
{
    QPoint pos = event->pos();

    if (is_resizing_)
    {
        QPoint delta = event->globalPosition().toPoint() - resize_start_global_;
        QRect geo = resize_start_geo_;

        if (resize_edge_ & Qt::LeftEdge)
            geo.setLeft(resize_start_geo_.left() + delta.x());
        if (resize_edge_ & Qt::RightEdge)
            geo.setRight(resize_start_geo_.right() + delta.x());
        if (resize_edge_ & Qt::TopEdge)
            geo.setTop(resize_start_geo_.top() + delta.y());
        if (resize_edge_ & Qt::BottomEdge)
            geo.setBottom(resize_start_geo_.bottom() + delta.y());

        if (geo.width() >= 400 && geo.height() >= 300)
        {
            setGeometry(geo);
        }
        event->accept();
        return;
    }

    if (is_dragging_)
    {
        move(event->globalPosition().toPoint() - drag_start_pos_);
        event->accept();
        return;
    }

    Qt::Edges edge;
    if (IsOnEdge(pos, edge, kEdgeMargin))
    {

        if ((edge & Qt::LeftEdge && edge & Qt::TopEdge) ||
            (edge & Qt::RightEdge && edge & Qt::BottomEdge))
            setCursor(Qt::SizeFDiagCursor);
        else if ((edge & Qt::RightEdge && edge & Qt::TopEdge) ||
                 (edge & Qt::LeftEdge && edge & Qt::BottomEdge))
            setCursor(Qt::SizeBDiagCursor);

        else if (edge & (Qt::LeftEdge | Qt::RightEdge))
            setCursor(Qt::SizeHorCursor);
        else
            setCursor(Qt::SizeVerCursor);
    }
    else
    {
        setCursor(Qt::ArrowCursor);
    }

    QMainWindow::mouseMoveEvent(event);
}

void MainWindow::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton)
    {

        if (is_resizing_)
        {
            is_resizing_ = false;
            resize_edge_ = Qt::Edges();
            setCursor(Qt::ArrowCursor);
            event->accept();
            return;
        }

        if (is_dragging_)
        {
            is_dragging_ = false;
            event->accept();
            return;
        }
    }
    QMainWindow::mouseReleaseEvent(event);
}

void MainWindow::CenterOnScreen()
{
    QScreen *screen = QGuiApplication::primaryScreen();
    if (screen)
    {
        QRect screen_geo = screen->availableGeometry();
        move((screen_geo.width() - width()) / 2,
             (screen_geo.height() - height()) / 2);
    }
}
