#pragma once
#include <windows.h>
#include <cwchar>
#include <string>

namespace Win32Utils
{

    inline uint32_t GetClipboardSequence()
    {
        return ::GetClipboardSequenceNumber();
    }

    inline HWND GetForegroundHwnd()
    {
        return ::GetForegroundWindow();
    }

    inline bool SetForegroundHwnd(HWND hwnd)
    {
        if (!hwnd)
            return false;
        return ::SetForegroundWindow(hwnd) != FALSE;
    }

    // 是否为任务栏或托盘溢出区窗口。点击托盘图标时前台窗口就是它们，
    // 关闭面板后把焦点"还原"给任务栏没有意义
    inline bool IsTaskbarWindow(HWND hwnd)
    {
        if (!hwnd)
            return false;
        wchar_t cls[64] = {};
        if (::GetClassNameW(hwnd, cls, static_cast<int>(sizeof(cls) / sizeof(cls[0]))) == 0)
            return false;
        return wcscmp(cls, L"Shell_TrayWnd") == 0 ||
               wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0 ||
               wcscmp(cls, L"NotifyIconOverflowWindow") == 0 ||
               wcscmp(cls, L"TopLevelWindowForOverflowXamlIsland") == 0;
    }

    inline bool IsWindows11OrGreater()
    {

        HMODULE hMod = GetModuleHandleW(L"ntdll.dll");
        if (!hMod)
            return false;

        using RtlGetVersionPtr = LONG(WINAPI *)(PRTL_OSVERSIONINFOW);
        auto RtlGetVersion = reinterpret_cast<RtlGetVersionPtr>(
            GetProcAddress(hMod, "RtlGetVersion"));

        if (!RtlGetVersion)
            return false;

        RTL_OSVERSIONINFOW osvi = {};
        osvi.dwOSVersionInfoSize = sizeof(osvi);
        if (RtlGetVersion(&osvi) == 0)
        {

            return osvi.dwMajorVersion >= 10 && osvi.dwBuildNumber >= 22000;
        }
        return false;
    }

}
