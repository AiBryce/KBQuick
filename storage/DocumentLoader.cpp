#include "DocumentLoader.h"
#include <QFile>
#include <QByteArrayView>
#include <QStringDecoder>

std::optional<std::string> DocumentLoader::Load(const std::filesystem::path &path,
                                                QString *errorMessage)
{

    QString qpath = QString::fromStdWString(path.wstring());
    QFile file(qpath);
    if (!file.open(QIODevice::ReadOnly))
    {
        if (errorMessage)
            *errorMessage = file.errorString();
        return std::nullopt;
    }

    // readAll() 一直读到文件末尾：读取期间文件变长也不会被截断；
    // 读取出错时通过 error() 判断，不会把出错当成读到了空内容
    const QByteArray data = file.readAll();
    if (file.error() != QFileDevice::NoError)
    {
        if (errorMessage)
            *errorMessage = file.errorString();
        return std::nullopt;
    }

    return std::string(data.constData(), static_cast<size_t>(data.size()));
}

std::string DocumentLoader::ToUtf8(const std::string &raw, QString *detectedEncoding)
{
    if (detectedEncoding)
        detectedEncoding->clear();

    const QByteArrayView bytes(raw.data(), static_cast<qsizetype>(raw.size()));
    auto toStdString = [](const QString &text)
    {
        const QByteArray utf8 = text.toUtf8();
        return std::string(utf8.constData(), static_cast<size_t>(utf8.size()));
    };

    // UTF-16 BOM：FF FE 为小端，FE FF 为大端（解码器默认会跳过开头的 BOM）
    if (bytes.size() >= 2)
    {
        const uchar b0 = static_cast<uchar>(bytes[0]);
        const uchar b1 = static_cast<uchar>(bytes[1]);
        if ((b0 == 0xFF && b1 == 0xFE) || (b0 == 0xFE && b1 == 0xFF))
        {
            const bool le = (b0 == 0xFF);
            QStringDecoder decoder(le ? QStringConverter::Utf16LE : QStringConverter::Utf16BE);
            const QString text = decoder.decode(bytes);
            if (detectedEncoding)
                *detectedEncoding = le ? QStringLiteral("UTF-16 LE") : QStringLiteral("UTF-16 BE");
            return toStdString(text);
        }
    }

    // 合法的 UTF-8 原样返回（不做任何改动，内嵌的 \0 也保留）
    {
        QStringDecoder utf8(QStringConverter::Utf8, QStringConverter::Flag::Stateless);
        const QString ignored = utf8.decode(bytes);
        Q_UNUSED(ignored);
        if (!utf8.hasError())
            return raw;
    }

    // 不是合法的 UTF-8：按系统默认编码解码
    QStringDecoder system(QStringConverter::System);
    const QString text = system.decode(bytes);
    if (detectedEncoding)
        *detectedEncoding = QString::fromUtf8("系统默认编码（如 GBK）");
    return toStdString(text);
}

bool DocumentLoader::Exists(const std::filesystem::path &path)
{
    return std::filesystem::exists(path);
}
