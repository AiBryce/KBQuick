#include "preview/PreviewResourceManager.h"
#include "app/Logger.h"
#include <QCoreApplication>
#include <QDir>

QString PreviewResourceManager::ensureRuntimeRoot()
{
    static QString cached = QCoreApplication::applicationDirPath() + QLatin1String("/runtime");
    return cached;
}

QString PreviewResourceManager::runtimeRoot()
{
    return ensureRuntimeRoot();
}

QString PreviewResourceManager::cssPath()
{
    static QString cached = ensureRuntimeRoot() + QLatin1String("/css");
    return cached;
}

QString PreviewResourceManager::jsPath()
{
    static QString cached = ensureRuntimeRoot() + QLatin1String("/js");
    return cached;
}

QString PreviewResourceManager::katexPath()
{
    static QString cached = ensureRuntimeRoot() + QLatin1String("/katex");
    return cached;
}

QString PreviewResourceManager::mermaidPath()
{
    static QString cached = ensureRuntimeRoot() + QLatin1String("/mermaid");
    return cached;
}

QString PreviewResourceManager::prismPath()
{
    static QString cached = ensureRuntimeRoot() + QLatin1String("/prism");
    return cached;
}

QString PreviewResourceManager::templatePath()
{
    static QString cached = ensureRuntimeRoot() + QLatin1String("/templates");
    return cached;
}

QString PreviewResourceManager::previewDir()
{
    static QString cached = ensureRuntimeRoot() + QLatin1String("/preview");
    return cached;
}

bool PreviewResourceManager::prepareRuntime()
{
    KB_LOG_INFO("prepareRuntime: appDir={}", QCoreApplication::applicationDirPath().toStdString());

    QDir runtime(ensureRuntimeRoot());
    if (!runtime.exists())
    {
        if (!QDir().mkpath(ensureRuntimeRoot()))
        {
            KB_LOG_ERROR("prepareRuntime: failed to create runtime root: {}", ensureRuntimeRoot().toStdString());
            return false;
        }
        KB_LOG_INFO("prepareRuntime: created runtime root: {}", ensureRuntimeRoot().toStdString());
    }

    QStringList subdirs = {
        QLatin1String("css"),
        QLatin1String("js"),
        QLatin1String("katex"),
        QLatin1String("mermaid"),
        QLatin1String("prism"),
        QLatin1String("templates"),
        QLatin1String("preview")};

    for (const auto &sub : subdirs)
    {
        if (!runtime.exists(sub))
        {
            if (!runtime.mkpath(sub))
            {
                KB_LOG_ERROR("prepareRuntime: failed to create subdir: {}", sub.toStdString());
                return false;
            }
            KB_LOG_DEBUG("prepareRuntime: created subdir: {}", sub.toStdString());
        }
    }

    QString tplPath = templatePath() + QLatin1String("/preview_template.html");
    if (!QFile::exists(tplPath))
    {
        KB_LOG_WARN("prepareRuntime: template file missing: {}", tplPath.toStdString());
    }
    else
    {
        KB_LOG_DEBUG("prepareRuntime: template file exists: {}", tplPath.toStdString());
    }

    KB_LOG_INFO("prepareRuntime: runtime root={}", ensureRuntimeRoot().toStdString());
    return true;
}
