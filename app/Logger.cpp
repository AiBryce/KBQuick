#include "Logger.h"

#if KBQUICK_ENABLE_LOGGING

#include <spdlog/async.h>
#include <spdlog/sinks/daily_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

namespace KBQuick
{

    void InitLogger()
    {

        QString logDir = QCoreApplication::applicationDirPath() + QLatin1String("/log");

        QDir dir;
        if (!dir.exists(logDir))
        {
            bool created = dir.mkpath(logDir);
            if (!created)
            {

                logDir = QDir::currentPath() + QLatin1String("/log");
                dir.mkpath(logDir);
            }
        }

        QFileInfo logDirInfo(logDir);
        bool dirWritable = logDirInfo.isWritable();

        const QString logPathQ = QDir::toNativeSeparators(logDir + QLatin1String("/kbquick.log"));
        // 只用于写进日志内容（UTF-8）
        const std::string logPath = logPathQ.toStdString();
        // 用于打开文件：启用 SPDLOG_WCHAR_FILENAMES 时是 UTF-16 宽字符路径。
        // 窄字符路径在 Windows 上按 ANSI 代码页解释，安装目录含中文时会打不开日志文件。
#if defined(_WIN32) && defined(SPDLOG_WCHAR_FILENAMES)
        const spdlog::filename_t logFile = logPathQ.toStdWString();
#else
        const spdlog::filename_t logFile = logPath;
#endif

        try
        {

            spdlog::init_thread_pool(512, 1);

            auto daily_sink = std::make_shared<spdlog::sinks::daily_file_sink_mt>(logFile, 0, 0);

            auto logger = std::make_shared<spdlog::async_logger>(
                "kbquick", daily_sink, spdlog::thread_pool(),
                spdlog::async_overflow_policy::overrun_oldest);

            spdlog::set_default_logger(logger);

            spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] %v");

            spdlog::set_level(spdlog::level::trace);

            spdlog::flush_on(spdlog::level::warn);

            spdlog::info("InitLogger: logger initialized successfully");
            spdlog::info("InitLogger: logPath={}", logPath);
            spdlog::info("InitLogger: logDir exists={}, writable={}", dir.exists(logDir), dirWritable);
            spdlog::info("InitLogger: applicationDirPath={}", QCoreApplication::applicationDirPath().toStdString());
        }
        catch (const spdlog::spdlog_ex &ex)
        {

            try
            {
                auto console = spdlog::stdout_color_mt("console");
                spdlog::set_default_logger(console);
                spdlog::set_pattern("[%Y-%m-%d %H:%M:%S] [%^%l%$] %v");
                spdlog::warn("InitLogger: file logger failed (console fallback): {}", ex.what());
                spdlog::warn("InitLogger: attempted logPath={}", logPath);
            }
            catch (...)
            {
            }
        }
        catch (...)
        {
        }
    }

    void ShutdownLogger()
    {
        // 异步 logger 的后台线程需要在退出前显式停止，否则 Windows 上退出时可能卡住，
        // 队列里还没写出的日志也会丢失
        spdlog::shutdown();
    }

}

#endif
