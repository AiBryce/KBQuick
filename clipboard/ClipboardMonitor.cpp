#include "clipboard/ClipboardMonitor.h"
#include "platform/Win32Utils.h"
#include "app/Logger.h"
#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QCryptographicHash>
#include <QUrl>

ClipboardMonitor::ClipboardMonitor(QObject *parent)
    : QObject(parent)
{

    debounce_timer_.setSingleShot(true);
    debounce_timer_.setInterval(200);
    connect(&debounce_timer_, &QTimer::timeout,
            this, &ClipboardMonitor::ProcessClipboard);

    poll_timer_.setInterval(500);
    connect(&poll_timer_, &QTimer::timeout,
            this, &ClipboardMonitor::ProcessClipboard);
}

void ClipboardMonitor::Start()
{
    QClipboard *cb = QGuiApplication::clipboard();
    if (cb)
    {
        connect(cb, &QClipboard::dataChanged,
                this, &ClipboardMonitor::OnDataChanged);
    }
    last_sequence_ = Win32Utils::GetClipboardSequence();
    poll_timer_.start();
    KB_LOG_INFO("ClipboardMonitor: started, seq={}", last_sequence_);
}

void ClipboardMonitor::Stop()
{
    poll_timer_.stop();
    QClipboard *cb = QGuiApplication::clipboard();
    if (cb)
    {
        cb->disconnect(this);
    }
    KB_LOG_INFO("ClipboardMonitor: stopped");
}

void ClipboardMonitor::SetEnabled(bool enabled)
{
    enabled_ = enabled;
    if (!enabled)
    {
        last_sequence_ = Win32Utils::GetClipboardSequence();
    }
    KB_LOG_INFO("ClipboardMonitor: enabled={}", enabled_);
}

void ClipboardMonitor::SuppressNextRecord(int ms)
{
    suppress_ = true;
    suppress_ms_ = ms;
    suppress_timer_.restart();
}

void ClipboardMonitor::SuppressSequence(uint32_t seq)
{
    has_suppress_seq_ = true;
    suppress_seq_ = seq;
}

void ClipboardMonitor::OnDataChanged()
{
    debounce_timer_.start();
}

void ClipboardMonitor::ProcessClipboard()
{
    if (!enabled_)
    {
        last_sequence_ = Win32Utils::GetClipboardSequence();
        return;
    }

    uint32_t seq = Win32Utils::GetClipboardSequence();

    if (has_suppress_seq_)
    {
        if (seq == suppress_seq_)
        {
            has_suppress_seq_ = false;
            suppress_ = false;
            last_sequence_ = seq;
            return;
        }

        has_suppress_seq_ = false;
    }

    if (suppress_ && suppress_timer_.elapsed() < suppress_ms_)
    {
        suppress_ = false;
        last_sequence_ = seq;
        return;
    }
    suppress_ = false;

    if (seq == last_sequence_)
        return;
    last_sequence_ = seq;

    QClipboard *cb = QGuiApplication::clipboard();
    if (!cb)
        return;
    const QMimeData *md = cb->mimeData(QClipboard::Mode::Clipboard);
    if (!md)
        return;

    CapturedContent content;
    if (md->hasImage())
    {
        content.type = ContentType::Image;
        content.image = cb->image();
        if (content.image.isNull())
            return;
        content.content_hash = HashImage(content.image);
    }
    else if (md->hasText())
    {
        content.type = ContentType::Text;
        content.text = cb->text();
        if (content.text.trimmed().isEmpty())
            return;
        content.content_hash = HashText(content.text);
    }
    else if (md->hasUrls())
    {
        content.type = ContentType::FileList;
        QStringList paths;
        const QList<QUrl> urls = md->urls();
        for (const QUrl &u : urls)
        {
            const QString local = u.toLocalFile();
            if (!local.isEmpty())
                paths.append(local);
        }
        if (paths.isEmpty())
            return;
        content.text = paths.join(QLatin1Char('\n'));
        content.content_hash = HashText(content.text);
    }
    else
    {
        return;
    }

    if (content.content_hash == last_hash_)
        return;
    last_hash_ = content.content_hash;

    KB_LOG_DEBUG("ClipboardMonitor: captured type={} hash={}",
                 (int)content.type, content.content_hash.toHex().constData());
    emit EntryCaptured(content);
}

QByteArray ClipboardMonitor::HashText(const QString &text)
{
    QByteArray data = text.toUtf8();
    const qsizetype kHashCap = 4 * 1024 * 1024;
    if (data.size() > kHashCap)
        data.truncate(kHashCap);
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256).left(8);
}

QByteArray ClipboardMonitor::HashImage(const QImage &image)
{
    QImage scaledImg = image.scaled(32, 32, Qt::IgnoreAspectRatio, Qt::FastTransformation);
    scaledImg = scaledImg.convertToFormat(QImage::Format_RGB888);
    return QCryptographicHash::hash(
        QByteArray(reinterpret_cast<const char *>(scaledImg.constBits()),
                   scaledImg.sizeInBytes()),
        QCryptographicHash::Sha256);
}
