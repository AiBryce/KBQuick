#include "preview/PreviewSession.h"
#include "preview/PreviewResourceManager.h"
#include "app/Logger.h"
#include <QDir>

bool PreviewSession::create()
{

    QString dir = PreviewResourceManager::previewDir();

    if (!QDir().mkpath(dir))
    {
        KB_LOG_ERROR("PreviewSession::create: failed to create preview dir: {}", dir.toStdString());
        return false;
    }

    htmlPath = dir + QLatin1String("/preview.html");

    versionJsPath = dir + QLatin1String("/version.js");

    active = true;

    KB_LOG_INFO("PreviewSession::create: htmlPath={}", htmlPath.toStdString());
    KB_LOG_DEBUG("PreviewSession::create: versionJsPath={}", versionJsPath.toStdString());
    return true;
}

void PreviewSession::destroy()
{
    KB_LOG_INFO("PreviewSession::destroy: cleaning up session");

    if (!htmlPath.isEmpty())
    {
        if (!QFile::remove(htmlPath))
        {
            KB_LOG_WARN("PreviewSession::destroy: failed to remove htmlPath: {}", htmlPath.toStdString());
        }
    }

    if (!versionJsPath.isEmpty())
    {
        if (!QFile::remove(versionJsPath))
        {
            KB_LOG_WARN("PreviewSession::destroy: failed to remove versionJsPath: {}", versionJsPath.toStdString());
        }
    }

    htmlPath.clear();
    versionJsPath.clear();

    active = false;
}
