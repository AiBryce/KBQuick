#pragma once
#include <QWidget>
#include <QListWidget>
#include <QListWidgetItem>
#include <QStyledItemDelegate>
#include <QHash>
#include <QPixmap>
#include <QScreen>
#include <QTimer>
#include <windows.h>

class ClipboardStore;
class ClipboardMonitor;
class ClipboardPreview;
class QSystemTrayIcon;
class QFocusEvent;
class QMouseEvent;
struct ClipboardEntry;

enum ClipboardItemRole
{
    ClipboardRole_Time = Qt::UserRole,
    ClipboardRole_Type = Qt::UserRole + 1,
    ClipboardRole_Thumb = Qt::UserRole + 2,
    ClipboardRole_Hash = Qt::UserRole + 3
};

inline constexpr int kClipboardItemHeight = 44;
inline constexpr int kThumbCacheLimit = 512;
inline constexpr int kLeaveIntervalMs = 150;
inline constexpr int kLeaveTicksToDismiss = 3;
inline constexpr int kLeaveBufferPx = 16;
inline constexpr int kTrayMarginPx = 20;
inline constexpr int kClipboardLoadStep = 1000;
inline constexpr int kScrollTriggerRows = 200;

class ClipboardItemDelegate : public QStyledItemDelegate
{
public:
    explicit ClipboardItemDelegate(QObject *parent = nullptr)
        : QStyledItemDelegate(parent) {}

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;

private:
    mutable QHash<QByteArray, QPixmap> thumb_cache_;
};

class ClipboardPanel : public QWidget
{
    Q_OBJECT
public:
    explicit ClipboardPanel(QWidget *parent = nullptr);

    void SetStore(ClipboardStore *store);

    void SetMonitor(ClipboardMonitor *monitor);

    void SetTrayIcon(QSystemTrayIcon *tray) { tray_icon_ = tray; }

    void ShowPanel();

    void HidePanel();

    bool IsPanelVisible() const { return isVisible(); }

protected:
    void focusOutEvent(QFocusEvent *event) override;

    void changeEvent(QEvent *event) override;

    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    // 稍后检查面板是否已失去焦点（且鼠标不在面板/预览上），是则关闭面板
    void ScheduleDismissCheck();

    QListWidgetItem *CreateItem(const ClipboardEntry &entry);

    void RefreshItems();

    void ShowPreview(int row);

    void HidePreview();

    void MaybeHidePreview();

    QRect ComputeGeometry() const;

    QRect ComputeLeaveRegion() const;

    void OnLeaveTimerTick();

    void OnScrollBoundary();

    void OnWindowShifted(int prepended, int insertedBack, int droppedFront, int droppedBack);

    void RefreshItemsKeepView();

    void CopyEntry(const ClipboardEntry &entry, bool closeAfter);

    static QString FormatTime(int64_t timestampMs);

    static QString PreviewText(const ClipboardEntry &entry);

    ClipboardStore *store_ = nullptr;
    ClipboardMonitor *monitor_ = nullptr;
    QSystemTrayIcon *tray_icon_ = nullptr;
    QListWidget *list_ = nullptr;
    ClipboardItemDelegate delegate_;
    HWND prev_foreground_ = nullptr;
    ClipboardPreview *preview_ = nullptr;
    int preview_row_ = -1;
    QTimer leave_timer_;
    int leave_out_count_ = 0;
    bool no_more_older_ = false;
    bool no_more_newer_ = false;
    bool window_loading_ = false;
};
