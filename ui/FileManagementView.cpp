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

FileManagementView::FileManagementView(QWidget *parent)
    : QWidget(parent), work_dir_list_(new QListWidget(this)), recent_list_(new QListWidget(this))
{

    auto *main_layout = new QHBoxLayout(this);
    main_layout->setContentsMargins(0, 0, 0, 0);
    main_layout->setSpacing(0);

    auto *left_panel = new QVBoxLayout();
    left_panel->setContentsMargins(0, 0, 0, 0);
    left_panel->setSpacing(0);

    auto *left_title = new QLabel(QStringLiteral("工作目录"), this);
    left_title->setStyleSheet("font-size:12px; color:#fff; padding:4px;");
    left_panel->addWidget(left_title);
    SetupListWidget(work_dir_list_);
    work_dir_list_->viewport()->installEventFilter(this);
    left_panel->addWidget(work_dir_list_);

    auto *left_widget = new QWidget(this);
    left_widget->setLayout(left_panel);
    main_layout->addWidget(left_widget, 1);

    auto *right_panel = new QVBoxLayout();
    right_panel->setContentsMargins(0, 0, 0, 0);
    right_panel->setSpacing(0);

    auto *right_title = new QLabel(QStringLiteral("最近打开"), this);
    right_title->setStyleSheet("font-size:12px; color:#fff; padding:4px;");
    right_panel->addWidget(right_title);
    SetupListWidget(recent_list_);
    recent_list_->viewport()->installEventFilter(this);
    right_panel->addWidget(recent_list_);

    auto *right_widget = new QWidget(this);
    right_widget->setLayout(right_panel);
    main_layout->addWidget(right_widget, 1);

    setLayout(main_layout);
}

void FileManagementView::SetWorkDirectoryFiles(const QStringList &files, const QString &currentFile)
{
    current_file_ = currentFile;
    work_dir_list_->clear();
    for (const auto &filePath : files)
    {
        auto *item = new QListWidgetItem();
        QFileInfo fi(filePath);

        QString display = fi.completeBaseName();
        item->setText(display);

        item->setData(Qt::UserRole, filePath);
        work_dir_list_->addItem(item);
    }
    HighlightCurrentFile(work_dir_list_, currentFile);
}

void FileManagementView::SetRecentFiles(const QStringList &files, const QString &currentFile)
{
    current_file_ = currentFile;
    recent_list_->clear();
    for (const auto &filePath : files)
    {
        auto *item = new QListWidgetItem();
        QFileInfo fi(filePath);
        QString display = fi.completeBaseName();
        item->setText(display);
        item->setData(Qt::UserRole, filePath);
        recent_list_->addItem(item);
    }
    HighlightCurrentFile(recent_list_, currentFile);
}

void FileManagementView::ClearSelection()
{
    work_dir_list_->clearSelection();
    recent_list_->clearSelection();
}

void FileManagementView::FocusInitial()
{
    work_dir_list_->setFocus();
}

void FileManagementView::SetupListWidget(QListWidget *list)
{
    list->setStyleSheet(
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
        "}");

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

void FileManagementView::HighlightCurrentFile(QListWidget *list, const QString &currentFile)
{
    // 路径可能来自不同来源（正/反斜杠、大小写不同），规范化后比较
    if (currentFile.isEmpty())
        return;
    const QString current = QDir::cleanPath(QDir::fromNativeSeparators(currentFile));
    for (int i = 0; i < list->count(); ++i)
    {
        auto *item = list->item(i);
        const QString path = QDir::cleanPath(QDir::fromNativeSeparators(item->data(Qt::UserRole).toString()));
        if (QString::compare(path, current, Qt::CaseInsensitive) == 0)
        {
            item->setBackground(QBrush(QColor("#d0d8e8")));
        }
    }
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
