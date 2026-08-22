#pragma once
#include <QWidget>
#include <QVector>
#include <QPair>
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
