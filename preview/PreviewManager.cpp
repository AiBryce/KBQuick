#include "preview/PreviewManager.h"
#include "preview/CmarkGfmRenderer.h"
#include "preview/HtmlTemplate.h"
#include "preview/PreviewResourceManager.h"
#include "app/Logger.h"
#include <QDesktopServices>
#include <QUrl>
#include <QFile>
#include <QDir>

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
        if (fragmentUtf8.isEmpty())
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
        if (fragment.isEmpty())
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

    if (utf8_text_provider_)
    {
        QByteArray markdownUtf8 = utf8_text_provider_();
        if (markdownUtf8.isEmpty())
            return;

        QByteArray fragmentUtf8 = CmarkGfmRenderer::convertToFragmentUtf8(markdownUtf8);
        if (fragmentUtf8.isEmpty())
            return;

        QByteArray htmlUtf8 = HtmlTemplate::wrapUtf8(fragmentUtf8, document_path_);
        writeHtmlUtf8(htmlUtf8);
        writeVersionFile();
        return;
    }

    QString markdown;
    if (text_provider_)
        markdown = text_provider_();
    if (markdown.isEmpty())
        return;

    QString fragment = CmarkGfmRenderer::convertToFragment(markdown);
    if (fragment.isEmpty())
        return;

    QString html = HtmlTemplate::wrap(fragment, document_path_);
    writeHtml(html);
    writeVersionFile();
}

void PreviewManager::writeHtml(const QString &html)
{
    if (session_.htmlPath.isEmpty())
        return;

    KB_LOG_TRACE("writeHtml: path={}, size={} bytes", session_.htmlPath.toStdString(), html.size());

    QFile file(session_.htmlPath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        file.write(html.toUtf8());
        file.close();
        KB_LOG_TRACE("writeHtml: write success");
    }
    else
    {
        KB_LOG_ERROR("writeHtml: open failed for path={}, error={}",
                     session_.htmlPath.toStdString(),
                     file.errorString().toStdString());
    }
}

void PreviewManager::writeHtmlUtf8(const QByteArray &htmlUtf8)
{
    if (session_.htmlPath.isEmpty())
        return;

    KB_LOG_TRACE("writeHtmlUtf8: path={}, size={} bytes", session_.htmlPath.toStdString(), htmlUtf8.size());

    QFile file(session_.htmlPath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        file.write(htmlUtf8);
        file.close();
        KB_LOG_TRACE("writeHtmlUtf8: write success");
    }
    else
    {
        KB_LOG_ERROR("writeHtmlUtf8: open failed for path={}, error={}",
                     session_.htmlPath.toStdString(),
                     file.errorString().toStdString());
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
