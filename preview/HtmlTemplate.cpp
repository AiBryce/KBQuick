#include "preview/HtmlTemplate.h"
#include "preview/PreviewResourceManager.h"
#include "app/Logger.h"
#include <QUrl>
#include <QFile>

QString HtmlTemplate::wrap(const QString &bodyHtml,
                           const QString &documentPath)
{

    static QString cachedTpl;
    static bool loaded = false;

    static QString cachedCssDirUrl;
    static QString cachedJsDirUrl;
    static QString cachedKatexDirUrl;
    static QString cachedMermaidDirUrl;
    static QString cachedPrismDirUrl;
    static QString cachedVersionJsUrl;
    static bool urlsCached = false;

    if (!loaded)
    {

        QString tplPath = PreviewResourceManager::templatePath() + QLatin1String("/preview_template.html");

        KB_LOG_INFO("HtmlTemplate::wrap: loading template from: {}", tplPath.toStdString());

        QFile tplFile(tplPath);
        if (!tplFile.open(QIODevice::ReadOnly | QIODevice::Text))
        {
            KB_LOG_ERROR("HtmlTemplate::wrap: template not found: {}", tplPath.toStdString());
            return QLatin1String("<!DOCTYPE html><html><body><p>Template not found: ") + tplPath + QLatin1String("</p></body></html>");
        }
        cachedTpl = QString::fromUtf8(tplFile.readAll());
        tplFile.close();
        loaded = true;
        KB_LOG_INFO("HtmlTemplate::wrap: template loaded, size={} bytes", cachedTpl.size());
    }

    if (!urlsCached)
    {
        cachedCssDirUrl = QUrl::fromLocalFile(PreviewResourceManager::cssPath() + QLatin1Char('/')).toString();
        cachedJsDirUrl = QUrl::fromLocalFile(PreviewResourceManager::jsPath() + QLatin1Char('/')).toString();
        cachedKatexDirUrl = QUrl::fromLocalFile(PreviewResourceManager::katexPath() + QLatin1Char('/')).toString();
        cachedMermaidDirUrl = QUrl::fromLocalFile(PreviewResourceManager::mermaidPath() + QLatin1Char('/')).toString();
        cachedPrismDirUrl = QUrl::fromLocalFile(PreviewResourceManager::prismPath() + QLatin1Char('/')).toString();
        cachedVersionJsUrl = QUrl::fromLocalFile(PreviewResourceManager::previewDir() + QLatin1String("/version.js")).toString();
        urlsCached = true;

        KB_LOG_DEBUG("HtmlTemplate::wrap: resource URLs cached");
    }

    QString html = cachedTpl;

    QString baseTag;
    if (!documentPath.isEmpty())
    {
        QString baseUrl = QUrl::fromLocalFile(documentPath + QLatin1Char('/')).toString();
        baseTag = QString("<base href=\"%1\">").arg(baseUrl);
    }

    html.replace(QLatin1String("{{BASE_TAG}}"), baseTag);
    html.replace(QLatin1String("{{CSS_DIR}}"), cachedCssDirUrl);
    html.replace(QLatin1String("{{JS_DIR}}"), cachedJsDirUrl);
    html.replace(QLatin1String("{{KATEX_DIR}}"), cachedKatexDirUrl);
    html.replace(QLatin1String("{{MERMAID_DIR}}"), cachedMermaidDirUrl);
    html.replace(QLatin1String("{{PRISM_DIR}}"), cachedPrismDirUrl);
    html.replace(QLatin1String("{{VERSION_JS_URL}}"), cachedVersionJsUrl);
    html.replace(QLatin1String("{{CONTENT}}"), bodyHtml);

    KB_LOG_TRACE("HtmlTemplate::wrap: final HTML size={} bytes", html.size());
    return html;
}

QByteArray HtmlTemplate::wrapUtf8(const QByteArray &bodyHtmlUtf8,
                                  const QString &documentPath)
{

    static QByteArray cachedTplUtf8;
    static bool loaded = false;

    static QByteArray cachedCssDirUrlUtf8;
    static QByteArray cachedJsDirUrlUtf8;
    static QByteArray cachedKatexDirUrlUtf8;
    static QByteArray cachedMermaidDirUrlUtf8;
    static QByteArray cachedPrismDirUrlUtf8;
    static QByteArray cachedVersionJsUrlUtf8;
    static bool urlsCached = false;

    if (!loaded)
    {
        QString tplPath = PreviewResourceManager::templatePath() + QLatin1String("/preview_template.html");

        KB_LOG_INFO("HtmlTemplate::wrapUtf8: loading template from: {}", tplPath.toStdString());

        QFile tplFile(tplPath);
        if (!tplFile.open(QIODevice::ReadOnly))
        {
            KB_LOG_ERROR("HtmlTemplate::wrapUtf8: template not found: {}", tplPath.toStdString());
            return QByteArray("<!DOCTYPE html><html><body><p>Template not found</p></body></html>");
        }
        cachedTplUtf8 = tplFile.readAll();
        tplFile.close();
        loaded = true;
        KB_LOG_INFO("HtmlTemplate::wrapUtf8: template loaded, size={} bytes", cachedTplUtf8.size());
    }

    if (!urlsCached)
    {

        cachedCssDirUrlUtf8 = QUrl::fromLocalFile(PreviewResourceManager::cssPath() + QLatin1Char('/')).toString().toUtf8();
        cachedJsDirUrlUtf8 = QUrl::fromLocalFile(PreviewResourceManager::jsPath() + QLatin1Char('/')).toString().toUtf8();
        cachedKatexDirUrlUtf8 = QUrl::fromLocalFile(PreviewResourceManager::katexPath() + QLatin1Char('/')).toString().toUtf8();
        cachedMermaidDirUrlUtf8 = QUrl::fromLocalFile(PreviewResourceManager::mermaidPath() + QLatin1Char('/')).toString().toUtf8();
        cachedPrismDirUrlUtf8 = QUrl::fromLocalFile(PreviewResourceManager::prismPath() + QLatin1Char('/')).toString().toUtf8();
        cachedVersionJsUrlUtf8 = QUrl::fromLocalFile(PreviewResourceManager::previewDir() + QLatin1String("/version.js")).toString().toUtf8();
        urlsCached = true;
        KB_LOG_DEBUG("HtmlTemplate::wrapUtf8: resource URLs cached (UTF-8)");
    }

    QByteArray html = cachedTplUtf8;

    QByteArray baseTagUtf8;
    if (!documentPath.isEmpty())
    {
        QString baseUrl = QUrl::fromLocalFile(documentPath + QLatin1Char('/')).toString();
        baseTagUtf8 = QByteArray("<base href=\"") + baseUrl.toUtf8() + QByteArray("\">");
    }

    html.replace("{{BASE_TAG}}", baseTagUtf8);
    html.replace("{{CSS_DIR}}", cachedCssDirUrlUtf8);
    html.replace("{{JS_DIR}}", cachedJsDirUrlUtf8);
    html.replace("{{KATEX_DIR}}", cachedKatexDirUrlUtf8);
    html.replace("{{MERMAID_DIR}}", cachedMermaidDirUrlUtf8);
    html.replace("{{PRISM_DIR}}", cachedPrismDirUrlUtf8);
    html.replace("{{VERSION_JS_URL}}", cachedVersionJsUrlUtf8);
    html.replace("{{CONTENT}}", bodyHtmlUtf8);

    KB_LOG_TRACE("HtmlTemplate::wrapUtf8: final HTML size={} bytes", html.size());
    return html;
}
