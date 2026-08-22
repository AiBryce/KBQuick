#pragma once
#include <QMainWindow>
#include <QLabel>
#include <QWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QShortcut>
#include <memory>

class EditorView;
class Document;
class AppCore;
class FileManagementView;
class StatusIndicatorView;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

    ~MainWindow() override;

    void SetDocument(Document *doc);

    EditorView *GetEditor() const;

    void SetAppCore(AppCore *core);

    void SetAlwaysOnTop(bool on);

    void UpdateStatusInfo(const QString &doc_name, int line, int col);

    enum class StatusBarMode
    {
        Normal,
        Search,
        FileManagement,
        StatusIndicator
    };

    void SetStatusBarMode(StatusBarMode mode);

    StatusBarMode GetStatusBarMode() const;

    void EnterSearchMode();

    void ExitSearchMode();

    void EnterFileManagement(const QStringList &workDirFiles,
                             const QStringList &recentFiles,
                             const QString &currentFile);

    void ExitFileManagement();

    void EnterStatusIndicator(bool saved, const QString &saveTime, const QString &docPath);

    void ExitStatusIndicator();

    void SetIndicatorColor(const QColor &color);

    void UpdateFileManagementLists(const QStringList &workDirFiles,
                                   const QStringList &recentFiles,
                                   const QString &currentFile);

    void SetFileManagementSelection(const QString &filePath);

    void UpdateSearchMatchCount(int count);

signals:

    void WindowHidden();

    void WindowShown();

    void FocusLost();

    void RenameRequested(const QString &filePath, const QString &newName);

    void SearchRequested(const QString &pattern, bool caseSensitive,
                         bool wholeWord, bool regex);

    void SearchNextRequested();

    void SearchPrevRequested();

    void SearchClosed();

    void FileOpenRequested(const QString &filePath);

    void FileSelectedInManager(const QString &filePath);

    void FileManagementClosed();

    void StatusBarLeftDoubleClicked();

    void StatusIndicatorDoubleClicked();

    void StatusIndicatorClosed();

protected:
    void showEvent(QShowEvent *event) override;

    void hideEvent(QHideEvent *event) override;

    void closeEvent(QCloseEvent *event) override;

    void changeEvent(QEvent *event) override;

    bool eventFilter(QObject *obj, QEvent *event) override;

    void mousePressEvent(QMouseEvent *event) override;

    void mouseMoveEvent(QMouseEvent *event) override;

    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    void CenterOnScreen();

    void InitStatusBar();

    bool IsOnEdge(const QPoint &pos, Qt::Edges &edge, int margin);

    void PerformSearch();

    void StartRenameInStatusBar();

    void FinishRename();

    void CancelRename();

    EditorView *editor_;
    AppCore *app_core_;

    QWidget *status_bar_;
    QStackedWidget *status_stack_;

    QLabel *status_left_;
    QLabel *status_right_;
    QLabel *status_indicator_;

    QLineEdit *search_input_;
    QPushButton *btn_search_prev_;
    QPushButton *btn_search_next_;
    QPushButton *btn_case_sensitive_;
    QPushButton *btn_whole_word_;
    QPushButton *btn_regex_;
    QPushButton *btn_search_close_;
    QLabel *search_match_count_;

    QLabel *file_mgmt_name_label_;
    QLineEdit *file_mgmt_rename_edit_;
    QPushButton *file_mgmt_close_btn_;
    bool renaming_in_statusbar_;

    FileManagementView *file_mgmt_view_;
    StatusIndicatorView *status_view_;

    bool is_dragging_;
    QPoint drag_start_pos_;

    bool is_resizing_;
    Qt::Edges resize_edge_;
    QPoint resize_start_global_;
    QRect resize_start_geo_;

    QShortcut *shortcut_search_;
    QShortcut *shortcut_search_next_;
    QShortcut *shortcut_search_prev_;
    QShortcut *shortcut_esc_;

    QString current_doc_name_;
    QString selected_file_path_;
};
