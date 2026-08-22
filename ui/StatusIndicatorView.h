#pragma once

#include <QWidget>
#include <QLabel>

class QKeyEvent;

class StatusIndicatorView : public QWidget
{
    Q_OBJECT
public:
    explicit StatusIndicatorView(QWidget *parent = nullptr);

    void UpdateStatus(bool saved, const QString &saveTime, const QString &docPath);

signals:

    void EscPressed();

protected:
    void keyPressEvent(QKeyEvent *event) override;

private:
    QLabel *status_icon_;
    QLabel *status_text_;
    QLabel *save_time_label_;
    QLabel *doc_path_label_;
};
