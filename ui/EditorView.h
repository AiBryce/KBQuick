#pragma once
#include <QWidget>
#include <QByteArray>
#include <QImage>
#include <QVector>
#include <QPair>
#include <QStringList>
#include <memory>

class SourceEditor;
class Document;
class QLabel;

class EditorView : public QWidget
{
    Q_OBJECT
public:
    explicit EditorView(QWidget *parent = nullptr);

    ~EditorView() override;

    void SetDocument(Document *doc);

    Document *GetDocument() const;

    SourceEditor *GetSourceEditor() const;

    void setText(const QString &text);

    QString text() const;

    void ShowHome();

    void ShowEditor();

    // 欢迎页显示时请求进入编辑器，否则回到欢迎页（Esc 的默认行为）
    void ToggleHome();

    // 把键盘焦点交给当前显示的部分（欢迎页或编辑器）。
    // 不能直接 setFocus()：焦点代理是编辑器，欢迎页显示时编辑器是隐藏的
    void FocusCurrentView();

    void ToggleLineNumbers();

    bool IsHomeVisible() const;

    void Search(const QString &pattern, bool caseSensitive,
                bool wholeWord, bool regex);

    void SearchNext();

    void SearchPrev();

    void ClearSearchHighlights();

    int SearchMatchCount() const;

signals:

    void EnterEditorRequested();

    void ContentChanged();

    void CursorMoved();

    void SaveRequested();

    void OpenRequested();

    void NewFileRequested();

    void SetDefaultDirRequested();

    void PreviewToggleRequested();

    void RenameCurrentFileRequested();

    void SearchMatchCountChanged(int count);

    // 欢迎页或编辑器里按下了 Esc，由 MainWindow 按当前模式决定如何处理
    void EscapePressed();

    // 透传 SourceEditor 的媒体文件拖拽/粘贴信号（仅转发，不处理）
    void mediaFilesDropped(const QStringList &localFiles);

    // 透传 SourceEditor 的图片数据粘贴信号（仅转发，不处理；参数含义见 MediaEditor::imagePasted）
    void imagePasted(const QByteArray &encoded, const QString &suffix, const QImage &image);

protected:
    void keyPressEvent(QKeyEvent *event) override;

    void mousePressEvent(QMouseEvent *event) override;

private:
    void InitHomeWidget();

    void InitSearchIndicators();

    int FindAllMatches(const QString &pattern, bool caseSensitive,
                       bool wholeWord, bool regex);

    void DoSearch(bool forward);

    Document *doc_;
    std::unique_ptr<Document> owned_doc_;
    SourceEditor *source_editor_;

    QWidget *home_widget_;
    QLabel *home_title_;
    QLabel *home_shortcuts_;
    bool home_visible_ = false;
    bool setting_document_ = false;

    static const int kSearchIndicator = 8;
    static const int kCurrentMatchIndicator = 9;
    QVector<QPair<int, int>> search_matches_;
    int current_match_index_ = -1;
    QString last_search_pattern_;
    bool last_search_case_ = false;
    bool last_search_word_ = false;
    bool last_search_regex_ = false;
};
