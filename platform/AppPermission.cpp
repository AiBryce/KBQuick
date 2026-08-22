#include "platform/AppPermission.h"
#include "app/Logger.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QUuid>

#ifdef Q_OS_WIN
#include <windows.h>
#include <shellapi.h>
#endif

namespace AppPermission
{

    bool CanWriteToAppDir()
    {
        QString appDir = QCoreApplication::applicationDirPath();

        QString tempFileName = QLatin1String(".kbquick_write_test_") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8) + QLatin1String(".tmp");
        QString tempPath = appDir + QLatin1Char('/') + tempFileName;

        KB_LOG_DEBUG("CanWriteToAppDir: testing write to {}", tempPath.toStdString());

        QFile file(tempPath);
        bool canWrite = file.open(QIODevice::WriteOnly);
        if (canWrite)
        {
            file.write("test");
            file.close();
            QFile::remove(tempPath);
        }

        KB_LOG_INFO("CanWriteToAppDir: appDir={}, canWrite={}", appDir.toStdString(), canWrite);
        return canWrite;
    }

    bool IsRunningAsAdmin()
    {
#ifdef Q_OS_WIN
        BOOL isElevated = FALSE;
        HANDLE hToken = nullptr;

        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken))
        {
            KB_LOG_WARN("IsRunningAsAdmin: OpenProcessToken failed, error={}", GetLastError());
            return false;
        }

        TOKEN_ELEVATION te = {};
        DWORD size = 0;
        if (GetTokenInformation(hToken, TokenElevation, &te, sizeof(te), &size))
        {
            isElevated = te.TokenIsElevated;
        }

        CloseHandle(hToken);

        KB_LOG_INFO("IsRunningAsAdmin: elevated={}", (bool)isElevated);
        return isElevated != FALSE;

#else

        KB_LOG_WARN("IsRunningAsAdmin: not implemented on this platform");
        return true;
#endif
    }

    bool RestartAsAdmin()
    {
#ifdef Q_OS_WIN

        QString exePath = QCoreApplication::applicationFilePath();
        std::wstring exePathW = exePath.toStdWString();

        QStringList args = QCoreApplication::arguments().mid(1);
        QString argsStr = args.join(QLatin1Char(' '));
        std::wstring argsW = argsStr.toStdWString();

        KB_LOG_INFO("RestartAsAdmin: exePath={}, args={}", exePath.toStdString(), argsStr.toStdString());

        SHELLEXECUTEINFOW sei = {};
        sei.cbSize = sizeof(sei);
        sei.lpVerb = L"runas";
        sei.lpFile = exePathW.c_str();
        sei.lpParameters = argsW.empty() ? nullptr : argsW.c_str();
        sei.nShow = SW_SHOWNORMAL;
        sei.fMask = SEE_MASK_NOASYNC;

        BOOL result = ShellExecuteExW(&sei);
        if (!result)
        {
            KB_LOG_ERROR("RestartAsAdmin: ShellExecuteExW failed, error={}", GetLastError());
            return false;
        }

        KB_LOG_INFO("RestartAsAdmin: elevation request sent successfully");
        return true;

#else

        KB_LOG_WARN("RestartAsAdmin: not implemented on this platform");
        return false;
#endif
    }

}
