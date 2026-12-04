#include "ui/ClipboardPanel.h"
#include "ui/ClipboardPreview.h"
#include "clipboard/ClipboardStore.h"
#include "clipboard/ClipboardMonitor.h"
#include "platform/Win32Utils.h"
#include <QApplication>
#include <QGuiApplication>
#include <QSystemTrayIcon>
#include <QVBoxLayout>
#include <QKeyEvent>
#include <QFocusEvent>
#include <QMouseEvent>
#include <QClipboard>
#include <QMimeData>
#include <QUrl>
#include <QFontMetrics>
#include <QPainter>
#include <QStyle>
#include <QDateTime>
#include <QTimer>
#include <QImage>
#include <QCursor>
#include <QScrollBar>

void ClipboardItemDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                                  const QModelIndex &index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);

    const QRect r = option.rect;
    const QRect content = r.adjusted(6, 2, -6, -2);

    if (option.state & QStyle::State_Selected)
    {
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(0, 120, 215, 40));
        painter->drawRect(content);
    }
    else if (option.state & QStyle::State_MouseOver)
    {
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(0, 0, 0, 10));
        painter->drawRect(content);
    }

    QPixmap thumb;
    if (index.data(ClipboardRole_Type).toInt() == static_cast<int>(ContentType::Image))
    {
        const QByteArray key = index.data(ClipboardRole_Hash).toByteArray();
        if (!key.isEmpty())
        {
            if (!thumb_cache_.contains(key))
            {
                if (thumb_cache_.size() >= kThumbCacheLimit)
                    thumb_cache_.clear();
                const QString tpath = index.data(ClipboardRole_Thumb).toString();
                if (!tpath.isEmpty())
                {
                    thumb_cache_.insert(key, QPixmap(tpath));
                }
            }
            thumb = thumb_cache_.value(key);
        }
    }

    const QFontMetrics fm(option.font);
    const QColor textColor(40, 40, 40);
    const QColor timeColor(120, 120, 120);

    int left = content.left();
    const int right = content.right();
    const int textTop = content.top();
    const int availH = content.height();

    if (!thumb.isNull())
    {
        const int ts = qMin(32, availH);
        const QRect tr(left, content.center().y() - ts / 2, ts, ts);
        painter->drawPixmap(tr, thumb);
        left = tr.right() + 8;
    }

    const QString timeText = index.data(ClipboardRole_Time).toString();
    const int timeW = timeText.isEmpty() ? 0 : fm.horizontalAdvance(timeText);

    const int lineW = right - left - (timeW > 0 ? timeW + 6 : 0);
    const QString preview = index.data(Qt::DisplayRole).toString();
    const QString line1 = fm.elidedText(preview, Qt::ElideRight, qMax(10, lineW));

    painter->setPen(textColor);
    painter->drawText(QRect(left, textTop, qMax(10, lineW), fm.height()),
                      Qt::AlignLeft | Qt::AlignVCenter, line1);

    if (timeW > 0)
    {
        painter->setPen(timeColor);
        painter->drawText(QRect(right - timeW, textTop, timeW, fm.height()),
                          Qt::AlignRight | Qt::AlignVCenter, timeText);
    }

    if (line1 != preview && availH >= fm.height() * 2)
    {
        const QString rest = preview.mid(line1.length());
        const QString line2 = fm.elidedText(rest, Qt::ElideRight, qMax(10, right - left));
        painter->setPen(timeColor);
        painter->drawText(QRect(left, textTop + fm.height(), qMax(10, right - left), fm.height()),
                          Qt::AlignLeft | Qt::AlignVCenter, line2);
    }

    painter->setPen(QPen(QColor(0xd0, 0xd0, 0xd0), 1));
    painter->setBrush(Qt::NoBrush);
    if (index.row() == 0)
    {
        painter->drawLine(r.left(), r.top(), r.right(), r.top());
    }
    painter->drawLine(r.left(), r.top(), r.left(), r.bottom());
    painter->drawLine(r.right(), r.top(), r.right(), r.bottom());
    painter->drawLine(r.left(), r.bottom(), r.right(), r.bottom());

    painter->restore();
}

QSize ClipboardItemDelegate::sizeHint(const QStyleOptionViewItem &option,
                                      const QModelIndex &index) const
{
    Q_UNUSED(option);
    Q_UNUSED(index);
    return QSize(0, kClipboardItemHeight);
}

void ClipboardPanel::SetStore(ClipboardStore *store)
{
    store_ = store;
    if (store_)
    {
        connect(store_, &ClipboardStore::WindowShifted,
                this, &ClipboardPanel::OnWindowShifted);
    }
}

void ClipboardPanel::SetMonitor(ClipboardMonitor *monitor)
{
    monitor_ = monitor;
    if (monitor_)
    {
        connect(monitor_, &ClipboardMonitor::EntryCaptured, this, [this]()
                {
            if (!isVisible()) return;
            HidePreview();
            const QVector<ClipboardEntry>& entries = store_->Entries();
            if (entries.isEmpty()) {
                RefreshItems();
                return;
            }
            list_->addItem(CreateItem(entries.last()));
            list_->setCurrentRow(list_->count() - 1);
            list_->scrollToBottom(); });
    }
}

ClipboardPanel::ClipboardPanel(QWidget *parent)
    : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
{
    setObjectName("ClipboardPanel");

    setAttribute(Qt::WA_StyledBackground, true);
    setStyleSheet(
        "#ClipboardPanel { background: #ffffff; border: 2px solid #d0d0d0; }"
        "QListWidget { background: transparent; border: none; outline: none; }"

        "QScrollBar:vertical { background: transparent; width: 6px; margin: 0; border: none; }"
        "QScrollBar::handle:vertical { background: rgba(140, 140, 150, 120); min-height: 30px; border-radius: 3px; }"
        "QScrollBar::handle:vertical:hover { background: rgba(120, 120, 130, 180); }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: none; }"
        "QScrollBar::up-arrow:vertical, QScrollBar::down-arrow:vertical { width: 0; height: 0; }");

    list_ = new QListWidget(this);
    list_->setItemDelegate(&delegate_);
    list_->setSelectionMode(QAbstractItemView::SingleSelection);
    list_->setFocusPolicy(Qt::StrongFocus);
    list_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list_->setMouseTracking(true);
    list_->setSpacing(0);

    list_->viewport()->setMouseTracking(true);

    setMouseTracking(true);
    installEventFilter(this);
    // 按键发给有焦点的 list_，鼠标事件发给 viewport；
    // 只装在面板自身时，eventFilter 里 Esc/Ctrl+C/悬停预览这些分支永远不会执行
    list_->installEventFilter(this);
    list_->viewport()->installEventFilter(this);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(2, 2, 2, 2);
    layout->addWidget(list_);

    preview_ = new ClipboardPreview(this);

    leave_timer_.setInterval(kLeaveIntervalMs);
    connect(&leave_timer_, &QTimer::timeout, this, &ClipboardPanel::OnLeaveTimerTick);

    connect(list_->verticalScrollBar(), &QScrollBar::valueChanged,
            this, &ClipboardPanel::OnScrollBoundary);

    connect(list_, &QListWidget::itemClicked, this, [this](QListWidgetItem *item)
            {
        const int row = list_->row(item);
        const QVector<ClipboardEntry>& entries = store_->Entries();
        if (row < 0 || row >= entries.size()) return;
        const bool closeAfter = !(QApplication::keyboardModifiers() & Qt::ControlModifier);
        CopyEntry(entries[row], closeAfter); });

    connect(list_, &QListWidget::itemEntered, this, [this](QListWidgetItem *item)
            {
        const int row = list_->row(item);
        if (row >= 0) ShowPreview(row); });

    connect(list_, &QListWidget::itemActivated, this, [this](QListWidgetItem *item)
            {
        const int row = list_->row(item);
        const QVector<ClipboardEntry>& entries = store_->Entries();
        if (row < 0 || row >= entries.size()) return;
        CopyEntry(entries[row], true); });
}

void ClipboardPanel::ShowPanel()
{
    if (!store_)
        return;

    prev_foreground_ = Win32Utils::GetForegroundHwnd();
    // 从托盘打开时前台窗口是任务栏，关闭面板时不应把焦点还给它
    if (Win32Utils::IsTaskbarWindow(prev_foreground_))
        prev_foreground_ = nullptr;
    // 长时间运行时超出显示边界（默认 180 天）的记录要在显示前移出窗口
    store_->PruneExpired();
    RefreshItems();
    setGeometry(ComputeGeometry());

    show();
    raise();
    activateWindow();

    if (list_->count() > 0)
    {
        list_->setCurrentRow(list_->count() - 1);
        list_->scrollToBottom();
        list_->setFocus();
    }

    no_more_older_ = false;
    no_more_newer_ = false;
    leave_out_count_ = 0;
    leave_timer_.start();
}

void ClipboardPanel::HidePanel()
{
    if (!isVisible())
        return;
    leave_timer_.stop();
    leave_out_count_ = 0;
    HidePreview();
    hide();
    if (prev_foreground_)
    {
        Win32Utils::SetForegroundHwnd(prev_foreground_);
    }
}

void ClipboardPanel::focusOutEvent(QFocusEvent *event)
{
    QWidget::focusOutEvent(event);
    ScheduleDismissCheck();
}

void ClipboardPanel::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    // 焦点通常在子控件 list_ 上，面板自身收不到 focusOutEvent；
    // 以窗口失去激活为准判断"失焦"
    if (event->type() == QEvent::ActivationChange && !isActiveWindow())
        ScheduleDismissCheck();
}

void ClipboardPanel::ScheduleDismissCheck()
{
    QTimer::singleShot(80, this, [this]()
                       {
        if (!isVisible()) return;

        if (preview_ && preview_->isVisible()) {
            const QPoint p = QCursor::pos();
            if (geometry().contains(p)
                || preview_->geometry().adjusted(-8, -8, 8, 8).contains(p)) {
                return;
            }
        }
        if (!isActiveWindow() && !list_->hasFocus()) {
            HidePanel();
        } });
}

bool ClipboardPanel::eventFilter(QObject *obj, QEvent *event)
{

    if (obj == list_ && event->type() == QEvent::FocusOut)
    {
        ScheduleDismissCheck();
    }

    if (obj == list_ && event->type() == QEvent::KeyPress)
    {
        auto *key = static_cast<QKeyEvent *>(event);
        if (key->key() == Qt::Key_Escape)
        {
            HidePanel();
            return true;
        }
        if (key->key() == Qt::Key_C && key->modifiers().testFlag(Qt::ControlModifier))
        {
            QListWidgetItem *item = list_->currentItem();
            const QVector<ClipboardEntry> &entries = store_->Entries();
            const int row = item ? list_->row(item) : -1;
            if (row >= 0 && row < entries.size())
            {
                CopyEntry(entries[row], false);
            }
            return true;
        }

        leave_out_count_ = 0;
    }

    if (event->type() == QEvent::Wheel && list_->rect().contains(list_->mapFromGlobal(QCursor::pos())))
    {
        HidePreview();
    }

    if (obj == list_->viewport())
    {
        if (event->type() == QEvent::MouseMove)
        {
            auto *me = static_cast<QMouseEvent *>(event);
            QListWidgetItem *item = list_->itemAt(me->pos());
            if (item)
            {
                ShowPreview(list_->row(item));
            }
            else
            {
                HidePreview();
            }
            leave_out_count_ = 0;
        }
        else if (event->type() == QEvent::Leave)
        {

            QTimer::singleShot(120, this, [this]()
                               { MaybeHidePreview(); });
        }
    }

    if (obj == this)
    {
        if (event->type() == QEvent::MouseMove)
        {
            HidePreview();
        }
        else if (event->type() == QEvent::Leave)
        {
            QTimer::singleShot(120, this, [this]()
                               { MaybeHidePreview(); });
        }
    }

    return QWidget::eventFilter(obj, event);
}

QListWidgetItem *ClipboardPanel::CreateItem(const ClipboardEntry &e)
{
    auto *item = new QListWidgetItem(PreviewText(e));
    item->setData(ClipboardRole_Time, FormatTime(e.timestamp));
    item->setData(ClipboardRole_Type, static_cast<int>(e.type));
    item->setData(ClipboardRole_Thumb,
                  store_ ? store_->ResolvePath(e.thumb_path) : e.thumb_path);
    item->setData(ClipboardRole_Hash, e.content_hash);
    item->setSizeHint(QSize(0, kClipboardItemHeight));
    return item;
}

void ClipboardPanel::RefreshItems()
{
    list_->clear();
    const QVector<ClipboardEntry> &entries = store_->Entries();
    for (const ClipboardEntry &e : entries)
    {
        list_->addItem(CreateItem(e));
    }
}

void ClipboardPanel::ShowPreview(int row)
{
    if (!store_ || !preview_ || row < 0)
        return;
    const QVector<ClipboardEntry> &entries = store_->Entries();
    if (row >= entries.size())
        return;
    if (preview_->isVisible() && preview_row_ == row)
        return;

    QListWidgetItem *item = list_->item(row);
    if (!item)
        return;
    const QRect itemViewport = list_->visualItemRect(item);
    if (itemViewport.isEmpty())
        return;
    const QRect itemGlobal(list_->viewport()->mapToGlobal(itemViewport.topLeft()),
                           itemViewport.size());

    const ClipboardEntry &e = entries[row];
    if (e.type == ContentType::Image)
    {
        QImage img(store_->ResolvePath(e.image_path));
        preview_->ShowImage(img, geometry(), itemGlobal);
    }
    else
    {
        preview_->ShowText(e.text, geometry(), itemGlobal);
    }
    preview_row_ = row;
}

void ClipboardPanel::HidePreview()
{
    preview_row_ = -1;
    if (preview_)
        preview_->HidePreview();
}

void ClipboardPanel::MaybeHidePreview()
{
    if (!preview_ || !preview_->isVisible())
        return;
    const QPoint p = QCursor::pos();
    if (geometry().contains(p))
        return;
    if (preview_->geometry().adjusted(-12, -12, 12, 12).contains(p))
        return;
    HidePreview();
}

QRect ClipboardPanel::ComputeGeometry() const
{
    QRect trayGeo;
    if (tray_icon_)
        trayGeo = tray_icon_->geometry();

    QScreen *screen = nullptr;
    if (trayGeo.isValid())
    {
        screen = QGuiApplication::screenAt(trayGeo.center());
    }
    if (!screen)
        screen = QGuiApplication::primaryScreen();

    const QRect avail = screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1080);

    QRect panel;
    panel.setWidth(avail.width() / 4);

    const int cx = trayGeo.isValid() ? trayGeo.center().x()
                                     : avail.right() - panel.width() / 2;
    panel.moveLeft(qBound(avail.left(),
                          cx - panel.width() / 2,
                          avail.right() - panel.width() + 1));

    // 任务栏在屏幕顶部时托盘也在顶部，面板应在托盘下方向下展开；
    // 否则按"托盘上方"计算，面板只剩约 60px 高
    const bool trayAtTop = trayGeo.isValid() && trayGeo.center().y() < avail.center().y();
    if (trayAtTop)
    {
        panel.setTop(qMax(avail.top(), trayGeo.bottom() + 4));
        panel.setBottom(avail.bottom());
        return panel;
    }

    const int bottom = trayGeo.isValid() ? trayGeo.top() - 4 : avail.bottom() - 4;
    panel.setTop(avail.top());
    panel.setBottom(qMax(avail.top() + 60, bottom));
    return panel;
}

QRect ClipboardPanel::ComputeLeaveRegion() const
{
    const QRect panelGeo = geometry();
    QRect region = panelGeo.adjusted(-kLeaveBufferPx, -kLeaveBufferPx,
                                     kLeaveBufferPx, kLeaveBufferPx);

    QRect trayGeo;
    if (tray_icon_)
        trayGeo = tray_icon_->geometry();
    if (!trayGeo.isValid())
    {
        QScreen *s = QGuiApplication::screenAt(panelGeo.center());
        if (!s)
            s = QGuiApplication::primaryScreen();
        if (s)
        {
            const QRect avail = s->availableGeometry();
            trayGeo = QRect(avail.right() - 160, avail.bottom() - 120, 160, 120);
        }
    }
    if (trayGeo.isValid())
    {
        region |= trayGeo.adjusted(-kTrayMarginPx, -kTrayMarginPx,
                                   kTrayMarginPx, kTrayMarginPx);
    }

    QScreen *s = QGuiApplication::screenAt(panelGeo.center());
    if (!s)
        s = QGuiApplication::primaryScreen();
    if (s)
    {
        const QRect avail = s->availableGeometry();
        if (panelGeo.top() > avail.top())
        {
            region |= QRect(region.left(), avail.top(),
                            region.width(), panelGeo.top() - avail.top());
        }
    }

    if (preview_ && preview_->isVisible())
    {
        region |= preview_->geometry().adjusted(-kLeaveBufferPx, -kLeaveBufferPx,
                                                kLeaveBufferPx, kLeaveBufferPx);
    }
    return region;
}

void ClipboardPanel::OnLeaveTimerTick()
{
    const QPoint p = QCursor::pos();
    const bool overList = list_->rect().contains(list_->mapFromGlobal(p));

    if (preview_ && preview_->isVisible())
    {
        if (preview_->geometry().contains(p))
        {
        }
        else if (overList)
        {
            QListWidgetItem *item = list_->itemAt(list_->viewport()->mapFromGlobal(p));
            if (item)
            {
                const int row = list_->row(item);
                if (row != preview_row_)
                    ShowPreview(row);
            }
            else
            {
                HidePreview();
            }
        }
        else
        {
            HidePreview();
        }
    }
    else if (overList)
    {

        QListWidgetItem *item = list_->itemAt(list_->viewport()->mapFromGlobal(p));
        if (item)
            ShowPreview(list_->row(item));
    }

    const QRect region = ComputeLeaveRegion();
    if (region.contains(p))
    {
        leave_out_count_ = 0;
        return;
    }
    ++leave_out_count_;
    if (leave_out_count_ >= kLeaveTicksToDismiss)
    {
        leave_out_count_ = 0;
        HidePanel();
    }
}

void ClipboardPanel::OnScrollBoundary()
{
    if (window_loading_ || !store_ || !isVisible())
        return;
    QScrollBar *sb = list_->verticalScrollBar();
    const int threshold = kScrollTriggerRows * kClipboardItemHeight;

    window_loading_ = true;
    if (!no_more_older_ && sb->value() <= threshold)
    {
        if (store_->LoadOlder(kClipboardLoadStep) == 0)
            no_more_older_ = true;
    }
    if (!no_more_newer_ && sb->value() >= sb->maximum() - threshold)
    {
        if (store_->LoadNewer(kClipboardLoadStep) == 0)
            no_more_newer_ = true;
    }
    window_loading_ = false;
}

void ClipboardPanel::OnWindowShifted(int prepended, int insertedBack,
                                     int droppedFront, int droppedBack)
{
    if (!isVisible() || !store_)
        return;
    HidePreview();

    if (insertedBack > 0)
    {
        RefreshItemsKeepView();
        if (droppedBack > 0)
            no_more_newer_ = false;
        return;
    }

    const QVector<ClipboardEntry> &entries = store_->Entries();
    for (int i = 0; i < prepended; ++i)
    {
        list_->insertItem(i, CreateItem(entries[i]));
    }
    for (int i = 0; i < droppedFront && list_->count() > 0; ++i)
    {
        delete list_->takeItem(0);
    }
    for (int i = 0; i < droppedBack && list_->count() > 0; ++i)
    {
        delete list_->takeItem(list_->count() - 1);
    }

    QScrollBar *sb = list_->verticalScrollBar();
    sb->setValue(sb->value() + (prepended - droppedFront) * kClipboardItemHeight);
    if (droppedBack > 0)
        no_more_newer_ = false;
}

void ClipboardPanel::RefreshItemsKeepView()
{
    QListWidgetItem *firstItem = list_->itemAt(QPoint(1, 1));
    const int firstRow = firstItem ? list_->row(firstItem) : 0;
    RefreshItems();
    if (firstRow >= 0 && firstRow < list_->count())
    {
        list_->scrollToItem(list_->item(firstRow), QAbstractItemView::PositionAtTop);
    }
}

void ClipboardPanel::CopyEntry(const ClipboardEntry &entry, bool closeAfter)
{
    if (monitor_)
        monitor_->SuppressNextRecord(500);

    QClipboard *cb = QGuiApplication::clipboard();
    if (!cb)
        return;

    switch (entry.type)
    {
    case ContentType::Text:
        cb->setText(entry.text);
        break;
    case ContentType::FileList:
    {
        auto *mime = new QMimeData;
        QList<QUrl> urls;
        const QStringList paths = entry.text.split(QLatin1Char('\n'));
        for (const QString &p : paths)
            urls.append(QUrl::fromLocalFile(p));
        mime->setUrls(urls);
        cb->setMimeData(mime);
        break;
    }
    case ContentType::Image:
    {
        const QString abs = store_->ResolvePath(entry.image_path);
        const QImage img(abs);
        if (!img.isNull())
            cb->setImage(img);
        break;
    }
    }

    if (monitor_)
        monitor_->SuppressSequence(Win32Utils::GetClipboardSequence());

    if (closeAfter)
        HidePanel();
}

QString ClipboardPanel::FormatTime(int64_t timestampMs)
{
    const QDateTime dt = QDateTime::fromMSecsSinceEpoch(timestampMs);
    const QDate today = QDate::currentDate();
    const QDate d = dt.date();
    if (d == today)
        return dt.toString("HH:mm");
    if (d == today.addDays(-1))
        return QString::fromUtf8("昨天 ") + dt.toString("HH:mm");
    return dt.toString("yyyy-MM-dd HH:mm");
}

QString ClipboardPanel::PreviewText(const ClipboardEntry &entry)
{
    switch (entry.type)
    {
    case ContentType::Image:
        return QString::fromUtf8("[图片]");
    case ContentType::FileList:
    {
        const QStringList lines = entry.text.split(QLatin1Char('\n'));
        if (lines.size() == 1)
            return lines.first();
        return QString::fromUtf8("%1 等 %2 项").arg(lines.first()).arg(lines.size());
    }
    case ContentType::Text:
    default:
    {
        QStringList parts;
        const QStringList lines = entry.text.split(QLatin1Char('\n'));
        for (const QString &line : lines)
        {
            if (!line.trimmed().isEmpty())
            {
                parts.append(line.trimmed());
                if (parts.size() == 2)
                    break;
            }
        }
        return parts.join(QLatin1String(" / "));
    }
    }
}
