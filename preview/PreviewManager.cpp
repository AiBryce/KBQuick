#include "preview/PreviewManager.h"
#include "preview/CmarkGfmRenderer.h"
#include "preview/HtmlTemplate.h"
#include "preview/PreviewResourceManager.h"
#include "app/Logger.h"
#include <QDesktopServices>
#include <QUrl>
#include <QFile>
#include <QDir>
#include <filesystem>
#include <system_error>

PreviewManager::PreviewManager(QObject *parent)
    : QObject(parent), debounce_timer_(new QTimer(this))
{
    debounce_timer_->setSingleShot(true);
    connect(debounce_timer_, &QTimer::timeout, this, &PreviewManager::updatePreview);
}

PreviewManager::~PreviewManager()
{
    stopPreview();
}

bool PreviewManager::isActive() const
{
    return session_.active;
}

void PreviewManager::setTextProvider(std::function<QString()> provider)
{
    text_provider_ = std::move(provider);
}

void PreviewManager::setUtf8TextProvider(std::function<QByteArray()> provider)
{
    utf8_text_provider_ = std::move(provider);
}

void PreviewManager::startPreview(const QString &docPath)
{
    KB_LOG_INFO("startPreview: called, docPath={}", docPath.toStdString());

    if (session_.active)
    {
        KB_LOG_WARN("startPreview: already active, ignoring");
        return;
    }

    bool runtimeOk = PreviewResourceManager::prepareRuntime();
    if (!runtimeOk)
    {
        KB_LOG_ERROR("startPreview: prepareRuntime failed");
        return;
    }

    document_path_ = docPath;

    if (!session_.create())
    {
        KB_LOG_ERROR("startPreview: session_.create() failed");
        return;
    }

    if (utf8_text_provider_)
    {
        QByteArray markdownUtf8 = utf8_text_provider_();
        KB_LOG_DEBUG("startPreview: got markdown UTF-8, size={} bytes", markdownUtf8.size());

        QByteArray fragmentUtf8 = CmarkGfmRenderer::convertToFragmentUtf8(markdownUtf8);
        if (fragmentUtf8.isEmpty() && !markdownUtf8.trimmed().isEmpty())
        {
            KB_LOG_ERROR("startPreview: cmark-gfm conversion returned empty result");
            fragmentUtf8 = QByteArray("<p>cmark-gfm conversion failed.</p>");
        }
        else
        {
            KB_LOG_DEBUG("startPreview: fragment UTF-8 size={} bytes", fragmentUtf8.size());
        }

        QByteArray htmlUtf8 = HtmlTemplate::wrapUtf8(fragmentUtf8, document_path_);
        KB_LOG_INFO("startPreview: final HTML UTF-8 size={} bytes", htmlUtf8.size());
        writeHtmlUtf8(htmlUtf8);
    }
    else if (text_provider_)
    {
        QString markdown = text_provider_();
        KB_LOG_DEBUG("startPreview: got markdown text, size={} chars", markdown.size());

        QString fragment = CmarkGfmRenderer::convertToFragment(markdown);
        if (fragment.isEmpty() && !markdown.trimmed().isEmpty())
        {
            KB_LOG_ERROR("startPreview: cmark-gfm conversion returned empty result");
            fragment = QLatin1String("<p>cmark-gfm conversion failed.</p>");
        }
        else
        {
            KB_LOG_DEBUG("startPreview: fragment size={} chars", fragment.size());
        }

        QString html = HtmlTemplate::wrap(fragment, document_path_);
        KB_LOG_INFO("startPreview: final HTML size={} bytes", html.size());
        writeHtml(html);
    }
    else
    {
        KB_LOG_WARN("startPreview: no text provider set");
    }

    writeVersionFile();

    QUrl previewUrl = QUrl::fromLocalFile(session_.htmlPath);
    KB_LOG_INFO("startPreview: opening browser at URL={}", previewUrl.toString().toStdString());

    bool opened = QDesktopServices::openUrl(previewUrl);
    if (!opened)
    {
        KB_LOG_ERROR("startPreview: QDesktopServices::openUrl failed for URL={}", previewUrl.toString().toStdString());
    }
    else
    {
        KB_LOG_INFO("startPreview: browser opened successfully");
    }

    emit previewStarted();
}

void PreviewManager::stopPreview()
{
    if (!session_.active)
        return;

    KB_LOG_INFO("stopPreview: stopping preview session");
    debounce_timer_->stop();
    session_.destroy();

    emit previewStopped();
}

void PreviewManager::togglePreview(const QString &docPath)
{
    KB_LOG_INFO("togglePreview: active={}, docPath={}", session_.active, docPath.toStdString());
    if (isActive())
    {
        stopPreview();
    }
    else
    {
        startPreview(docPath);
    }
}

void PreviewManager::setDocumentPath(const QString &docPath)
{
    document_path_ = docPath;
    if (session_.active)
    {
        updatePreview();
    }
}

void PreviewManager::onContentChanged()
{
    if (!session_.active)
        return;

    debounce_timer_->start(300);
}

void PreviewManager::updatePreview()
{
    if (!session_.active)
        return;

    // 文档被清空时也要刷新：空 Markdown 渲染为空页面，否则预览会一直停在旧内容
    if (utf8_text_provider_)
    {
        QByteArray markdownUtf8 = utf8_text_provider_();
        QByteArray fragmentUtf8 = CmarkGfmRenderer::convertToFragmentUtf8(markdownUtf8);

        QByteArray htmlUtf8 = HtmlTemplate::wrapUtf8(fragmentUtf8, document_path_);
        writeHtmlUtf8(htmlUtf8);
        writeVersionFile();
        return;
    }

    QString markdown;
    if (text_provider_)
        markdown = text_provider_();

    QString fragment = CmarkGfmRenderer::convertToFragment(markdown);

    QString html = HtmlTemplate::wrap(fragment, document_path_);
    writeHtml(html);
    writeVersionFile();
}

namespace
{
    // 先写同目录的临时文件，再整体替换目标文件，浏览器不会读到写了一半的页面
    // （页面不完整时其中的轮询脚本也会丢失，之后就不再自动刷新）。
    // 预览文件是临时数据，不需要像文档那样刷盘（QSaveFile 会 fsync），这里只保证替换是整体的。
    // 替换失败（例如浏览器正以独占方式读取）时退回直接覆盖写入，保证预览仍能更新。
    bool WritePreviewFile(const QString &path, const QByteArray &data, QString *error)
    {
        const QString tmpPath = path + QLatin1String(".tmp");
        {
            QFile tmp(tmpPath);
            if (tmp.open(QIODevice::WriteOnly | QIODevice::Truncate) &&
                tmp.write(data) == data.size())
            {
                tmp.close();
                std::error_code ec;
                std::filesystem::rename(std::filesystem::path(tmpPath.toStdWString()),
                                        std::filesystem::path(path.toStdWString()), ec);
                if (!ec)
                    return true;
            }
        }
        QFile::remove(tmpPath);

        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        {
            *error = file.errorString();
            return false;
        }
        if (file.write(data) != data.size())
        {
            *error = file.errorString();
            return false;
        }
        return true;
    }
}

void PreviewManager::writeHtml(const QString &html)
{
    writeHtmlUtf8(html.toUtf8());
}

void PreviewManager::writeHtmlUtf8(const QByteArray &htmlUtf8)
{
    if (session_.htmlPath.isEmpty())
        return;

    KB_LOG_TRACE("writeHtmlUtf8: path={}, size={} bytes", session_.htmlPath.toStdString(), htmlUtf8.size());

    QString error;
    if (WritePreviewFile(session_.htmlPath, htmlUtf8, &error))
    {
        KB_LOG_TRACE("writeHtmlUtf8: write success");
    }
    else
    {
        KB_LOG_ERROR("writeHtmlUtf8: write failed for path={}, error={}",
                     session_.htmlPath.toStdString(), error.toStdString());
    }
}

void PreviewManager::writeVersionFile()
{
    if (session_.versionJsPath.isEmpty())
        return;

    ++version_counter_;
    QFile file(session_.versionJsPath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        file.write(QString("window.__pv = %1;").arg(version_counter_).toUtf8());
        file.close();
    }
    else
    {
        KB_LOG_ERROR("writeVersionFile: open failed for path={}, error={}",
                     session_.versionJsPath.toStdString(),
                     file.errorString().toStdString());
    }
}
