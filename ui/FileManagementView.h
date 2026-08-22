#pragma once
#include <QWidget>
#include <QStringList>

class QKeyEvent;
class QListWidget;
class QListWidgetItem;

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

private:
    void SetupListWidget(QListWidget *list);

    void HighlightCurrentFile(QListWidget *list, const QString &currentFile);

    bool eventFilter(QObject *obj, QEvent *event) override;

    QListWidget *work_dir_list_;
    QListWidget *recent_list_;
    QString current_file_;
};
