#pragma once
#include <QString>

class PreviewResourceManager
{
public:
    static QString runtimeRoot();

    static QString cssPath();

    static QString jsPath();

    static QString katexPath();

    static QString mermaidPath();

    static QString prismPath();

    static QString templatePath();

    static QString previewDir();

    static bool prepareRuntime();

private:
    static QString ensureRuntimeRoot();
};
