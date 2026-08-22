#pragma once
#include <QObject>
#include <QTimer>
#include <QElapsedTimer>

#include "clipboard/ClipboardEntry.h"

class ClipboardMonitor : public QObject
{
    Q_OBJECT
public:
    explicit ClipboardMonitor(QObject *parent = nullptr);

    void Start();

    void Stop();

    void SetEnabled(bool enabled);

    bool IsEnabled() const { return enabled_; }

    void SuppressNextRecord(int ms = 500);

    void SuppressSequence(uint32_t seq);

signals:

    void EntryCaptured(const CapturedContent &content);

private slots:

    void OnDataChanged();

    void ProcessClipboard();

private:
    static QByteArray HashText(const QString &text);

    static QByteArray HashImage(const QImage &image);

    QTimer debounce_timer_;
    QTimer poll_timer_;
    uint32_t last_sequence_ = 0;
    QByteArray last_hash_;
    bool enabled_ = true;
    bool suppress_ = false;
    int suppress_ms_ = 500;
    QElapsedTimer suppress_timer_;
    bool has_suppress_seq_ = false;
    uint32_t suppress_seq_ = 0;
};
