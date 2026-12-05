#pragma once
#include <QWidget>
#include <QStringList>

class QKeyEvent;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QResizeEvent;
class QShowEvent;

class FileManagementView : public QWidget
{
    Q_OBJECT
public:
    explicit FileManagementView(QWidget *parent = nullptr);

    void SetWorkDirectoryFiles(const QStringList &files, const QString &currentFile);

    void SetRecentFiles(const QStringList &files, const QString &currentFile);

    void ClearSelection();

    void FocusInitial();

signals:

    void FileSelected(const QString &filePath);

    void FileDoubleClicked(const QString &filePath);

    void FileCtrlClicked(const QString &filePath);

    void EscPressed();

protected:
    void keyPressEvent(QKeyEvent *event) override;

    void resizeEvent(QResizeEvent *event) override;

    void showEvent(QShowEvent *event) override;

    void changeEvent(QEvent *event) override;

private:
    void SetupListWidget(QListWidget *list);

    // 按数据源的逆序填充列表：数据源保持既有排序，显示时让它的第一条落在最下方
    void PopulateListReversed(QListWidget *list, QLabel *title,
                              const QStringList &files, const QString &currentFile);

    // 返回当前文件所在行，找不到时返回 -1
    int HighlightCurrentFile(QListWidget *list, const QString &currentFile);

    int FindRowByPath(QListWidget *list, const QString &filePath) const;

    // 内容不足一屏时收缩列表高度，由布局把列表顶到底部；内容超过一屏时保持撑满
    void UpdateListHeight(QListWidget *list, QLabel *title);

    void UpdateAllListHeights();

    void EnsureCurrentItemVisible(QListWidget *list, const QString &currentFile);

    bool eventFilter(QObject *obj, QEvent *event) override;

    QListWidget *work_dir_list_;
    QListWidget *recent_list_;
    QLabel *work_dir_title_;
    QLabel *recent_title_;
    QString current_file_;
};
