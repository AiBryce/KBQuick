#pragma once
#include <QString>
#include <QByteArray>
#include <QImage>

enum class ContentType
{
    Text = 0,
    Image = 1,
    FileList = 2
};

struct ClipboardEntry
{
    int64_t id = 0;
    ContentType type = ContentType::Text;
    QString text;
    QString image_path;
    QString thumb_path;
    int64_t timestamp = 0;
    bool pinned = false;
    QByteArray content_hash;
};

struct CapturedContent
{
    ContentType type = ContentType::Text;
    QString text;
    QImage image;
    QByteArray content_hash;
};
