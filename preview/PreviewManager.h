#pragma once
#include <QObject>
#include <QTimer>
#include <functional>
#include "preview/PreviewSession.h"

class PreviewManager : public QObject
{
    Q_OBJECT
public:
    explicit PreviewManager(QObject *parent = nullptr);

    ~PreviewManager();

    void startPreview(const QString &docPath);

    void stopPreview();

    void togglePreview(const QString &docPath);

    bool isActive() const;

    void setDocumentPath(const QString &docPath);

    void setTextProvider(std::function<QString()> provider);

    void setUtf8TextProvider(std::function<QByteArray()> provider);

public slots:

    void onContentChanged();

signals:

    void previewStarted();

    void previewStopped();

private:
    void updatePreview();

    void writeHtml(const QString &html);

    void writeHtmlUtf8(const QByteArray &htmlUtf8);

    void writeVersionFile();

    PreviewSession session_;
    QTimer *debounce_timer_ = nullptr;
    QString document_path_;
    std::function<QString()> text_provider_;
    std::function<QByteArray()> utf8_text_provider_;
    qint64 version_counter_ = 0;
};
