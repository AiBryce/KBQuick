#include "clipboard/ClipboardMonitor.h"
#include "clipboard/ClipboardContent.h"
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

    // 图片还是文本：与编辑器粘贴共用同一判断（Office 内容按文本，其余有图片就按图片）
    CapturedContent content;
    if (ClipboardContent::PrefersImage(md))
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
    // 对完整像素计算指纹。先缩到 32×32 再算，相似的截图会得到相同指纹，
    // 连续复制时后一张会被当成重复而丢弃。
    // 统一转成 ARGB32 并逐行计算（跳过行尾填充字节），同一张图不论原始格式都得到相同结果；
    // 用 MD5 是为了速度（4K 截图约 33MB），这里只用于去重，不涉及安全。
    const QImage img = image.convertToFormat(QImage::Format_ARGB32);
    QCryptographicHash hash(QCryptographicHash::Md5);
    const qint32 dims[2] = {img.width(), img.height()};
    hash.addData(QByteArrayView(reinterpret_cast<const char *>(dims), sizeof(dims)));
    const qsizetype rowBytes = static_cast<qsizetype>(img.width()) * 4;
    for (int y = 0; y < img.height(); ++y)
    {
        hash.addData(QByteArrayView(reinterpret_cast<const char *>(img.constScanLine(y)), rowBytes));
    }
    return hash.result();
}
