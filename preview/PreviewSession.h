#pragma once
#include <QString>

struct PreviewSession
{
    QString htmlPath;
    QString versionJsPath;
    bool active = false;

    bool create();

    void destroy();
};
