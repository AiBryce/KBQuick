#include <QApplication>
#include <QMessageBox>
#include <QCoreApplication>
#include <QDir>
#include <QIcon>
#include "app/Application.h"
#include "app/Logger.h"
#include <cmark-gfm.h>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("KBQuick");
    app.setApplicationVersion("0.15.0");

    app.setWindowIcon(QIcon(":/ICON_500x500.png"));

    KB_LOG_INIT();

    KB_LOG_INFO("main: KBQuick v{} starting...", app.applicationVersion().toStdString());
    KB_LOG_INFO("main: applicationDirPath={}", QCoreApplication::applicationDirPath().toStdString());
    KB_LOG_INFO("main: currentPath={}", QDir::currentPath().toStdString());
    KB_LOG_INFO("main: executablePath={}", QCoreApplication::applicationFilePath().toStdString());
    KB_LOG_INFO("main: cmark version: {}", cmark_version_string());

    try
    {
        // run the application
        AppCore appCore;
        KB_LOG_INFO("main: AppCore constructed, calling Start()...");
        appCore.Start();
        KB_LOG_INFO("main: AppCore::Start() completed, entering event loop...");
        return app.exec();
    }
    catch (const std::exception &e)
    {
        KB_LOG_CRITICAL("main: unhandled exception: {}", e.what());
        QMessageBox::critical(nullptr, "KBQuick",
                              QString("Uncaught exception:\n%1").arg(e.what()));
        return 1;
    }
    catch (...)
    {
        KB_LOG_CRITICAL("main: unknown unhandled exception");
        QMessageBox::critical(nullptr, "KBQuick",
                              "Unknown exception occurred");
        return 1;
    }
}
