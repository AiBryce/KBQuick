#include "FileManagementView.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QFileInfo>
#include <QDir>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QEvent>
#include <QTimer>

namespace
{
// 两个列表共用的外观；滚动条与剪贴板历史面板保持一致：细窄、无上下箭头、半透明圆角滑块
const char *const kListStyleSheet =
    "QListWidget {"
    "  background: #f5f5f5;"
    "  border: none;"
    "  font-size: 13px;"
    "  color: #555;"
    "  outline: none;"
    "}"
    "QListWidget::item:selected {"
    "  background: #e0e0e0;"
    "  color: #333;"
    "}"
    "QScrollBar:vertical { background: transparent; width: 6px; margin: 0; border: none; }"
    "QScrollBar::handle:vertical { background: rgba(140, 140, 150, 120); min-height: 30px; border-radius: 3px; }"
    "QScrollBar::handle:vertical:hover { background: rgba(120, 120, 130, 180); }"
    "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }"
    "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: none; }"
    "QScrollBar::up-arrow:vertical, QScrollBar::down-arrow:vertical { width: 0; height: 0; }";
}

FileManagementView::FileManagementView(QWidget *parent)
    : QWidget(parent), work_dir_list_(new QListWidget(this)), recent_list_(new QListWidget(this)),
      work_dir_title_(new QLabel(QStringLiteral("工作目录"), this)),
      recent_title_(new QLabel(QStringLiteral("最近打开"), this))
{

    auto *main_layout = new QHBoxLayout(this);
    main_layout->setContentsMargins(0, 0, 0, 0);
    main_layout->setSpacing(0);

    // 列表贴底后上方会留出空白；用与列表同色的可伸缩底色填满，避免露出窗口背景形成断层
    auto create_bottom_filler = [this]()
    {
        auto *filler = new QWidget(this);
        filler->setAttribute(Qt::WA_StyledBackground, true);
        filler->setStyleSheet("background: #f5f5f5;");
        filler->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
        return filler;
    };

    // 左栏为最近打开，右栏为工作目录
    auto *recent_panel = new QVBoxLayout();
    recent_panel->setContentsMargins(0, 0, 0, 0);
    recent_panel->setSpacing(0);

    recent_title_->setStyleSheet("font-size:12px; color:#fff; padding:4px;");
    recent_panel->addWidget(recent_title_);
    recent_panel->addWidget(create_bottom_filler(), 1);
    SetupListWidget(recent_list_);
    recent_list_->viewport()->installEventFilter(this);
    recent_panel->addWidget(recent_list_);

    auto *recent_widget = new QWidget(this);
    recent_widget->setLayout(recent_panel);
    main_layout->addWidget(recent_widget, 1);

    auto *work_dir_panel = new QVBoxLayout();
    work_dir_panel->setContentsMargins(0, 0, 0, 0);
    work_dir_panel->setSpacing(0);

    work_dir_title_->setStyleSheet("font-size:12px; color:#fff; padding:4px;");
    work_dir_panel->addWidget(work_dir_title_);
    work_dir_panel->addWidget(create_bottom_filler(), 1);
    SetupListWidget(work_dir_list_);
    work_dir_list_->viewport()->installEventFilter(this);
    work_dir_panel->addWidget(work_dir_list_);

    auto *work_dir_widget = new QWidget(this);
    work_dir_widget->setLayout(work_dir_panel);
    main_layout->addWidget(work_dir_widget, 1);

    setLayout(main_layout);

    // 两个列表按声明顺序创建，布局交换位置后需要显式指定 Tab 方向
    setTabOrder(recent_list_, work_dir_list_);
}

void FileManagementView::SetWorkDirectoryFiles(const QStringList &files, const QString &currentFile)
{
    PopulateListReversed(work_dir_list_, work_dir_title_, files, currentFile);
}

void FileManagementView::SetRecentFiles(const QStringList &files, const QString &currentFile)
{
    PopulateListReversed(recent_list_, recent_title_, files, currentFile);
}

void FileManagementView::PopulateListReversed(QListWidget *list, QLabel *title,
                                               const QStringList &files, const QString &currentFile)
{
    current_file_ = currentFile;
    list->clear();

    for (int i = files.size() - 1; i >= 0; --i)
    {
        const QString &filePath = files.at(i);
        auto *item = new QListWidgetItem(QFileInfo(filePath).completeBaseName());
        item->setData(Qt::UserRole, filePath);
        list->addItem(item);
    }

    HighlightCurrentFile(list, currentFile);
    UpdateListHeight(list, title);
    EnsureCurrentItemVisible(list, currentFile);

    // 首次进入时控件刚显示，布局可能尚未完成；等本轮事件处理结束后按最终尺寸再校正一次
    QTimer::singleShot(0, this, [this, list, title, currentFile]()
                       {
        UpdateListHeight(list, title);
        EnsureCurrentItemVisible(list, currentFile); });
}

void FileManagementView::ClearSelection()
{
    work_dir_list_->clearSelection();
    recent_list_->clearSelection();
}

void FileManagementView::FocusInitial()
{
    recent_list_->setFocus();
}

void FileManagementView::SetupListWidget(QListWidget *list)
{
    list->setStyleSheet(QString::fromLatin1(kListStyleSheet));

    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);

    connect(list, &QListWidget::itemClicked, this, [this](QListWidgetItem *item)
            {
        if (item) {
            emit FileSelected(item->data(Qt::UserRole).toString());
        } });

    connect(list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item)
            {
        if (item) {
            emit FileDoubleClicked(item->data(Qt::UserRole).toString());
        } });
}

int FileManagementView::FindRowByPath(QListWidget *list, const QString &filePath) const
{
    if (filePath.isEmpty())
        return -1;

    // 路径可能来自不同来源（正/反斜杠、大小写不同），规范化后比较
    const QString target = QDir::cleanPath(QDir::fromNativeSeparators(filePath));
    for (int i = 0; i < list->count(); ++i)
    {
        const QString path = QDir::cleanPath(
            QDir::fromNativeSeparators(list->item(i)->data(Qt::UserRole).toString()));
        if (QString::compare(path, target, Qt::CaseInsensitive) == 0)
            return i;
    }
    return -1;
}

int FileManagementView::HighlightCurrentFile(QListWidget *list, const QString &currentFile)
{
    const int row = FindRowByPath(list, currentFile);
    if (row >= 0)
        list->item(row)->setBackground(QBrush(QColor("#d0d8e8")));
    return row;
}

void FileManagementView::UpdateListHeight(QListWidget *list, QLabel *title)
{
    if (!list || !title || height() <= 0)
        return;

    int content = 2 * list->frameWidth();
    for (int i = 0; i < list->count(); ++i)
        content += qMax(0, list->sizeHintForRow(i));
    if (list->count() > 1)
        content += (list->count() - 1) * list->spacing();

    // 两个面板铺满视图（主布局无外边距），视图高度即列表可用的最大高度；
    // 用视图高度而不是面板高度，避免窗口缩放时读到布局尚未更新的旧值
    const int title_height = qMax(title->height(), title->sizeHint().height());
    const int available = qMax(0, height() - title_height);
    const int target = qMin(content, available);

    if (list->height() != target)
        list->setFixedHeight(target);
}

void FileManagementView::UpdateAllListHeights()
{
    UpdateListHeight(work_dir_list_, work_dir_title_);
    UpdateListHeight(recent_list_, recent_title_);
}

void FileManagementView::EnsureCurrentItemVisible(QListWidget *list, const QString &currentFile)
{
    const int row = FindRowByPath(list, currentFile);
    if (row >= 0)
        list->scrollToItem(list->item(row), QAbstractItemView::EnsureVisible);
    else if (list->count() > 0)
        list->scrollToBottom();
}

void FileManagementView::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    UpdateAllListHeights();
}

void FileManagementView::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    UpdateAllListHeights();
}

void FileManagementView::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange)
        UpdateAllListHeights();
}

void FileManagementView::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape)
    {
        emit EscPressed();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

bool FileManagementView::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonDblClick)
    {
        auto *me = static_cast<QMouseEvent *>(event);
        if (me->button() == Qt::LeftButton && (me->modifiers() & Qt::ControlModifier))
        {
            QListWidget *list = nullptr;
            if (obj == work_dir_list_->viewport())
                list = work_dir_list_;
            else if (obj == recent_list_->viewport())
                list = recent_list_;
            if (list)
            {
                auto *item = list->itemAt(list->viewport()->mapFromGlobal(me->globalPosition().toPoint()));
                if (item)
                {
                    emit FileCtrlClicked(item->data(Qt::UserRole).toString());
                    return true;
                }
            }
        }
    }
    if (event->type() == QEvent::KeyPress)
    {
        auto *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() == Qt::Key_Escape &&
            (obj == work_dir_list_->viewport() || obj == recent_list_->viewport()))
        {
            emit EscPressed();
            return true;
        }
    }
    return QWidget::eventFilter(obj, event);
}
