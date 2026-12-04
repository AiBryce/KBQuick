#include "StatusIndicatorView.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QKeyEvent>

StatusIndicatorView::StatusIndicatorView(QWidget *parent)
    : QWidget(parent)
{

    setFocusPolicy(Qt::StrongFocus);

    auto *main_layout = new QVBoxLayout(this);
    main_layout->setContentsMargins(30, 20, 30, 20);
    main_layout->setSpacing(0);

    auto *title = new QLabel(QStringLiteral("待处理项"), this);
    title->setStyleSheet("font-size:16px; font-weight:bold; color:#333; margin-bottom:12px;");
    main_layout->addWidget(title);

    auto *card = new QWidget(this);
    card->setStyleSheet(
        "QWidget { background:#f9f9f9; border:1px solid #e0e0e0; border-radius:4px; }");
    auto *card_layout = new QVBoxLayout(card);
    card_layout->setContentsMargins(16, 12, 16, 12);
    card_layout->setSpacing(8);

    auto *status_row = new QHBoxLayout();
    status_row->setSpacing(8);

    status_icon_ = new QLabel(this);
    status_icon_->setFixedSize(10, 10);
    status_icon_->setStyleSheet("background:#4caf50; border-radius:5px;");

    status_text_ = new QLabel(QStringLiteral("文档已正常保存"), this);
    status_text_->setStyleSheet("font-size:13px; color:#333;");
    status_row->addWidget(status_icon_);
    status_row->addWidget(status_text_);
    status_row->addStretch();
    card_layout->addLayout(status_row);

    save_time_label_ = new QLabel(this);
    save_time_label_->setStyleSheet("font-size:12px; color:#888; margin-left:18px;");
    card_layout->addWidget(save_time_label_);

    doc_path_label_ = new QLabel(this);
    doc_path_label_->setStyleSheet("font-size:12px; color:#888; margin-left:18px;");
    doc_path_label_->setWordWrap(true);
    card_layout->addWidget(doc_path_label_);

    // 与底栏橙色色块对应：粘贴的图片还在后台保存
    pending_images_label_ = new QLabel(this);
    pending_images_label_->setStyleSheet("font-size:12px; color:#ff9800; margin-left:18px;");
    pending_images_label_->hide();
    card_layout->addWidget(pending_images_label_);

    main_layout->addWidget(card);
    main_layout->addStretch();
}

void StatusIndicatorView::UpdateStatus(bool saved, const QString &saveTime, const QString &docPath,
                                       int pendingImages)
{
    if (pendingImages > 0)
    {
        pending_images_label_->setText(
            QStringLiteral("有 %1 张粘贴的图片正在后台保存").arg(pendingImages));
        pending_images_label_->show();
    }
    else
    {
        pending_images_label_->hide();
    }

    if (saved)
    {
        status_icon_->setStyleSheet("background:#4caf50; border-radius:5px;");
        status_text_->setText(QStringLiteral("文档已正常保存"));
    }
    else
    {
        status_icon_->setStyleSheet("background:#f44336; border-radius:5px;");
        status_text_->setText(QStringLiteral("文档未保存"));
    }
    save_time_label_->setText(
        saveTime.isEmpty() ? QStringLiteral("保存时间：—")
                           : QStringLiteral("保存时间：%1").arg(saveTime));
    doc_path_label_->setText(
        docPath.isEmpty() ? QStringLiteral("保存位置：—")
                          : QStringLiteral("保存位置：%1").arg(docPath));
}

void StatusIndicatorView::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape)
    {
        emit EscPressed();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}
