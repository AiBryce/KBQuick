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
    app.setApplicationVersion("0.16.2");

    app.setWindowIcon(QIcon(":/ICON_500x500.png"));

    KB_LOG_INIT();

    KB_LOG_INFO("main: KBQuick v{} starting...", app.applicationVersion().toStdString());
    KB_LOG_INFO("main: applicationDirPath={}", QCoreApplication::applicationDirPath().toStdString());
    KB_LOG_INFO("main: currentPath={}", QDir::currentPath().toStdString());
    KB_LOG_INFO("main: executablePath={}", QCoreApplication::applicationFilePath().toStdString());
    KB_LOG_INFO("main: cmark version: {}", cmark_version_string());

    int exitCode = 0;
    try
    {
        // run the application
        // AppCore 在这个作用域结束时析构（析构中的 Shutdown 也会写日志），之后才关闭日志
        AppCore appCore;
        KB_LOG_INFO("main: AppCore constructed, calling Start()...");
        if (!appCore.Start())
        {
            // 已有实例在运行、已交给提权后的新进程或初始化失败：不进入事件循环，直接退出
            KB_LOG_INFO("main: AppCore::Start() requested exit, not entering event loop");
        }
        else
        {
            KB_LOG_INFO("main: AppCore::Start() completed, entering event loop...");
            exitCode = app.exec();
        }
    }
    catch (const std::exception &e)
    {
        KB_LOG_CRITICAL("main: unhandled exception: {}", e.what());
        QMessageBox::critical(nullptr, "KBQuick",
                              QString("Uncaught exception:\n%1").arg(e.what()));
        exitCode = 1;
    }
    catch (...)
    {
        KB_LOG_CRITICAL("main: unknown unhandled exception");
        QMessageBox::critical(nullptr, "KBQuick",
                              "Unknown exception occurred");
        exitCode = 1;
    }

    KB_LOG_INFO("main: exiting with code {}", exitCode);
    KB_LOG_SHUTDOWN();
    return exitCode;
}
